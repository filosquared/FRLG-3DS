/*
 * The place picked on the bottom screen's map, on the top screen: the wild
 * Pokémon found there (included by 3ds_frlg_bottom.c, after the cards: it
 * draws its top card with their shapes).
 *
 * A row for each way they are met - in the grass, surfing, with each rod,
 * by smashing rocks - and in each the Pokémon, with how often they come
 * (the game's own slot rates, averaged over the place's maps) and their
 * levels. One caught has a Poké Ball by it; one not yet seen is a shadow.
 * The tables are the game's (gWildMonHeaders), read for the maps whose
 * place on the map is the one picked, or the cave on its cell.
 */

#define ROUTE_MAX 12
enum { RM_GRASS, RM_SURF, RM_OLD, RM_GOOD, RM_SUPER, RM_ROCK, RM_COUNT };

typedef struct {
    u16 species;
    u16 rate;   /* summed over the tables, in percent */
    u8 minLevel, maxLevel;
} RouteMon;

static RouteMon sRouteMons[RM_COUNT][ROUTE_MAX];
static u8 sRouteCount[RM_COUNT], sRouteTables[RM_COUNT];

static const u8 sLandRates[LAND_WILD_COUNT] = {20, 20, 10, 10, 10, 10, 5, 5, 4, 4, 1, 1};
static const u8 sWaterRates[WATER_WILD_COUNT] = {60, 30, 5, 4, 1};
static const u8 sFishRates[FISH_WILD_COUNT] = {70, 30, 60, 20, 20, 40, 40, 15, 4, 1};

static void RouteAdd(u8 method, const struct WildPokemon *mons, int first, int count, const u8 *rates)
{
    sRouteTables[method]++;
    for (int s = first; s < first + count; ++s)
    {
        const struct WildPokemon *w = &mons[s];
        RouteMon *list = sRouteMons[method];
        int i;

        if (w->species == SPECIES_NONE || w->species >= NUM_SPECIES)
            continue;
        for (i = 0; i < sRouteCount[method] && list[i].species != w->species; ++i)
            ;
        if (i == sRouteCount[method])
        {
            if (i == ROUTE_MAX)
                continue;
            sRouteCount[method]++;
            list[i].species = w->species;
            list[i].rate = 0;
            list[i].minLevel = w->minLevel;
            list[i].maxLevel = w->maxLevel;
        }
        list[i].rate += rates[s];
        if (w->minLevel < list[i].minLevel)
            list[i].minLevel = w->minLevel;
        if (w->maxLevel > list[i].maxLevel)
            list[i].maxLevel = w->maxLevel;
    }
}

/* The tables of every map in the place (or the cave): FALSE when none. */
static bool8 RouteRead(u8 place, u8 cave)
{
    int total = 0;

    memset(sRouteCount, 0, sizeof(sRouteCount));
    memset(sRouteTables, 0, sizeof(sRouteTables));
    for (const struct WildPokemonHeader *h = gWildMonHeaders; h->mapGroup != 0xFF; ++h)
    {
        u8 sec = Overworld_GetMapHeaderByGroupAndId(h->mapGroup, h->mapNum)->regionMapSectionId;

        if (sec == MAPSEC_NONE || (sec != place && sec != cave))
            continue;
        if (h->landMonsInfo)
            RouteAdd(RM_GRASS, h->landMonsInfo->wildPokemon, 0, LAND_WILD_COUNT, sLandRates);
        if (h->waterMonsInfo)
            RouteAdd(RM_SURF, h->waterMonsInfo->wildPokemon, 0, WATER_WILD_COUNT, sWaterRates);
        if (h->fishingMonsInfo)
        {
            RouteAdd(RM_OLD, h->fishingMonsInfo->wildPokemon, 0, 2, sFishRates);
            RouteAdd(RM_GOOD, h->fishingMonsInfo->wildPokemon, 2, 3, sFishRates);
            RouteAdd(RM_SUPER, h->fishingMonsInfo->wildPokemon, 5, 5, sFishRates);
        }
        if (h->rockSmashMonsInfo)
            RouteAdd(RM_ROCK, h->rockSmashMonsInfo->wildPokemon, 0, ROCK_WILD_COUNT, sWaterRates);
    }
    for (int m = 0; m < RM_COUNT; ++m)
    {
        /* the commonest first */
        for (int i = 1; i < sRouteCount[m]; ++i)
            for (int j = i; j > 0 && sRouteMons[m][j - 1].rate < sRouteMons[m][j].rate; --j)
            {
                RouteMon t = sRouteMons[m][j];

                sRouteMons[m][j] = sRouteMons[m][j - 1];
                sRouteMons[m][j - 1] = t;
            }
        total += sRouteCount[m];
    }
    return total != 0;
}

