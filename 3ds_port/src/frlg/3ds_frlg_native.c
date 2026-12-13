/*
 * FireRed/LeafGreen: the native side of the Emerald build's features that
 * this first stage of the port leaves out (frlg.mk). The compositor and the
 * platform loop ask them what they are doing; here none of them is ever on.
 *
 *   - the voxel overworld and its swoop (src/voxel/), and the voxel battle;
 *   - the Pokedex on the top screen (3ds_dex_top.c);
 *   - the battle's info boxes at the screen's resolution (3ds_battle_hud.c);
 *   - local wireless play (3ds_local.c);
 *   - the bottom screen's interface and the Game Corner's backdrops;
 *   - the Emerald screens the compositor knows by name (the title screen's
 *     Rayquaza, the Pokedex and PokeNav backdrops, the battle's slide-in).
 *
 * Native translation unit: libctru headers, no game headers.
 */
#include <3ds.h>
#include <citro3d.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "3ds_platform.h"
#include "3ds_input.h"
#include "3ds_daynight.h"
#include "3ds_battle_hud.h"
#include "3ds_map_events.h"
#include "../voxel/ctr_voxel.h"
#include "../voxel/voxel_swoop.h"
#include "../voxel/voxel_battle.h"

/* ── Voxel world ─────────────────────────────────────────────────────────── */
static CtrVoxelStats sVoxelStats;

/* Nothing to set up: video init must go on, and IsAvailable keeps it off. */
bool CtrVoxel_Init(void) { return true; }
void CtrVoxel_Shutdown(void) {}
bool CtrVoxel_Update(void) { return false; }
void CtrVoxel_Draw(C3D_RenderTarget *target, int eye) { (void)target; (void)eye; }
void CtrVoxel_AfterSubmit(uint64_t frameBeginTick) { (void)frameBeginTick; }
void CtrVoxel_NoteFrameWait(uint64_t waitTick) { (void)waitTick; }
void CtrVoxel_Idle(void) {}
bool CtrVoxel_IsAvailable(void) { return false; }
bool CtrVoxel_IsAvailableForBattle(void) { return false; }
bool CtrVoxel_IsWarmingUp(void) { return false; }
bool CtrVoxel_InBattle(void) { return false; }
void CtrVoxel_BeginBattle(void) {}
void CtrVoxel_EndBattle(void) {}
void CtrVoxel_BattleIntro(CtrVoxelBattleIntro *intro) { memset(intro, 0, sizeof(*intro)); }
void CtrVoxel_SetBattleFrame(bool introSliding, float shakeX, float shakeY)
{
    (void)introSliding; (void)shakeX; (void)shakeY;
}
float CtrVoxel_Bloom(void) { return 0.0f; }
const C3D_Tex *CtrVoxel_Gloom(float *x, float *y, float *size, float *amount)
{
    (void)x; (void)y; (void)size; (void)amount;
    return NULL;
}
bool CtrVoxel_DrawsFog(void) { return false; }
bool CtrVoxel_DrawsWeather(void) { return false; }
const CtrVoxelStats *CtrVoxel_GetStats(void) { return &sVoxelStats; }
bool CtrVoxel_HoldsVram(void) { return false; }
void CtrVoxel_ParkVram(void) {}
bool CtrVoxel_UnparkVram(void) { return true; }
unsigned long CtrVoxel_ReleaseIdleVram(void) { return 0; }
unsigned long CtrVoxel_ReleaseIdleVramFor(uint32_t bytes, bool inView) { (void)bytes; (void)inView; return 0; }
float CtrVoxel_OverlayParallax(void) { return 0.0f; }
bool CtrVoxel_PlayerLightSpot(float *x, float *y, float *scaleX, float *scaleY)
{
    (void)x; (void)y; (void)scaleX; (void)scaleY;
    return false;
}
bool CtrVoxel_ProjectPictureTile(float tileX, float tileY, float *screenX, float *screenY)
{
    (void)tileX; (void)tileY; (void)screenX; (void)screenY;
    return false;
}
void CtrVoxel_SetBrightness(float backgrounds, float sprites, bool white)
{
    (void)backgrounds; (void)sprites; (void)white;
}
void CtrVoxel_SetStereo(float slider) { (void)slider; }
void CtrVoxel_SetSwoop(float t, float height, bool cards, bool shadows)
{
    (void)t; (void)height; (void)cards; (void)shadows;
}
float CtrVoxel_SwoopNeutral(void) { return 0.0f; }

