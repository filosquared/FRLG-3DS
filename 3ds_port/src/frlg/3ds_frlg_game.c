/*
 * FireRed/LeafGreen entry point: the real game, driven by its own AgbMain loop
 * (the Emerald build's 3ds_game_full.c, cut down to what this first stage of
 * the port needs).
 *
 * AgbMain runs forever and every iteration blocks in WaitForVBlank ->
 * VBlankIntrWait, which is where the backend presents the frame, pumps APT
 * and scans HID. Every screen keeps the GBA's 240x160 geometry (frlg.mk) and
 * is shown as one stage, magnified to the top screen; the bottom screen is
 * the touch panel of 3ds_frlg_bottom.c.
 */

/* Before the game's headers, whose global.h defines abs and friends. */
#include <setjmp.h>
#include <stdlib.h>

#include "global.h"
#include "main.h"
#include "task.h"
#include "palette.h"
#include "overworld.h"
#include "gpu_regs.h"
#include "gba/flash_internal.h"
#include "cgb_audio.h"
#include "sound_mixer.h"
#include "m4a.h"
#include "scanline_effect.h"
#include "field_weather.h"
#include "constants/map_types.h"
#include "constants/weather.h"
#include "port_platform.h"
#include "port_log.h"
#include "port_prof.h"

#include "3ds_platform.h"
#include "3ds_video.h"
#include "3ds_audio.h"
#include "3ds_log.h"
#include "3ds_bottom.h"
#include "3ds_frlg_cable.h"

#include <stdio.h>

bool8 CtrOverworld_FieldShown(void);
void CtrFrlgDexTop_Frame(void);
#include <string.h>

void AgbMain(void);
extern IntrFunc gIntrTable[];
void CtrEmu_Reset(void);
u16 Platform_GetKeyInput(void);
void CtrEmu_BeginVBlank(void);
void CtrEmu_EndVBlank(void);
bool CtrGameData_Init(void);
bool CtrScripts_Init(void);
bool CtrSongs_Init(void);
u32 CtrGameData_Bytes(void);
u32 CtrScripts_Bytes(void);
u32 CtrSongs_Bytes(void);
void CtrAssets_Fatal(const char *detail);

/* gIntrTableTemplate order: VCount, Serial, Timer3, HBlank, VBlank, ... */
#define INTR_INDEX_VBLANK 4

static u32 sFrames;
static bool sStarted;

/* The CGB channels need the output rate before the first note (see
 * 3ds_game_full.c). */
static void StartCgbChannels(void)
{
    cgb_audio_init(CTR_AUDIO_SAMPLE_RATE);
}

/*
 * Soft reset: the game's variables (its .data and .bss, gathered by
 * emerald3ds.ld.in) are put back as they were when AgbMain first started, the
 * emulated hardware is cleared, and AgbMain is entered again.
 */
extern char __ctr_game_data[], __ctr_game_data_end[];
extern char __ctr_game_bss[], __ctr_game_bss_end[];
static char *sGameAtStart;
static jmp_buf sAgbMainEntry;
static u32 sResets;

static size_t GameDataBytes(void) { return (size_t)(__ctr_game_data_end - __ctr_game_data); }
static size_t GameBssBytes(void) { return (size_t)(__ctr_game_bss_end - __ctr_game_bss); }

static void KeepGameAtStart(void)
{
    sGameAtStart = malloc(GameDataBytes() + GameBssBytes());
    if (sGameAtStart == NULL)
    {
        CtrLog_Write(CTR_LOG_ERROR, "soft reset unavailable: no memory for %lu KiB",
                     (unsigned long)((GameDataBytes() + GameBssBytes()) >> 10));
        return;
    }
    memcpy(sGameAtStart, __ctr_game_data, GameDataBytes());
    memcpy(sGameAtStart + GameDataBytes(), __ctr_game_bss, GameBssBytes());
    CtrLog_Write(CTR_LOG_GAME, "soft reset ready: game data %lu KiB, bss %lu KiB",
                 (unsigned long)(GameDataBytes() >> 10), (unsigned long)(GameBssBytes() >> 10));
}

