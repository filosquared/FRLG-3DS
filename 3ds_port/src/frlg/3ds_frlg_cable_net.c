/*
 * The link cable's network half (3ds_frlg_cable.h): VisualBoyAdvance-M's
 * cable protocol over TCP, as its 2.2 releases speak it, with this console
 * as the server (the master GBA) and one VBA-M as the client.
 *
 * The protocol (VBA-M's gbaLink.cpp, CableServer/CableClient):
 *   - On joining, the server sends the client two SFML packets (a 4-byte
 *     big-endian length, then the data): its player number and the number
 *     of players besides the master (u16 1 and u16 1, big-endian), then,
 *     once everyone is in, `true` (one byte).
 *   - Each multiplayer transfer the master starts is one frame from the
 *     server: [8][baud rate][master's half-word, LE][cycles since the
 *     last transfer, LE u32]. The client runs its GBA that long, then
 *     answers [4][its number << 2][its half-word, LE].
 *   - Either side leaving sends a frame whose second byte is 0xE0.
 *
 * Native translation unit: libctru and sockets, no game headers.
 */
#include <3ds.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "3ds_log.h"
#include "3ds_frlg_cable.h"

#define SOC_BUFFER_SIZE 0x40000
#define GOODBYE 0xE0
/* How long a transfer waits for the other GBA's half-word. It runs a frame
 * of its game first (about 17 ms at full speed); a late answer is read
 * before the next one, so the stream stays in step. */
#define ANSWER_MS 250

static u32 *sSocBuffer;
static bool sSocReady;
static int sListener = -1, sPeer = -1;
static bool sHosting;
static u32 sAddress;
static int sLate; /* answers still owed by the other GBA */

static void CloseFd(int *fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

static bool SetNonBlocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);

    return flags != -1 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) != -1;
}

static bool SocUp(void)
{
    if (sSocReady)
        return true;
    if (!sSocBuffer)
        sSocBuffer = (u32 *)memalign(0x1000, SOC_BUFFER_SIZE);
    if (!sSocBuffer)
    {
        CtrLog_Write(CTR_LOG_FS, "cable: no memory for the socket service");
        return false;
    }
    if (R_FAILED(socInit(sSocBuffer, SOC_BUFFER_SIZE)))
    {
        CtrLog_Write(CTR_LOG_FS, "cable: socInit failed");
        return false;
    }
    sSocReady = true;
    atexit(CtrCable_Shutdown);
    return true;
}

/* This console's address on the network, 0 while it has none (or only
 * the loopback one). */
static u32 Address(void)
{
    u32 a = (u32)gethostid();

    return (a & 0xFF) == 127 ? 0 : a;
}

static void Listen(void)
{
    struct sockaddr_in addr;
    int yes = 1;

    CloseFd(&sListener);
    sAddress = Address();
    sListener = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (sListener < 0)
        return;
    setsockopt(sListener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(CTR_CABLE_PORT);
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(sListener, (struct sockaddr *)&addr, sizeof(addr)) < 0 || listen(sListener, 1) < 0
        || !SetNonBlocking(sListener))
    {
        CtrLog_Write(CTR_LOG_FS, "cable: can't listen on port %d (errno %d)", CTR_CABLE_PORT, errno);
        CloseFd(&sListener);
        return;
    }
    CtrLog_Write(CTR_LOG_FS, "cable: listening on %lu.%lu.%lu.%lu:%d", (unsigned long)(sAddress & 0xFF),
                 (unsigned long)((sAddress >> 8) & 0xFF), (unsigned long)((sAddress >> 16) & 0xFF),
                 (unsigned long)(sAddress >> 24), CTR_CABLE_PORT);
}

/* All of `size` bytes, or FALSE (the peer is gone). */
static bool SendAll(const void *data, size_t size)
{
    const u8 *p = (const u8 *)data;

    while (size)
    {
        ssize_t n = send(sPeer, p, size, 0);

        if (n > 0)
        {
            p += n;
            size -= (size_t)n;
        }
        else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
        {
            struct pollfd pfd = { sPeer, POLLOUT, 0 };

            if (poll(&pfd, 1, ANSWER_MS) <= 0)
                return false;
        }
        else
            return false;
    }
    return true;
}

/* Exactly `size` bytes within `ms`: 1, 0 on a timeout before the first
 * byte, -1 when the peer is gone. */
static int RecvAll(void *data, size_t size, int ms)
{
    u8 *p = (u8 *)data;
    bool started = false;
    u64 deadline = 0;

    while (size)
    {
        ssize_t n = recv(sPeer, p, size, 0);

        if (n > 0)
        {
            p += n;
            size -= (size_t)n;
            started = true;
        }
        else if (n == 0)
            return -1;
        else if (errno == EAGAIN || errno == EWOULDBLOCK)
        {
            /* Once a frame has begun, the rest of it is waited for. A
             * short sleep and another look, not poll's timeout: poll
             * wakes late, and a transfer is a round trip. */
            u64 now = svcGetSystemTick();

            if (!deadline)
                deadline = now + (u64)(started ? 1000 : ms) * (SYSCLOCK_ARM11 / 1000);
            if (now >= deadline)
                return started ? -1 : 0;
            svcSleepThread(0); /* yield */
        }
        else
            return -1;
    }
    return 1;
}

/* An answer is owed for a transfer sent and not yet read. */
static bool sAwaiting;

static void DropPeer(const char *why)
{
    if (sPeer >= 0)
        CtrLog_Write(CTR_LOG_FS, "cable: the other GBA left (%s)", why);
    CloseFd(&sPeer);
    sLate = 0;
    sAwaiting = false;
}