/* A Pokémon's icon, at 1x or 2x, or its shadow. */
static void RouteIcon(u16 species, int x, int y, bool8 shadow, int scale)
{
    const u8 *tiles = GetMonIconTiles(GetIconSpecies(species, 0), FALSE);
    const u16 *pal = GetValidMonIconPalettePtr(species);

    for (int t = 0; t < 16; ++t)
    {
        const u8 *tile = tiles + t * 32;

        for (int row = 0; row < 8; ++row)
            for (int col = 0; col < 8; ++col)
            {
                u8 byte = tile[row * 4 + col / 2];
                u8 index = col & 1 ? byte >> 4 : byte & 15;

                if (!index)
                    continue;
                for (int py = 0; py < scale; ++py)
                    for (int px = 0; px < scale; ++px)
                        Put(x + ((t & 3) * 8 + col) * scale + px, y + ((t >> 2) * 8 + row) * scale + py,
                            shadow ? C565(0x5C, 0x68, 0x80) : Rgb565(pal[index]));
            }
    }
}

static void RouteBall(int x, int y)
{
    FlatBox(x, y, 9, 9, 5, C_BALL_RED, 16);
    FillRect(x, y + 4, 9, 1, C565(0x30, 0x30, 0x38));
    FlatBox(x, y + 5, 9, 4, 2, C_WHITE, 16);
    FlatBox(x + 3, y + 3, 3, 3, 1, C_WHITE, 16);
}

static void DrawRouteCard(u8 place, u8 cave)
{
    static const char *const methods[RM_COUNT] = {"GRASS", "SURF", "OLD ROD", "GOOD ROD", "SUPER ROD", "ROCKS"};
    static const u16 colours[RM_COUNT] = {
        C565(0x48, 0xA8, 0x48), C565(0x40, 0x88, 0xE0), C565(0x88, 0x70, 0x50),
        C565(0x50, 0x90, 0xB0), C565(0x90, 0x58, 0xC8), C565(0xA0, 0x78, 0x48),
    };
    const u16 top = C565(0x26, 0x34, 0x4A), bottom = C565(0x14, 0x1C, 0x2A);
    u8 buf[40];
    int rows = 0, rowH, y, caught = 0, all = 0;

    SoftBox(0, 0, TOPCARD_W, TOPCARD_H, 0, top, Mix(top, bottom, 1, 2), Mix(top, bottom, 1, 2), bottom, 16);
    CardStripes(C_WHITE, 2);
    /* the place, and how many of its Pokémon are caught */
    GetMapName(buf, cave != MAPSEC_NONE && place == MAPSEC_NONE ? cave : place, 0);
    DrawLabel(&sNormal, buf, 10 + StrWidth(&sNormal, buf), 6, 2, C_WHITE, C565(0x10, 0x18, 0x28));
    for (int m = 0; m < RM_COUNT; ++m)
    {
        if (sRouteCount[m])
            rows++;
        for (int i = 0; i < sRouteCount[m]; ++i)
        {
            u16 dex = SpeciesToNationalPokedexNum(sRouteMons[m][i].species);
            bool8 dup = FALSE;

            for (int pm = 0; pm < m && !dup; ++pm)
                for (int pi = 0; pi < sRouteCount[pm]; ++pi)
                    dup |= sRouteMons[pm][pi].species == sRouteMons[m][i].species;
            for (int pi = 0; pi < i && !dup; ++pi)
                dup |= sRouteMons[m][pi].species == sRouteMons[m][i].species;
            if (dup)
                continue;
            all++;
            caught += GetSetPokedexFlag(dex, FLAG_GET_CAUGHT) ? 1 : 0;
        }
    }
    {
        int w;

        snprintf((char *)buf, sizeof(buf), "CAUGHT %d/%d", caught, all);
        Ascii((const char *)buf, buf, sizeof(buf));
        w = StrWidth(&sSmall, buf) + 16;
        FlatBox(TOPCARD_W - 8 - w, 10, w, 18, 9, caught == all ? C565(0xD8, 0x50, 0x48) : C565(0x40, 0x50, 0x68), 16);
        DrawLabel(&sSmall, buf, TOPCARD_W - 8 - w / 2, 12, 1, C_WHITE, C565(0x10, 0x18, 0x28));
    }
    rowH = rows ? (TOPCARD_H - 42) / rows : 0;
    if (rowH > 90)
        rowH = 90;
    y = 40;
    for (int m = 0; m < RM_COUNT; ++m)
    {
        int x = 84, tables = sRouteTables[m] ? sRouteTables[m] : 1;
        /* at 2x when the row is tall enough and they fit across */
        int scale = rowH >= 84 && sRouteCount[m] * 92 <= TOPCARD_W - 90 ? 2 : 1;
        int cellW = scale == 2 ? 92 : 54, iconH = 32 * scale;

        if (!sRouteCount[m])
            continue;
        FlatBox(6, y + 2, TOPCARD_W - 12, rowH - 4, 8, C_BLACK, 6);
        FlatBox(10, y + (rowH - 18) / 2, 68, 18, 9, colours[m], 16);
        DrawLabel(&sSmall, Ascii(methods[m], buf, sizeof(buf)), 44, y + (rowH - 18) / 2 + 2, 1, C_WHITE,
                  Mix(colours[m], C_BLACK, 1, 2));
        int shown = 0;

        for (int i = 0; i < sRouteCount[m] && x + cellW - 2 <= TOPCARD_W - 6; ++i, x += cellW, ++shown)
        {
            const RouteMon *r = &sRouteMons[m][i];
            u16 dex = SpeciesToNationalPokedexNum(r->species);
            bool8 seen = GetSetPokedexFlag(dex, FLAG_GET_SEEN), got = GetSetPokedexFlag(dex, FLAG_GET_CAUGHT);
            int iy = y + (rowH - iconH - 12) / 2;
            u32 rate = (r->rate + tables / 2) / tables;

            RouteIcon(r->species, x + (scale == 2 ? 2 : -2), iy - 2 * scale, !seen, scale);
            if (got)
                RouteBall(x + cellW - 16, iy + 2);
            /* how often, by the icon; the levels under it */
            snprintf((char *)buf, sizeof(buf), "%lu%%", (unsigned long)(rate ? rate : 1));
            Ascii((const char *)buf, buf, sizeof(buf));
            DrawStrRight(&sSmall, buf, x + cellW - 4, iy + iconH / 2 - 2, seen ? C565(0xF8, 0xE0, 0x90) : C565(0x98, 0xA4, 0xB4),
                         C565(0x10, 0x18, 0x28));
            snprintf((char *)buf, sizeof(buf), r->minLevel == r->maxLevel ? "Lv%u" : "Lv%u-%u", r->minLevel, r->maxLevel);
            Ascii((const char *)buf, buf, sizeof(buf));
            DrawLabel(&sSmall, buf, x + (cellW - 4) / 2, iy + iconH - 2, 1, seen ? C_WHITE : C565(0x98, 0xA4, 0xB4),
                      C565(0x10, 0x18, 0x28));
        }
        if (shown < sRouteCount[m]) /* the rarest that don't fit: how many */
        {
            snprintf((char *)buf, sizeof(buf), "+%d", sRouteCount[m] - shown);
            Ascii((const char *)buf, buf, sizeof(buf));
            DrawStrRight(&sSmall, buf, TOPCARD_W - 10, y + rowH - 14, C565(0x98, 0xA4, 0xB4), C565(0x10, 0x18, 0x28));
        }
        y += rowH;
    }
}