/* With the reset keys still held AgbMain would reset again at once: wait,
 * frame by frame, until they are let go. */
static void WaitForResetKeysUp(void)
{
    const u16 keys = CTR_SOFT_RESET_KEYS;

    while ((Platform_GetKeyInput() & keys) == keys)
    {
        CtrPlatform_SleepUs(1000000 / 60);
        if (!CtrPlatform_BeginFrame())
        {
            CtrPlatform_Shutdown();
            exit(0);
        }
    }
}

void CtrGame_SoftReset(void)
{
    if (sGameAtStart == NULL)
    {
        CTR_STUB("RESET", "soft reset unavailable");
        return;
    }
    /* The sound worker mixes from the game's variables: not while they change. */
    CtrAudio_LockSound();
    memcpy(__ctr_game_data, sGameAtStart, GameDataBytes());
    memcpy(__ctr_game_bss, sGameAtStart + GameDataBytes(), GameBssBytes());
    CtrEmu_Reset();
    StartCgbChannels();
    CtrAudio_UnlockSound();
    ++sResets;
    CtrBottom_SoftReset();
    CtrPlatform_SetBattleScene(false);
    WaitForResetKeysUp();
    longjmp(sAgbMainEntry, 1);
}

static void CheckAudioRate(void)
{
    static bool checked;
    const struct SoundInfo *info = SOUND_INFO_PTR;
    unsigned expected;

    if (checked || info == NULL || info->ident != ID_NUMBER)
        return;
    checked = true;
    expected = (unsigned)info->pcmFreq;
    if (expected != CTR_AUDIO_SAMPLE_RATE)
    {
        CtrLog_Write(CTR_LOG_ERROR, "mixer runs at %u Hz but the DSP was opened at %d Hz",
                     expected, CTR_AUDIO_SAMPLE_RATE);
        cgb_audio_init(expected);
    }
}

/*
 * The per-scanline scroll of the frame about to be presented (the title
 * screen's flames, the intro's waves): the VBlank handler has just armed the
 * HBlank DMA and swapped buffers, so the buffer it would read is the other.
 */
static void CaptureLineScroll(void)
{
    const struct ScanlineEffect *effect = &gScanlineEffect;
    uintptr_t reg = (uintptr_t)effect->dmaDest - (uintptr_t)REG_ADDR_BG0HOFS;
    bool wide = ((effect->dmaControl >> 16) & DMA_32BIT) != 0;
    bool active = effect->state != 0 && effect->state != 3 && effect->dmaDest;

    if (active && effect->dmaDest == &REG_WIN0H)
        CtrVideo_SetLineWindow(effect->dmaSrcBuffers[effect->srcBuffer ^ 1], DISPLAY_HEIGHT, wide);
    else
        CtrVideo_SetLineWindow(NULL, 0, false);
    if (!active || reg >= 0x10 || (reg & 1) || (wide && reg + 4 > 0x10))
    {
        CtrVideo_SetLineScroll(0, false, NULL, 0);
        return;
    }
    CtrVideo_SetLineScroll((unsigned)reg, wide,
                           effect->dmaSrcBuffers[effect->srcBuffer ^ 1], DISPLAY_HEIGHT);
}

/* A window that takes in the whole GBA screen, or none of it. */
static bool WindowCovers(u16 h, u16 v)
{
    return (h >> 8) == 0 && (h & 0xff) >= DISPLAY_WIDTH && (v >> 8) == 0 && (v & 0xff) >= DISPLAY_HEIGHT;
}

static bool WindowEmpty(u16 h, u16 v)
{
    return (h >> 8) >= DISPLAY_WIDTH || (v >> 8) >= DISPLAY_HEIGHT;
}

/*
 * The field as the 3DS widens it (field_camera.c keeps its tilemaps filled
 * 80 pixels past either side of the GBA screen and 40 above and below): only
 * the plain field. FireRed keeps window 0 on over the whole screen there,
 * which counts as none; any other window (Flash, the quest log's bars, the
 * transitions), a scanline effect or weather drawn for the GBA screen keeps
 * the GBA picture, magnified.
 */
