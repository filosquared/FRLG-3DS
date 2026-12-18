/*
 * The Pokédex device on the top screen, FireRed's game side (3ds_dex_top.h).
 *
 * While the touch Pokédex is open on the bottom screen (3ds_frlg_dex.inc),
 * the top screen shows the Emerald build's device in place of the field:
 * the Pokémon picked in the list or on its page, its front picture at 2x
 * over the battle terrain of where it is met, both decoded here from the
 * game's own data. A Pokémon not yet seen leaves the window empty. While
 * the list is dragged, the window keeps what it shows rather than decoding
 * every Pokémon scrolled past.
 */
#include <string.h>

#include "global.h"
#include "main.h"
#include "data.h"
#include "decompress.h"
#include "pokemon.h"
#include "overworld.h"
#include "wild_encounter.h"
#include "constants/battle.h"
#include "constants/maps.h"
#include "constants/map_types.h"
#include "constants/species.h"
#include "characters.h"

#include "3ds_video.h"
#include "3ds_dex_top.h"

/* 3ds_frlg_dex.inc: the touch Pokédex. */
bool8 CtrDex_IsOpen(void);
u16 CtrDex_Shown(void);
bool8 CtrDex_Scrolling(void);
/* battle_bg.c */
void CtrBattleBg_Terrain(u8 terrain, const u32 **tiles, const u32 **tilemap, const u32 **palette);
/* 3ds_video.c */
void CtrVideo_SetDexTopAlone(bool alone);

#define FRAME_BYTES (CTR_DEX_TOP_DIM * CTR_DEX_TOP_DIM / 2)

static bool8 sOpen;
static u16 sShown;
/* The terrain whose backdrop the native side holds whole, or -1. */
static s16 sBackdropTerrain = -1;

/* LZ77 data into a buffer of `capacity` bytes; the size from its header. */
static u32 Unlz(const void *src, void *dst, u32 capacity)
{
    const u8 *res = src;
    u32 header, size;

    if (!res)
        return 0;
    header = res[0] | (res[1] << 8) | (res[2] << 16) | ((u32)res[3] << 24);
    size = header >> 8;
    if ((header & 0xFF) != 0x10 || size == 0 || size > capacity)
        return 0;
    LZ77UnCompWram(res, dst);
    return size;
}

/* A 64x64 picture's frames (`frames` at most) from LZ77 4bpp tiles and an
 * LZ77 palette, as RGBA5551 (0 = transparent); how many were there. Also
 * the top screen's cards' (3ds_frlg_card.inc). */
unsigned CtrFrlg_DecodePic(const void *lzTiles, const void *lzPal, u16 *out, unsigned frames)
{
    static u8 tiles[2 * FRAME_BYTES];
    static u16 pal[16];
    u32 size = Unlz(lzTiles, tiles, sizeof(tiles));
    unsigned have;

    if (size < FRAME_BYTES || Unlz(lzPal, pal, sizeof(pal)) != sizeof(pal))
        return 0;
    have = size / FRAME_BYTES;
    if (have > frames) have = frames;
    for (unsigned f = 0; f < have; ++f)
        for (unsigned y = 0; y < CTR_DEX_TOP_DIM; ++y)
            for (unsigned x = 0; x < CTR_DEX_TOP_DIM; ++x)
            {
                unsigned tile = f * 64 + (y / 8) * 8 + x / 8;
                u8 v = (tiles[tile * 32 + (y & 7) * 4 + (x & 7) / 2] >> ((x & 1) * 4)) & 15;

                out[f * CTR_DEX_TOP_DIM * CTR_DEX_TOP_DIM + y * CTR_DEX_TOP_DIM + x] = v ? CtrVideo_RGBA5551(pal[v]) : 0;
            }
    return have;
}

/* A species' front picture: one frame, as the device animates its own. */
static unsigned DecodePicture(u16 species, u16 *out)
{
    return CtrFrlg_DecodePic(gMonFrontPicTable[species].data, gMonPaletteTable[species].data, out, 1);
}

/* A species' name in ASCII capitals (the window's font). */
static void AsciiName(u16 species, char *out, unsigned size)
{
    const u8 *s = gSpeciesNames[species];
    unsigned n = 0;

    while (*s != EOS && n + 1 < size)
    {
        u8 c = *s++;

        if (c >= CHAR_A && c < CHAR_A + 26) out[n++] = 'A' + (c - CHAR_A);
        else if (c >= CHAR_a && c < CHAR_a + 26) out[n++] = 'A' + (c - CHAR_a);
        else if (c >= CHAR_0 && c < CHAR_0 + 10) out[n++] = '0' + (c - CHAR_0);
        else if (c == CHAR_PERIOD) out[n++] = '.';
        else if (c == CHAR_HYPHEN) out[n++] = '-';
        else if (c == CHAR_SPACE) out[n++] = ' ';
    }
    out[n] = 0;
}

/*
 * The backdrop: the battle terrain where the species is first met in the
 * wild encounter tables - tall grass (a cave's underground), a pond's water,
 * a mountain's rock for Rock Smash - or, for one never met wild, one by its
 * type. Decoded into 256x128 pixels as the battle loads it (palettes 2-4).
 */
