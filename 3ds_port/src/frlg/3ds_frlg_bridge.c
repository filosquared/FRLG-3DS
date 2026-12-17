/*
 * FireRed/LeafGreen: what the GBA hardware did for the game, on the game's
 * side of the boundary (game headers, no libctru). The Emerald build's
 * 3ds_game_bridge.c without the real-time clock (FRLG has none) and without
 * the bottom screen's keys, plus the asset hooks the shared platform layer
 * calls: in this build the graphics are linked as they are (frlg.mk), so a
 * pointer to one is already the data.
 */
#include <stdlib.h>
#include "global.h"
#include "main.h"
#include "gba/flash_internal.h"
#include "port_platform.h"
#include "port_log.h"
#include "3ds_platform.h"
#include "3ds_audio.h"
#include "3ds_input.h"
#include "3ds_log.h"

void CtrEmu_Reset(void)
{
    memset(REG_BASE, 0, 0x400);
    memset(PLTT, 0, PLTT_SIZE);
    memset(VRAM_, 0, VRAM_SIZE);
    memset(OAM, 0, OAM_SIZE);
    /* The GBA powers up with the affine backgrounds at 1:1. Scenes that use
     * BG2 as an affine layer without setting its matrix (Oak's speech, in
     * mode 1) rely on it; at 0 the layer is one stretched pixel. */
    REG_BG2PA = 0x100;
    REG_BG2PD = 0x100;
    REG_BG3PA = 0x100;
    REG_BG3PD = 0x100;
    REG_IME = 1;
    REG_KEYINPUT = KEYS_MASK;
    INTR_CHECK = 0;
    INTR_VECTOR = NULL;
}

void CtrEmu_BeginVBlank(void)
{
    REG_VCOUNT = 160;
    REG_DISPSTAT |= DISPSTAT_VBLANK;
    REG_IF |= INTR_FLAG_VBLANK;
}

void CtrEmu_EndVBlank(void)
{
    REG_DISPSTAT &= ~DISPSTAT_VBLANK;
    REG_IF &= ~INTR_FLAG_VBLANK;
    REG_VCOUNT = 0;
}

/* A tap on the touch screen's message box, as an A press. */
u16 CtrBottom_ExtraKeys(void);
/* The touch Pokédex has the buttons: the game gets none. */
bool8 CtrBottom_HoldsKeys(void);

u16 Platform_GetKeyInput(void)
{
    const CtrInput *input = CtrInput_Get();
    u16 held = input->held | CtrBottom_ExtraKeys();

    if (CtrBottom_HoldsKeys())
    {
        REG_KEYINPUT = KEYS_MASK;
        return 0;
    }

    /* Y is the 3DS's own SELECT, as in the Emerald build. */
    if (input->physicalHeld & CTR_KEY_Y)
        held |= SELECT_BUTTON;
    REG_KEYINPUT = held ^ KEYS_MASK;
    return held;
}

/* AgbMain owns the loop: this is the game's frame boundary. */
void CtrGame_WaitFrame(void);
void VBlankIntrWait(void) { CtrGame_WaitFrame(); }

/* At once, as on the GBA: DoSoftReset expects SoftReset not to return. */
void SoftReset(u32 flags)
{
    (void)flags;
    CtrGame_SoftReset();
}

/*
 * Port_WriteFlash commits each sector to the file as the game writes it;
 * only small writes wait for the end of the frame (3ds_compat.c).
 */
void Platform_StoreSaveFile(void)
{
    Port_FlushFlash();
}

void Platform_ReadFlash(u16 sector, u32 offset, void *dest, u32 size)
{
    u32 address = ((u32)sector << 12) + offset;

    if (address >= sizeof(FLASH_BASE) || size > sizeof(FLASH_BASE) - address)
    {
        CtrLog_Write(CTR_LOG_ERROR, "flash read out of range: %lu+%lu",
                     (unsigned long)address, (unsigned long)size);
        return;
    }
    memcpy(dest, FLASH_BASE + address, size);
}

