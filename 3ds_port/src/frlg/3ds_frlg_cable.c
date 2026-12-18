/*
 * The link cable's game half (3ds_frlg_cable.h): the GBA's serial port in
 * multiplayer mode, as link.c drives it, with the other GBA over the
 * network.
 *
 * On a GBA the master's link runs on interrupts through the frame: in the
 * VBlank, LinkVSync starts a transfer (SIOCNT's start bit); when it is done
 * the serial interrupt (SerialCB) takes the four half-words and sets the
 * next one to send, and starts timer 3, whose interrupt (Timer3Intr) starts
 * the next transfer; nine of them a frame. Here registers are plain memory
 * and nothing interrupts the game. Each transfer is a round trip to the
 * other emulator, telling it how many GBA cycles apart they are so its game
 * keeps the same time as this one: the frame's first goes out after the
 * VBlank (or already at the end of the last frame, SendEarly), and its
 * answer and the other eight are taken when the game's frame is done
 * (CtrCable_FrameEnd), so the other emulator runs its frame meanwhile.
 *
 * The 3DS is always the master: SIOCNT reports SD high and SI low (the
 * first GBA of the cable) and player 0.
 */
#include "global.h"
#include "main.h"
#include "3ds_frlg_cable.h"
#include "3ds_log.h"
#include "link.h"
#include "port_platform.h"

extern IntrFunc gIntrTable[];

/* gIntrTableTemplate order: VCount, Serial, Timer3, HBlank, VBlank, ... */
#define INTR_INDEX_SERIAL 1
#define INTR_INDEX_TIMER3 2
#define INTR_INDEX_VBLANK 4

#define CYCLES_PER_FRAME 280896 /* 228 lines of 1232 cycles */
#define TIMER3_CYCLES (197 * 64) /* link.c's TM3CNT_L -197, 64-cycle ticks */
#define TRANSFER_CYCLES 6044     /* two GBAs at 115200 bps, as VBA-M counts it */
#define MAX_STEPS 32             /* nine transfers a frame, and their timers */
#define LINGER_FRAMES (60 * 30)  /* keep the other GBA this long after the link closes */

static u32 sFrameStart, sNow, sLastTransfer;
static u32 sClosedFrames;
static bool8 sStarted, sAwaiting; /* the frame's first transfer is out */
static u16 sInFlight;
static bool8 sEarly; /* next frame's first transfer already sent */

static bool8 InMultiplayer(void)
{
    return !(REG_RCNT & 0x8000) && (REG_SIOCNT & 0x3000) == SIO_MULTI_MODE;
}

/* The cable's lines as the first GBA sees them: SD high (everyone is
 * there), SI low (master), player 0, no error. */
static void Terminals(void)
{
    REG_SIOCNT = (REG_SIOCNT & ~(SIO_MULTI_SI | 0x0030 | 0x0040)) | SIO_MULTI_SD;
}

static bool8 Enabled(u16 flag)
{
    return REG_IME && (REG_IE & flag);
}

/* The other GBA's answer is in: the transfer is done. */
static void Complete(u16 send, u16 other)
{
    REG_SIOMULTI0 = send;
    REG_SIOMULTI1 = other;
    REG_SIOMULTI2 = 0xFFFF;
    REG_SIOMULTI3 = 0xFFFF;
    REG_SIOCNT &= ~SIO_START;
    Terminals();
    if ((REG_SIOCNT & SIO_INTR_ENABLE) && Enabled(INTR_FLAG_SERIAL) && gIntrTable[INTR_INDEX_SERIAL])
        gIntrTable[INTR_INDEX_SERIAL]();
}

/* GBA cycles since the last transfer, for the other emulator to run first.
 * After a long pause (no transfers while the game's link was closed) just
 * a frame: it would otherwise run that long before it answers. */
static u32 Since(u32 now)
{
    u32 cycles = now - sLastTransfer;

    return cycles > 2 * CYCLES_PER_FRAME ? CYCLES_PER_FRAME : cycles;
}

static void Begin(void)
{
    sInFlight = REG_SIOMLT_SEND;
    sAwaiting = CtrCable_Send(sInFlight, REG_SIOCNT & 3, Since(sNow));
    sLastTransfer = sNow;
    sNow += TRANSFER_CYCLES;
}

static void Transfer(void)
{
    u16 other;

    Begin();
    sAwaiting = false;
    CtrCable_Receive(&other);
    Complete(sInFlight, other);
}