static bool8 InTable(const struct WildPokemonInfo *info, unsigned count, u16 species)
{
    if (info == NULL) return FALSE;
    for (unsigned i = 0; i < count; ++i)
        if (info->wildPokemon[i].species == species) return TRUE;
    return FALSE;
}

static u8 TerrainOf(u16 species)
{
    for (unsigned i = 0; gWildMonHeaders[i].mapGroup != MAP_GROUP(MAP_UNDEFINED); ++i)
    {
        const struct WildPokemonHeader *h = &gWildMonHeaders[i];
        const struct MapHeader *map = Overworld_GetMapHeaderByGroupAndId(h->mapGroup, h->mapNum);
        u8 type = map ? map->mapType : MAP_TYPE_ROUTE;

        if (InTable(h->landMonsInfo, LAND_WILD_COUNT, species))
            return type == MAP_TYPE_UNDERGROUND ? BATTLE_TERRAIN_CAVE : BATTLE_TERRAIN_GRASS;
        if (InTable(h->waterMonsInfo, WATER_WILD_COUNT, species) || InTable(h->fishingMonsInfo, FISH_WILD_COUNT, species))
            return type == MAP_TYPE_UNDERGROUND ? BATTLE_TERRAIN_CAVE : BATTLE_TERRAIN_POND;
        if (InTable(h->rockSmashMonsInfo, ROCK_WILD_COUNT, species))
            return BATTLE_TERRAIN_MOUNTAIN;
    }
    switch (gSpeciesInfo[species].types[0])
    {
    case TYPE_WATER: return BATTLE_TERRAIN_WATER;
    case TYPE_ROCK: case TYPE_GROUND: case TYPE_STEEL: case TYPE_DARK: return BATTLE_TERRAIN_CAVE;
    case TYPE_FIRE: case TYPE_DRAGON: return BATTLE_TERRAIN_MOUNTAIN;
    case TYPE_PSYCHIC: case TYPE_GHOST: return BATTLE_TERRAIN_BUILDING;
    default: return BATTLE_TERRAIN_GRASS;
    }
}

static void Backdrop(u16 species)
{
    static u8 tiles[8192];
    /* 512 pixels wide: two screen blocks, the left one first. */
    static u16 map[2 * 32 * 32];
    static u16 pal[3 * 16];
    static u16 row[CTR_DEX_TOP_BACKDROP_W];
    u8 terrain = TerrainOf(species);
    const u32 *t, *m, *p;

    if (terrain == sBackdropTerrain && CtrDexTop_BackdropComplete())
        return;
    sBackdropTerrain = -1;
    CtrDexTop_BackdropBegin();
    CtrBattleBg_Terrain(terrain, &t, &m, &p);
    if (Unlz(t, tiles, sizeof(tiles)) == 0 || Unlz(m, map, sizeof(map)) == 0 || Unlz(p, pal, sizeof(pal)) < sizeof(pal))
        return;
    for (unsigned y = 0; y < CTR_DEX_TOP_BACKDROP_H; ++y)
    {
        for (unsigned x = 0; x < CTR_DEX_TOP_BACKDROP_W; ++x)
        {
            u16 entry = map[(y / 8) * 32 + x / 8];
            unsigned tile = entry & 0x3ff, palette = entry >> 12;
            unsigned tx = (entry & 0x400) ? 7 - (x & 7) : (x & 7), ty = (entry & 0x800) ? 7 - (y & 7) : (y & 7);
            u8 v = tile < 256 ? (tiles[tile * 32 + ty * 4 + tx / 2] >> ((tx & 1) * 4)) & 15 : 0;
            u16 colour = palette >= 2 && palette < 5 ? pal[(palette - 2) * 16 + v] : pal[0];

            row[x] = CtrVideo_RGBA5551(colour);
        }
        CtrDexTop_BackdropRow(y, row);
    }
    sBackdropTerrain = terrain;
}

static void Show(u16 national)
{
    static u16 picture[CTR_DEX_TOP_FRAMES][CTR_DEX_TOP_DIM * CTR_DEX_TOP_DIM];
    char name[CTR_DEX_TOP_NAME];
    u16 species = national ? NationalPokedexNumToSpecies(national) : SPECIES_NONE;
    unsigned frames = species != SPECIES_NONE ? DecodePicture(species, picture[0]) : 0;

    if (frames == 0)
    {
        CtrDexTop_Show(0, NULL, 0, NULL);
        return;
    }
    AsciiName(species, name, sizeof(name));
    CtrDexTop_Show(national, picture[0], frames, name);
    Backdrop(species);
}

/* Once a frame, after the bottom screen's. */
void CtrFrlgDexTop_Frame(void)
{
    u16 national;

    if (!CtrDex_IsOpen())
    {
        if (sOpen)
        {
            CtrDexTop_Hide();
            CtrVideo_SetDexTopAlone(false);
        }
        sOpen = FALSE;
        sShown = 0;
        return;
    }
    national = CtrDex_Shown();
    if (sOpen && CtrDex_Scrolling())
        return;
    if (!sOpen || national != sShown)
    {
        sOpen = TRUE;
        sShown = national;
        Show(national);
        CtrVideo_SetDexTopAlone(true);
    }
}