void Platform_QueueAudio(s32 *samples, s32 count)
{
    /* One mixer frame per VBlank, in bytes: four per sample, two per frame. */
    CtrAudio_Queue(samples, count / (s32)(2 * sizeof(s32)));
}

/* ── Assets: linked in place ─────────────────────────────────────────────── */
bool Port_IsAssetStub(const void *ptr) { (void)ptr; return false; }
const char *Port_GetAssetPath(const void *ptr) { (void)ptr; return NULL; }
u32 Port_GetAssetSize(const void *ptr) { (void)ptr; return 0; }
u32 Port_GetAssetSizeExact(const void *base) { (void)base; return 0; }
u32 Port_GetAssetSizeSized(const void *ptr, u32 size) { (void)ptr; return size; }
bool Port_LoadAssetToBuffer(const char *path, void *dest, u32 maxSize)
{
    (void)path; (void)dest; (void)maxSize;
    return false;
}
bool Port_LoadAssetPointerToBuffer(const void *ptr, void *dest, u32 maxSize)
{
    (void)ptr; (void)dest; (void)maxSize;
    return false;
}
bool Port_LoadAssetPointerToBufferSized(const void *ptr, void *dest, u32 size)
{
    (void)ptr; (void)dest; (void)size;
    return false;
}
bool Port_LoadAssetRangeToBuffer(const void *base, u32 offset, void *dest, u32 size)
{
    memcpy(dest, (const u8 *)base + offset, size);
    return true;
}
const void *Port_ResolveAssetPointer(const void *ptr) { return ptr; }
const void *Port_ResolveAssetPointerSized(const void *ptr, u32 size) { (void)size; return ptr; }
const void *Port_ResolveAssetPointerInContainingAsset(const void *ptr, u32 size) { (void)size; return ptr; }
const void *Port_ResolveFontPointer(const void *ptr) { return ptr; }
u32 Port_GetDecompressedAssetSize(const void *ptr)
{
    const u8 *bytes = ptr;
    return bytes ? (u32)bytes[1] | (u32)bytes[2] << 8 | (u32)bytes[3] << 16 : 0;
}
void Port_AssetPreload(void) {}
void Port_TransformAsset(const char *path, unsigned char *data, unsigned size)
{
    (void)path; (void)data; (void)size;
}
void Port_TransformDecompressed(const void *source, void *data, unsigned size)
{
    (void)source; (void)data; (void)size;
}
void Port_PreloadLatinFonts(void) {}
const unsigned char *Port_LatinGlyph(unsigned font, unsigned char code, int *width)
{
    (void)font; (void)code; (void)width;
    return NULL;
}
void Port_VisitGameHeap(void (*visit)(const void *, u32)) { (void)visit; }

/* ── GBA-only leftovers the decomp still references ───────────────────── */

/* AGBPrint goes to debug hardware the 3DS doesn't have. FireRed rev 0
 * ships with asserts enabled, so keep them quiet rather than fatal. */
void AGBPrintInit(void) {}
void AGBAssert(const char *pFile, int nLine, const char *pExpression, int nStopProgram)
{
    (void)pFile; (void)nLine; (void)pExpression; (void)nStopProgram;
}

/* rom_header.s isn't linked; Mystery Gift compares these with the save. */
#ifdef LEAFGREEN
const char RomHeaderGameCode[GAME_CODE_LENGTH] = {'B', 'P', 'G', 'E'};
#else
const char RomHeaderGameCode[GAME_CODE_LENGTH] = {'B', 'P', 'R', 'E'};
#endif
const char RomHeaderSoftwareVersion = 0;

/* BIOS Div from libagbsyscall (wireless adapter code). */
s32 Div(s32 num, s32 denom)
{
    return denom ? num / denom : 0;
}

/* The Berry Fix multiboot program isn't built; the title-screen combo that
 * opens it falls back to the title screen's own callback. */
extern void CB2_InitTitleScreen(void);
void CB2_InitBerryFixProgram(void)
{
    SetMainCallback2(CB2_InitTitleScreen);
}