/* Timer 3 and the transfers it starts, to the end of the frame's chain. */
static void RunChain(void)
{
    for (int step = 0; step < MAX_STEPS && InMultiplayer(); ++step)
    {
        if (REG_SIOCNT & SIO_START)
            Transfer();
        else if ((REG_TM3CNT_H & (TIMER_ENABLE | TIMER_INTR_ENABLE)) == (TIMER_ENABLE | TIMER_INTR_ENABLE)
                 && Enabled(INTR_FLAG_TIMER3) && gIntrTable[INTR_INDEX_TIMER3])
        {
            sNow += TIMER3_CYCLES;
            gIntrTable[INTR_INDEX_TIMER3]();
            /* A handler that left the timer running would loop: one shot. */
            REG_TM3CNT_H &= ~TIMER_ENABLE;
        }
        else
            break;
    }
}

void CtrCable_Frame(void)
{
    bool8 open = InMultiplayer() && (REG_SIOCNT & SIO_INTR_ENABLE) && (REG_IE & INTR_FLAG_SERIAL);

    /* The game opened its link (the Cable Club): wait for the other GBA. */
    if (open)
    {
        sClosedFrames = 0;
        CtrCable_Host();
    }
    else if (CtrCable_State() != CTR_CABLE_OFF && ++sClosedFrames > LINGER_FRAMES)
        CtrCable_Stop();
    CtrCable_Poll();
    /* Linked, the save goes to the card in the background: the other GBA
     * cannot wait on it (3ds_compat.c). */
    Port_SetSaveInBackground(CtrCable_State() == CTR_CABLE_LINKED);
    sFrameStart += CYCLES_PER_FRAME;
    sNow = sFrameStart;
    sStarted = false;
    if (sEarly)
    {
        /* Sent at the end of the last frame (see SendEarly). */
        sEarly = false;
        sStarted = true;
        sNow += TRANSFER_CYCLES;
        if (InMultiplayer() && !(REG_SIOCNT & SIO_START))
        {
            /* The VBlank didn't start it after all: the other GBA has it,
             * so it happens here too, as LinkVSync would have started it,
             * or the two would count their transfers apart. */
            CtrLog_Write(CTR_LOG_GAME, "cable: VBlank skipped a transfer already sent");
            if (gLink.state == LINK_STATE_CONN_ESTABLISHED)
                gLink.serialIntrCounter = 0;
            REG_SIOCNT |= SIO_START;
        }
    }
    if (!InMultiplayer())
        return;
    Terminals();
    /* The VBlank's LinkVSync started a transfer: send it now, so the other
     * emulator runs its frame while this one runs the game's. Like the
     * real serial port, SIOCNT stays busy until the answer is in. */
    if (!sStarted && (REG_SIOCNT & SIO_START))
    {
        Begin();
        sStarted = true;
    }
}

/*
 * The other emulator only runs its frame once the frame's first transfer
 * reaches it, and then at its own real-time pace: waiting for that at the
 * VBlank would halve the frame rate. So when this frame's transfers are
 * done and the next VBlank will surely start one (link.c's LinkVSync: the
 * master in the handshake, or connected with all nine transfers done and
 * no lag), it goes now, timed for that VBlank, with the half-word the last
 * serial interrupt left to send.
 */
static void SendEarly(void)
{
    bool8 next;

    if (!InMultiplayer() || !gLink.isMaster || (REG_SIOCNT & SIO_START))
        return;
    /* main.c's VBlankIntr runs LinkVSync only so. */
    if (!REG_IME || !(REG_IE & INTR_FLAG_VBLANK) || !gIntrTable[INTR_INDEX_VBLANK] || gWirelessCommType
     || gLinkVSyncDisabled)
        return;
    next = gLink.state == LINK_STATE_HANDSHAKE
        || (gLink.state == LINK_STATE_CONN_ESTABLISHED && gLink.serialIntrCounter >= 9 && gLink.lag != LAG_MASTER);
    if (!next)
        return;
    sInFlight = REG_SIOMLT_SEND;
    sAwaiting = CtrCable_Send(sInFlight, REG_SIOCNT & 3, Since(sFrameStart + CYCLES_PER_FRAME));
    if (!sAwaiting)
        return;
    sLastTransfer = sFrameStart + CYCLES_PER_FRAME;
    sEarly = true;
}

void CtrCable_FrameEnd(void)
{
    u16 other;

    if (sStarted)
    {
        sStarted = false;
        if (sAwaiting)
        {
            sAwaiting = false;
            CtrCable_Receive(&other);
        }
        else
            other = 0xFFFF;
        if (!InMultiplayer())
            return; /* the game closed its link meanwhile */
        if (REG_SIOCNT & SIO_START)
            Complete(sInFlight, other);
    }
    if (!InMultiplayer())
        return;
    RunChain();
    SendEarly();
}