bool VoxelSwoop_Active(const VoxelSwoop *s) { (void)s; return false; }
void VoxelSwoop_Begin(VoxelSwoop *s, bool toVoxel, bool canSwoop) { (void)s; (void)toVoxel; (void)canSwoop; }
void VoxelSwoop_Cancel(VoxelSwoop *s) { (void)s; }
void VoxelSwoop_Frame(const VoxelSwoop *s, VoxelSwoopFrame *out) { (void)s; memset(out, 0, sizeof(*out)); }
void VoxelSwoop_LoseVoxel(VoxelSwoop *s) { (void)s; }
bool VoxelSwoop_ShowsVoxel(const VoxelSwoop *s) { (void)s; return false; }
void VoxelSwoop_Step(VoxelSwoop *s) { (void)s; }

bool VoxelBattle_IsLink(void) { return false; }
unsigned VoxelBattle_Shadows(VoxelBattleShadow *out, unsigned max) { (void)out; (void)max; return 0; }

/* ── Pokedex on the top screen ───────────────────────────────────────────── */
bool CtrDexTop_Active(void) { return false; }
void CtrDexTop_DrawEye(float sign, float slider) { (void)sign; (void)slider; }
void CtrDexTop_Idle(void) {}
void CtrDexTop_Upload(void) {}

/* ── Battle info boxes ───────────────────────────────────────────────────── */
const uint32_t *CtrBattleHud_BoxArt(bool middle, int *x, int *y, int *w, int *h)
{
    (void)middle; (void)x; (void)y; (void)w; (void)h;
    return NULL;
}
const CtrHudBox *CtrBattleHud_Boxes(void) { return NULL; }
void CtrBattleHud_LiftPlayerTrainer(int lift) { (void)lift; }
bool CtrBattleHud_Ready(void) { return false; }
void CtrBattleHud_Uploaded(unsigned index) { (void)index; }

/* ── Local wireless ──────────────────────────────────────────────────────── */
void LocalLink_Init(void) {}
void LocalLink_Shutdown(void) {}
uint8_t LocalLink_InSession(void) { return 0; }
void LocalLink_LeaveBeforeSleep(void) {}
void LocalLink_AfterWake(void) {}

/* ── Day and night: FireRed and LeafGreen have no clock ──────────────────── */
static const CtrDayNightLight sNoon;
void CtrDayNight_Update(void) {}
void CtrDayNight_Resume(void) {}
const CtrDayNightLight *CtrDayNight_Get(void) { return &sNoon; }
CtrDayNightBlend CtrDayNight_Moonlight(const CtrDayNightLight *light, float fade, const float fadeRgb[3])
{
    CtrDayNightBlend none;

    (void)light; (void)fade; (void)fadeRgb;
    memset(&none, 0, sizeof(none));
    return none;
}

/* ── Bottom screen and the rest ──────────────────────────────────────────── */
void CtrBottom_OnResume(void) {}
void CtrCornerArt_Felt(uint16_t *pattern, uint16_t *trim, uint16_t table) { (void)pattern; (void)trim; (void)table; }
void CtrCornerArt_Wall(uint16_t *pattern, uint16_t *trim) { (void)pattern; (void)trim; }
void CtrCycle_Input(CtrInputSample *sample) { (void)sample; }
void CtrSprites_Report(void) {}
void CtrAssets_StopWarmup(void) {}

/* Emerald screens the compositor recognises: none of them is up. */
int CtrTitleScreen_RayquazaBg(void) { return -1; }
int CtrPokedex_Backdrop(void) { return -1; }
int CtrPokenavList_Bg(void) { return -1; }
unsigned char CtrBattleBg_MoveBgShown(void) { return 0; }
unsigned char CtrBattleIntro_Sliding(void) { return 0; }

/* Profiler counters for systems FireRed doesn't have yet. */
void CtrVoxel_ArenaUse(uint32_t *chunkUsed, uint32_t *chunkLargest, uint32_t *pageUsed, uint32_t *pageLargest)
{
    *chunkUsed = *chunkLargest = *pageUsed = *pageLargest = 0;
}
void CtrMap_Counts(uint32_t *cells, uint32_t *collision, uint32_t *reloads)
{
    *cells = *collision = *reloads = 0;
}