bool8 CtrOption_WideField(void); /* 3ds_frlg_options.inc */

static bool WideField(void)
{
    u16 display = GetGpuReg(REG_OFFSET_DISPCNT);
    u8 weather;

    /* WIDE FIELD off (the touch OPTIONS page): the GBA's view, magnified. */
    if (!CtrOption_WideField()) return false;
    if (!CtrOverworld_FieldShown() || gMapHeader.mapLayout == NULL) return false;
    if (display & DISPCNT_OBJWIN_ON) return false;
    if ((display & DISPCNT_WIN0_ON)
        && (!WindowCovers(GetGpuReg(REG_OFFSET_WIN0H), GetGpuReg(REG_OFFSET_WIN0V))
            || (GetGpuReg(REG_OFFSET_WININ) & 0x1f) != 0x1f))
        return false;
    if ((display & DISPCNT_WIN1_ON)
        && !WindowEmpty(GetGpuReg(REG_OFFSET_WIN1H), GetGpuReg(REG_OFFSET_WIN1V)))
        return false;
    if ((display & DISPCNT_WIN1_ON) && !(display & DISPCNT_WIN0_ON)) return false;
    if (gScanlineEffect.state != 0) return false;
    weather = gWeatherPtr->currWeather;
    return weather == WEATHER_NONE || weather == WEATHER_SUNNY || weather == WEATHER_SUNNY_CLOUDS
        || weather == WEATHER_SHADE;
}

void CtrGame_VBlank(void)
{
    CtrEmu_BeginVBlank();
    /* The game's own VBlankIntr: the vblank callback, the buffered GPU
     * registers, the DMA3 requests, the sound. */
    if (REG_IME && (REG_IE & INTR_FLAG_VBLANK) && gIntrTable[INTR_INDEX_VBLANK])
        gIntrTable[INTR_INDEX_VBLANK]();
    CtrEmu_EndVBlank();
    /* Every screen is a GBA stage: the plain field 1:1 across the whole top
     * screen, anything else magnified to it. */
    CaptureLineScroll();
    {
        bool wide = WideField();

        CtrVideo_SetStage(true);
        CtrVideo_SetStageWide(wide);
        CtrVideo_SetStageZoomed(!wide);
    }
    CheckAudioRate();
    ++sFrames;
}

bool CtrGame_FieldRawVram(void)
{
    return false;
}

/* The compositor's field paths are for the widened field of the Emerald
 * build; here the field is a GBA stage like every other screen. */
bool CtrGame_IsOverworld(void)
{
    return false;
}

bool CtrGame_IsOutdoor(void)
{
    if (gMapHeader.mapLayout == NULL)
        return false;
    switch (gMapHeader.mapType)
    {
    case MAP_TYPE_TOWN:
    case MAP_TYPE_CITY:
    case MAP_TYPE_ROUTE:
    case MAP_TYPE_OCEAN_ROUTE:
        return true;
    default:
        return false;
    }
}

/* FireRed and LeafGreen have no clock. */
bool CtrGame_LocalTimeSeconds(unsigned *seconds)
{
    (void)seconds;
    return false;
}

bool CtrGame_FieldPoison(void)
{
    return false;
}

/* Seed from the 3DS clock: the GBA timer the game reads at this point is
 * frozen RAM here, so every boot would otherwise get the same trainer ID.
 * Scenario runs keep the fixed fallback so they stay reproducible. */