/* CardFrame: TRUE while the map shows a place with wild Pokémon. */
static bool8 RouteCardFrame(void)
{
    u8 type, place, cave;
    u32 hash;

    if (!sShowMap || sView.screen != SCREEN_MAP || gMain.inBattle)
        return FALSE;
    place = CellPlace(sView.curX, sView.curY, &type);
    cave = sView.curX >= 0 && sView.curY >= 0 && sView.curX < MAP_CELLS_W && sView.curY < MAP_CELLS_H
         ? sCellDungeon[sView.curY * MAP_CELLS_W + sView.curX] : MAPSEC_NONE;
    if (place == MAPSEC_NONE && cave == MAPSEC_NONE)
        return FALSE;
    hash = 0x52F1u ^ (u32)place << 8 ^ (u32)cave << 16 ^ (u32)GetNationalPokedexCount(FLAG_GET_CAUGHT) << 24
         ^ (u32)GetNationalPokedexCount(FLAG_GET_SEEN) << 4;
    static u32 sNoneHash;

    if (sCardKind == CARD_ROUTE && hash == sCardHash)
        return TRUE;
    if (hash == sNoneHash) /* read already: no wild Pokémon there */
        return FALSE;
    if (!RouteRead(place, cave))
    {
        sNoneHash = hash;
        return FALSE;
    }
    sNoneHash = 0;
    Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
    DrawRouteCard(place, cave);
    Target(sCanvas, W, H);
    CardShow(CTR_CARD_PLAIN);
    sCardKind = CARD_ROUTE;
    sCardHash = hash;
    return TRUE;
}