static void Goodbye(void)
{
    u8 frame[8] = { 8, GOODBYE };

    if (sPeer >= 0)
        send(sPeer, frame, sizeof(frame), 0);
}

static void Accept(void)
{
    static const u8 hello[] = {
        0, 0, 0, 4, 0, 1, 0, 1, /* you are player 1 (of 1 besides the master) */
        0, 0, 0, 1, 1,          /* all players are in */
    };
    int fd, yes = 1;

    if (sListener < 0)
        return;
    fd = accept(sListener, NULL, NULL);
    if (fd < 0)
    {
        if (errno != EAGAIN && errno != EWOULDBLOCK)
            Listen(); /* the listener died (a sleep): start it again */
        return;
    }
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));
    SetNonBlocking(fd);
    sPeer = fd;
    sLate = 0;
    if (!SendAll(hello, sizeof(hello)))
    {
        DropPeer("handshake");
        return;
    }
    CtrLog_Write(CTR_LOG_FS, "cable: the other GBA joined");
}

void CtrCable_Host(void)
{
    if (sHosting)
        return;
    if (!SocUp())
        return;
    sHosting = true;
    Listen();
}

void CtrCable_Stop(void)
{
    if (!sHosting)
        return;
    Goodbye();
    DropPeer("link closed");
    CloseFd(&sListener);
    sHosting = false;
}

void CtrCable_Poll(void)
{
    if (!sHosting)
        return;
    if (sListener < 0)
    {
        /* No network when hosting began: try again now and then. */
        static int wait;

        if (++wait >= 120)
        {
            wait = 0;
            Listen();
        }
        return;
    }
    if (sPeer < 0)
    {
        /* The Wi-Fi may come up (or change) while waiting. */
        static int wait;

        if (++wait >= 120)
        {
            wait = 0;
            sAddress = Address();
        }
        Accept();
    }
}

enum CtrCableState CtrCable_State(void)
{
    if (!sHosting)
        return CTR_CABLE_OFF;
    if (sPeer >= 0)
        return CTR_CABLE_LINKED;
    return sListener < 0 || sAddress == 0 ? CTR_CABLE_NO_WIFI : CTR_CABLE_WAITING;
}

uint32_t CtrCable_Address(void)
{
    return sHosting ? sAddress : 0;
}

/* One answer from the other GBA: 1 with its half-word, 0 on a timeout, -1
 * when it left. */
static int ReadAnswer(uint16_t *recv, int ms)
{
    u8 frame[4];
    int r = RecvAll(frame, 1, ms);

    if (r <= 0)
        return r;
    if (frame[0] != 4)
        return -1; /* out of step */
    if (RecvAll(frame + 1, 3, 1000) <= 0)
        return -1;
    if (frame[1] == GOODBYE)
        return -1;
    *recv = (uint16_t)(frame[2] | frame[3] << 8);
    return 1;
}

bool CtrCable_Send(uint16_t send, uint8_t speed, uint32_t cycles)
{
    u8 frame[8];
    uint16_t late;
    int r;

    if (sPeer < 0)
        return false;
    if (sAwaiting)
    {
        /* The last answer was never asked for: it comes before this one. */
        ++sLate;
        sAwaiting = false;
    }
    /* Answers to transfers that timed out come first. */
    while (sLate > 0)
    {
        r = ReadAnswer(&late, 0);
        if (r < 0)
        {
            DropPeer("stream");
            return false;
        }
        if (r == 0)
            break;
        --sLate;
    }
    /* Still waiting on the other emulator (paused, or the Wi-Fi dropped
     * out): no more transfers until it catches up, so it isn't flooded
     * with them and this one doesn't wait on each. The game sees nothing
     * there, as if the cable came loose for a moment. */
    if (sLate > 0)
        return false;
    frame[0] = 8;
    frame[1] = speed & 3;
    frame[2] = send & 0xFF;
    frame[3] = send >> 8;
    frame[4] = cycles & 0xFF;
    frame[5] = (cycles >> 8) & 0xFF;
    frame[6] = (cycles >> 16) & 0xFF;
    frame[7] = cycles >> 24;
    if (!SendAll(frame, sizeof(frame)))
    {
        DropPeer("send");
        return false;
    }
    sAwaiting = true;
    return true;
}

bool CtrCable_Receive(uint16_t *recv)
{
    uint16_t late;
    int r;

    *recv = 0xFFFF;
    if (!sAwaiting || sPeer < 0)
        return false;
    sAwaiting = false;
    /* Still owed an earlier answer: this one comes after it. */
    while (sLate > 0)
    {
        r = ReadAnswer(&late, ANSWER_MS);
        if (r <= 0)
        {
            if (r < 0)
                DropPeer("stream");
            else
                ++sLate;
            return false;
        }
        --sLate;
    }
    r = ReadAnswer(recv, ANSWER_MS);
    if (r < 0)
    {
        DropPeer("stream");
        return false;
    }
    if (r == 0)
    {
        ++sLate;
        *recv = 0xFFFF;
        CtrLog_Write(CTR_LOG_FS, "cable: answer late (%d owed)", sLate);
        return false;
    }
    return true;
}

bool CtrCable_Exchange(uint16_t send, uint8_t speed, uint32_t cycles, uint16_t *recv)
{
    *recv = 0xFFFF;
    return CtrCable_Send(send, speed, cycles) && CtrCable_Receive(recv);
}

void CtrCable_Shutdown(void)
{
    CtrCable_Stop();
    if (sSocReady)
    {
        socExit();
        sSocReady = false;
    }
}