u16 Port_RngSeed(u16 fallback)
{
    uint64_t seed;

    if (CtrScenario_Active())
        return fallback;
    seed = CtrPlatform_Ticks() ^ ((uint64_t)CtrPlatform_WallSeconds() + UINT64_C(0x9e3779b97f4a7c15));
    seed = (seed ^ (seed >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    seed = (seed ^ (seed >> 27)) * UINT64_C(0x94d049bb133111eb);
    seed ^= seed >> 31;
    return (u16)(seed ^ (seed >> 16) ^ (seed >> 32) ^ (seed >> 48));
}

void CtrGame_Init(void)
{
    if (sStarted)
    {
        CTR_STUB("RESET", "CtrGame_Init called again");
        return;
    }
    sStarted = true;

    if (!CtrGameData_Init())
        CtrAssets_Fatal("the game data bundle is required before anything else");
    CtrEmu_Reset();
    memset(FLASH_BASE, 0xFF, sizeof(FLASH_BASE));
    if (!CtrScripts_Init())
        CtrAssets_Fatal("the script bundle is required before AgbMain");
    if (!CtrSongs_Init())
        CtrAssets_Fatal("the song bundle is required before AgbMain");
    Port_SaveInit();
    StartCgbChannels();
    CtrBottom_Init();
    CtrLog_Write(CTR_LOG_FS, "resources ready: game data %lu KiB, scripts %lu KiB, songs %lu KiB",
                 (unsigned long)(CtrGameData_Bytes() >> 10), (unsigned long)(CtrScripts_Bytes() >> 10),
                 (unsigned long)(CtrSongs_Bytes() >> 10));

    CtrVideo_Bind((CtrVideoMemory){VRAM_, (const uint16_t *)PLTT,
                  (const uint16_t *)OAM, (const uint16_t *)REG_BASE});
    KeepGameAtStart();
    CtrPlatform_ReportMemory("before AgbMain");
    if (setjmp(sAgbMainEntry) == 0)
        CtrLog_Write(CTR_LOG_GAME, "entering AgbMain");
    else
        CtrLog_Write(CTR_LOG_GAME, "soft reset %lu: entering AgbMain again", (unsigned long)sResets);
    AgbMain();
    CtrPlatform_Fatal("AgbMain returned");
}

void CtrGame_WaitFrame(void)
{
    static MainCallback lastCallback;

    if (sFrames < 4)
        CtrLog_Write(CTR_LOG_GAME, "frame %lu: game reached VBlank wait", (unsigned long)sFrames);
    /* The answer to the frame's first link transfer, and the rest of its
     * transfers: the other emulator ran its frame while this one ran. */
    CtrCable_FrameEnd();
    /* The save's small writes this frame, to the file in one go. */
    Port_FlushFlash();
    CtrPlatform_SetBattleScene(gMain.inBattle);
    CtrPlatform_EndFrame();
    if (!CtrPlatform_BeginFrame())
    {
        CtrPlatform_Shutdown();
        exit(0);
    }
    /* After input is scanned, before the game reads its keys: a tap becomes
     * a request the field takes when it next reads input. */
    /* The link cable's first transfer for this frame (after the VBlank's
     * LinkVSync started it). */
    CtrCable_Frame();
    CtrBottom_Frame();
    CtrFrlgDexTop_Frame();
    /* Every five seconds, the active tasks: when a scene hangs, these say
     * what it waits on (addr2line the addresses against the ELF). */
    if (sFrames % 300 == 0)
    {
        char line[256];
        int n = snprintf(line, sizeof(line), "frame=%lu fade=%u tasks:", (unsigned long)sFrames,
                         (unsigned)gPaletteFade.active);
        for (int i = 0; i < NUM_TASKS && n < (int)sizeof(line) - 24; ++i)
            if (gTasks[i].isActive)
                n += snprintf(line + n, sizeof(line) - n, " %08lx/%d", (unsigned long)(uintptr_t)gTasks[i].func,
                              gTasks[i].data[0]);
        CtrLog_Write(CTR_LOG_GAME, "%s", line);
    }
    /* A callback change is the clearest marker of progress in the log. */
    if (gMain.callback2 != lastCallback)
    {
        lastCallback = gMain.callback2;
        CtrLog_Write(CTR_LOG_GAME, "frame=%lu cb2=%08lx state=%u DISPCNT=%04x",
                     (unsigned long)sFrames, (unsigned long)(uintptr_t)gMain.callback2,
                     gMain.state, GetGpuReg(REG_OFFSET_DISPCNT));
    }
}
