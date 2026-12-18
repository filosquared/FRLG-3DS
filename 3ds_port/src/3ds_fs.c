#include <3ds.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "3ds_platform.h"

static bool sMounted;

static bool RelativePathValid(const char *path)
{
    if (!path || !*path || *path == '/' || strchr(path, ':') || strchr(path, '\\'))
        return false;
    /* Public API only accepts paths inside its chosen mount. */
    const char *p = path;
    while (*p)
    {
        const char *end = strchr(p, '/');
        size_t size = end ? (size_t)(end - p) : strlen(p);
        if (size == 0 || (size == 1 && p[0] == '.') || (size == 2 && p[0] == '.' && p[1] == '.'))
            return false;
        if (!end)
            break;
        p = end + 1;
    }
    return true;
}

static FILE *Open(const char *base, const char *path, const char *mode)
{
    char full[512];
    if (!RelativePathValid(path) || !mode)
    {
        errno = EINVAL;
        CtrLog_Write(CTR_LOG_ERROR, "invalid filesystem path/mode");
        return NULL;
    }
    if (snprintf(full, sizeof(full), "%s%s", base, path) >= (int)sizeof(full))
    {
        errno = ENAMETOOLONG;
        return NULL;
    }
    FILE *file = fopen(full, mode);
    if (!file)
        CtrLog_Write(CTR_LOG_ERROR, "open %s: errno=%d", full, errno);
    return file;
}

bool CtrFs_Init(void)
{
    Result result = romfsInit();
    sMounted = R_SUCCEEDED(result);
    if (!sMounted)
    {
        CtrLog_Write(CTR_LOG_ERROR, "romfsInit: %08lx", (unsigned long)result);
        return false;
    }
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/emerald3ds", 0777);
    FILE *file = CtrFs_OpenAsset("boot.txt");
    char contents[64] = {0};
    bool valid = file && fgets(contents, sizeof(contents), file)
        && strcmp(contents, "Emerald3DS RomFS v1\n") == 0;
    if (file)
        fclose(file);
    CtrLog_Write(valid ? CTR_LOG_FS : CTR_LOG_ERROR, "RomFS boot marker %s", valid ? "PASS" : "FAIL");
    return valid;
}

/* ── Writes in the background (CtrFs_WriteLater) ───────────────────────── */

#define WRITE_QUEUE 64

struct Write
{
    CtrFsWriteFn write;
    uint32_t offset, size;
    void *data;
};

static struct Write sWrites[WRITE_QUEUE];
static unsigned sWriteHead, sWriteTail; /* taken at head, added at tail */
static bool sWriterBusy, sWriterQuit;
static LightLock sWriteLock = 1;
static LightEvent sWriteWake, sWriteDone;
static Thread sWriter;

static void Writer(void *arg)
{
    (void)arg;
    for (;;)
    {
        struct Write job;

        LightLock_Lock(&sWriteLock);
        while (sWriteHead == sWriteTail && !sWriterQuit)
        {
            LightLock_Unlock(&sWriteLock);
            LightEvent_Wait(&sWriteWake);
            LightLock_Lock(&sWriteLock);
        }
        if (sWriteHead == sWriteTail)
        {
            LightLock_Unlock(&sWriteLock);
            break;
        }
        job = sWrites[sWriteHead % WRITE_QUEUE];
        sWriterBusy = true;
        LightLock_Unlock(&sWriteLock);

        job.write(job.offset, job.data, job.size);
        free(job.data);

        LightLock_Lock(&sWriteLock);
        ++sWriteHead;
        sWriterBusy = false;
        LightLock_Unlock(&sWriteLock);
        LightEvent_Signal(&sWriteDone);
    }
}

void CtrFs_WriteLater(CtrFsWriteFn write, uint32_t offset, const void *data, uint32_t size)
{
    void *copy;

    if (sWriter == NULL && !sWriterQuit)
    {
        s32 priority = 0x30;

        LightEvent_Init(&sWriteWake, RESET_ONESHOT);
        LightEvent_Init(&sWriteDone, RESET_ONESHOT);
        svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
        sWriter = threadCreate(Writer, NULL, 16 * 1024, priority + 1 <= 0x3F ? priority + 1 : 0x3F, -2, false);
    }
    copy = sWriter != NULL ? malloc(size ? size : 1) : NULL;
    if (copy == NULL)
    {
        /* No thread (or no memory): written here and now, as before. */
        CtrFs_WaitWrites();
        write(offset, data, size);
        return;
    }
    memcpy(copy, data, size);
    LightLock_Lock(&sWriteLock);
    while (sWriteTail - sWriteHead >= WRITE_QUEUE)
    {
        /* Full: wait for the card to catch up. */
        LightLock_Unlock(&sWriteLock);
        LightEvent_Wait(&sWriteDone);
        LightLock_Lock(&sWriteLock);
    }
    sWrites[sWriteTail % WRITE_QUEUE] = (struct Write){ write, offset, size, copy };
    ++sWriteTail;
    LightLock_Unlock(&sWriteLock);
    LightEvent_Signal(&sWriteWake);
}

void CtrFs_WaitWrites(void)
{
    if (sWriter == NULL)
        return;
    LightLock_Lock(&sWriteLock);
    while (sWriteHead != sWriteTail || sWriterBusy)
    {
        LightLock_Unlock(&sWriteLock);
        LightEvent_Wait(&sWriteDone);
        LightLock_Lock(&sWriteLock);
    }
    LightLock_Unlock(&sWriteLock);
}

void CtrFs_Shutdown(void)
{
    /* Whatever is still on its way to the card gets there first. */
    if (sWriter != NULL)
    {
        LightLock_Lock(&sWriteLock);
        sWriterQuit = true;
        LightLock_Unlock(&sWriteLock);
        LightEvent_Signal(&sWriteWake);
        threadJoin(sWriter, U64_MAX);
        threadFree(sWriter);
        sWriter = NULL;
    }
    if (sMounted)
        romfsExit();
    sMounted = false;
}

FILE *CtrFs_OpenAsset(const char *relativePath)
{
    if (!sMounted)
    {
        errno = ENODEV;
        return NULL;
    }
    return Open("romfs:/", relativePath, "rb");
}

FILE *CtrFs_OpenData(const char *relativePath, const char *mode)
{
    return Open("sdmc:/3ds/emerald3ds/", relativePath, mode);
}
