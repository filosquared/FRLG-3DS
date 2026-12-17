/*
 * Battle entrances, after Black and White's (included by 3ds_frlg_bottom.c
 * after 3ds_frlg_card.inc, whose canvas and shapes it uses; shown on the
 * top screen with CtrTopCard_Show, drawn again every frame).
 *
 * A trainer: the VS screen. The top screen splits on a slant, the trainer's
 * side in the trainer's colours (a Gym Leader's or an Elite Four member's
 * type, the Champion's gold, the rival's blue, Team Rocket's red) and yours
 * in navy, light streaking across each side the other way. The two of you
 * slide in from the edges, "VS" slams down on the split with a flash, and
 * your names slide in under you. Then the picture folds into the split and
 * the battle opens.
 *
 * A legendary Pokémon (BATTLE_TYPE_LEGENDARY): its silhouette over turning
 * rays in the dark, then a flash, and it is there in colour with its name.
 *
 * The field's own flash plays first (ENTRANCE_DELAY); the game's transition
 * runs under the card and isn't done (battle_transition.c,
 * IsBattleTransitionDone) until the card has folded away, so the battle
 * starts as it ends. A or B moves it on once the names are in. EXTRAS'
 * VS SCREENS turns it off.
 */

#define ENTRANCE_DELAY 14       /* the field's flash before the card */
#define ENTRANCE_SAFETY (60 * 12) /* never hold the battle longer */
#define ENT_FLASH 6             /* the opening flash */
#define ENT_SLIDE_FROM 3        /* the two of you slide in */
#define ENT_SLIDE_TO 17
#define ENT_VS_AT 15            /* "VS" slams down */
#define ENT_PLATES_FROM 18      /* the names slide in */
#define ENT_PLATES_TO 28
#define ENT_SKIP_FROM 32        /* A or B moves it on from here */
#define ENT_FOLD 12             /* the fold into the split */
#define ENT_REVEAL_AT 46        /* the legendary's flash */

enum { ENT_NONE, ENT_VS, ENT_LEGEND };

static u8 sEntKind;
static bool8 sEntHold, sEntSawDone;
static u16 sEntFrames, sEntT, sEntEnd;
static u16 sEntOppPic[CTR_DEX_TOP_DIM * CTR_DEX_TOP_DIM], sEntMePic[CTR_DEX_TOP_DIM * CTR_DEX_TOP_DIM];
static bool8 sEntHaveOpp, sEntHaveMe;
static int sEntOppFeet, sEntMeFeet;
static u8 sEntOppClass[16], sEntOppName[16], sEntMeName[16];
static u16 sEntOppTop, sEntOppBottom, sEntOppEdge, sEntMeTop, sEntMeBottom;

/* The trainer's colour: a leader's or an Elite Four member's type, else
 * by class. */
static u16 EntranceTrainerColour(const struct Trainer *trainer)
{
    static const struct { u8 pic, type; } sTyped[] = {
        {TRAINER_PIC_LEADER_BROCK, TYPE_ROCK},       {TRAINER_PIC_LEADER_MISTY, TYPE_WATER},
        {TRAINER_PIC_LEADER_LT_SURGE, TYPE_ELECTRIC}, {TRAINER_PIC_LEADER_ERIKA, TYPE_GRASS},
        {TRAINER_PIC_LEADER_KOGA, TYPE_POISON},      {TRAINER_PIC_LEADER_SABRINA, TYPE_PSYCHIC},
        {TRAINER_PIC_LEADER_BLAINE, TYPE_FIRE},      {TRAINER_PIC_LEADER_GIOVANNI, TYPE_GROUND},
        {TRAINER_PIC_ELITE_FOUR_LORELEI, TYPE_ICE},  {TRAINER_PIC_ELITE_FOUR_BRUNO, TYPE_FIGHTING},
        {TRAINER_PIC_ELITE_FOUR_AGATHA, TYPE_GHOST}, {TRAINER_PIC_ELITE_FOUR_LANCE, TYPE_DRAGON},
    };

    for (unsigned i = 0; i < ARRAY_COUNT(sTyped); ++i)
        if (trainer->trainerPic == sTyped[i].pic)
            return sTypeColours[sTyped[i].type];
    switch (trainer->trainerClass)
    {
    case TRAINER_CLASS_CHAMPION: return C565(0xE8, 0xB0, 0x28);
    case TRAINER_CLASS_RIVAL_EARLY:
    case TRAINER_CLASS_RIVAL_LATE: return C565(0x48, 0x60, 0xF0);
    case TRAINER_CLASS_TEAM_ROCKET:
    case TRAINER_CLASS_BOSS: return C565(0xC0, 0x28, 0x38);
    case TRAINER_CLASS_LEADER:
    case TRAINER_CLASS_ELITE_FOUR: return C565(0x90, 0x58, 0xD0);
    }
    return C565(0x38, 0xA0, 0x90);
}

/* The trainers whose screen holds longer. */
static bool8 EntranceIsBig(const struct Trainer *trainer)
{
    switch (trainer->trainerClass)
    {
    case TRAINER_CLASS_CHAMPION:
    case TRAINER_CLASS_RIVAL_EARLY:
    case TRAINER_CLASS_RIVAL_LATE:
    case TRAINER_CLASS_BOSS:
    case TRAINER_CLASS_LEADER:
    case TRAINER_CLASS_ELITE_FOUR:
        return TRUE;
    }
    return FALSE;
}

static void EntranceCopyName(u8 *dst, const u8 *src, unsigned max)
{
    unsigned n = 0;

    while (n + 1 < max && src[n] != EOS)
    {
        dst[n] = src[n];
        ++n;
    }
    dst[n] = EOS;
}

void CtrEntrance_Begin(u8 transitionId)
{
    (void)transitionId;
    sEntKind = ENT_NONE;
    sEntHold = FALSE;
    if (!CtrOption_Entrances()
        || (gBattleTypeFlags & (BATTLE_TYPE_LINK | BATTLE_TYPE_BATTLE_TOWER | BATTLE_TYPE_EREADER_TRAINER
                                | BATTLE_TYPE_TRAINER_TOWER)))
        return;
    if (gBattleTypeFlags & BATTLE_TYPE_TRAINER)
    {
        const struct Trainer *trainer;
        bool8 rival;
        u16 colour;

        if (gTrainerBattleOpponent_A == 0 || gTrainerBattleOpponent_A >= MAX_TRAINERS_COUNT)
            return;
        trainer = &gTrainers[gTrainerBattleOpponent_A];
        rival = trainer->trainerClass == TRAINER_CLASS_RIVAL_EARLY || trainer->trainerClass == TRAINER_CLASS_RIVAL_LATE
             || trainer->trainerClass == TRAINER_CLASS_CHAMPION;
        sEntHaveOpp = CtrFrlg_DecodePic(gTrainerFrontPicTable[trainer->trainerPic].data,
                                        gTrainerFrontPicPaletteTable[trainer->trainerPic].data, sEntOppPic, 1) != 0;
        EntranceCopyName(sEntOppClass, gTrainerClassNames[trainer->trainerClass], sizeof(sEntOppClass));
        EntranceCopyName(sEntOppName, rival ? gSaveBlock1Ptr->rivalName : trainer->trainerName, sizeof(sEntOppName));
        colour = EntranceTrainerColour(trainer);
        sEntOppTop = Mix(colour, C_WHITE, 3, 16);
        sEntOppBottom = Mix(colour, C_BLACK, 9, 16);
        sEntOppEdge = Mix(colour, C_BLACK, 12, 16);
        {
            u8 pic = gSaveBlock2Ptr->playerGender == FEMALE ? TRAINER_PIC_LEAF : TRAINER_PIC_RED;

            sEntHaveMe = CtrFrlg_DecodePic(gTrainerFrontPicTable[pic].data, gTrainerFrontPicPaletteTable[pic].data,
                                           sEntMePic, 1) != 0;
        }
        EntranceCopyName(sEntMeName, gSaveBlock2Ptr->playerName, sizeof(sEntMeName));
        sEntMeTop = C565(0x38, 0x58, 0xA8);
        sEntMeBottom = C565(0x0C, 0x14, 0x38);
        sEntEnd = EntranceIsBig(trainer) ? 118 : 84;
        sEntKind = ENT_VS;
    }
    else if (gBattleTypeFlags & BATTLE_TYPE_LEGENDARY)
    {
        u16 species = GetMonData(&gEnemyParty[0], MON_DATA_SPECIES);

        if (species == SPECIES_NONE || species >= NUM_SPECIES)
            return;
        sEntHaveOpp = CtrFrlg_DecodePic(gMonFrontPicTable[species].data,
                                        (IsMonShiny(&gEnemyParty[0]) ? gMonShinyPaletteTable : gMonPaletteTable)[species].data,
                                        sEntOppPic, 1) != 0;
        if (!sEntHaveOpp)
            return;
        EntranceCopyName(sEntOppName, gSpeciesNames[species], sizeof(sEntOppName));
        sEntEnd = 126;
        sEntKind = ENT_LEGEND;
    }
    else
        return;
    if (CtrOption_FastBattles())
        sEntEnd -= 24;
    sEntOppFeet = sEntHaveOpp ? CardPictureBottom(sEntOppPic) : CTR_DEX_TOP_DIM;
    sEntMeFeet = sEntHaveMe ? CardPictureBottom(sEntMePic) : CTR_DEX_TOP_DIM;
    sEntHold = TRUE;
    sEntSawDone = FALSE;
    sEntFrames = 0;
    sEntT = 0;
}

/* Called by IsBattleTransitionDone while the game waits on it: holds until
 * the card has folded away (and its transition is done under it). */
bool8 CtrEntrance_Holding(void)
{
    if (!sEntHold)
        return FALSE;
    sEntSawDone = TRUE;
    return sEntHold;
}

/* ── Drawing ── */

/* Ease out: 0..256 over t in [from, to]. */
static int EntranceEase(int t, int from, int to)
{
    int k;

    if (t <= from)
        return 0;
    if (t >= to)
        return 256;
    k = 256 - ((t - from) << 8) / (to - from);
    return 256 - (k * k * k >> 16);
}

/* The split: the trainer's side is right of the line from (140, 0) to
 * (260, 240), i.e. rows above 2 (x - 140) in column x. */
static inline int EntranceSplit(int x)
{
    return 2 * (x - 140);
}

static void EntranceSides(void)
{
    u16 opp[TOPCARD_H], me[TOPCARD_H];

    for (int y = 0; y < TOPCARD_H; ++y)
    {
        opp[y] = Mix(sEntOppTop, sEntOppBottom, y, TOPCARD_H);
        me[y] = Mix(sEntMeTop, sEntMeBottom, y, TOPCARD_H);
    }
    for (int x = 0; x < TOPCARD_W; ++x)
    {
        int split = EntranceSplit(x);
        u16 *column = sDst + x * TOPCARD_H + TOPCARD_H - 1;

        for (int y = 0; y < TOPCARD_H; ++y)
            column[-y] = y < split ? opp[y] : me[y];
    }
}

/* Light streaking across a side: the trainer's to the left, yours to the
 * right. */
static void EntranceStreaks(bool8 opp, u16 colour)
{
    for (int i = 0; i < 12; ++i)
    {
        u32 seed = (i + (opp ? 31 : 7)) * 2654435761u;
        int y = (seed >> 8) % TOPCARD_H, len = 40 + (seed >> 16) % 110, h = 1 + (seed >> 24) % 3;
        int speed = 9 + (seed >> 4) % 9, span = TOPCARD_W + len, x = (int)((sEntT * speed + (seed >> 12)) % span) - len;
        int alpha = 3 + (seed >> 20) % 5;

        if (opp)
            x = TOPCARD_W - x - len;
        for (int px = x; px < x + len; ++px)
        {
            int fade = px - x < 16 ? (px - x) : x + len - px < 16 ? x + len - px : 16;

            if ((unsigned)px >= (unsigned)TOPCARD_W)
                continue;
            for (int py = y; py < y + h && py < TOPCARD_H; ++py)
                if ((py < EntranceSplit(px)) == opp)
                    Put(px, py, Blend565(Get(px, py), colour, alpha * fade >> 4));
        }
    }
}

/* A picture at `scale`, clipped to one side of the split. */
static void EntrancePicture(const u16 *pic, int x0, int y0, int scale, int side, bool8 silhouette, u16 shade)
{
    for (int py = 0; py < CTR_DEX_TOP_DIM; ++py)
        for (int px = 0; px < CTR_DEX_TOP_DIM; ++px)
        {
            u16 c = pic[py * CTR_DEX_TOP_DIM + px], g5 = (c >> 6) & 31, out;

            if (!(c & 1))
                continue;
            out = silhouette ? shade
                             : (u16)((((c >> 11) & 31) << 11) | (((g5 << 1) | (g5 >> 4)) << 5) | ((c >> 1) & 31));
            for (int sx = 0; sx < scale; ++sx)
            {
                int x = x0 + px * scale + sx, split;

                if ((unsigned)x >= (unsigned)TOPCARD_W)
                    continue;
                split = EntranceSplit(x);
                for (int sy = 0; sy < scale; ++sy)
                {
                    int y = y0 + py * scale + sy;

                    if ((unsigned)y < (unsigned)TOPCARD_H && (side == 0 || (side > 0) == (y < split)))
                        Put(x, y, out);
                }
            }
        }
}

/* The split's white edge, with a dark rim either side. */
static void EntranceEdge(void)
{
    for (int x = 0; x < TOPCARD_W; ++x)
    {
        int split = EntranceSplit(x);

        for (int d = -7; d <= 7; ++d)
            if ((unsigned)(split + d) < (unsigned)TOPCARD_H)
                Put(x, split + d, d >= -4 && d <= 4 ? C_WHITE : C565(0x10, 0x10, 0x18));
    }
}

/* The whole card towards white by alpha sixteenths. */
static void EntranceFlash(int alpha)
{
    if (alpha <= 0)
        return;
    if (alpha > 16)
        alpha = 16;
    for (int i = 0; i < TOPCARD_W * TOPCARD_H; ++i)
        sDst[i] = Blend565(sDst[i], C_WHITE, alpha);
}

/* A name plate: a dark bar with the class small over the name. */
static void EntrancePlate(int x, int y, int w, const u8 *small, const u8 *name, u16 edge, bool8 right)
{
    int tx = right ? x + 14 : x + 12;

    FlatBox(x, y, w, 44, 6, C_BLACK, 9);
    FlatBox(right ? x : x + w - 4, y + 4, 4, 36, 2, edge, 16);
    if (small && small[0] != EOS)
    {
        DrawStr(&sSmall, small, tx, y + 2, C565(0xD0, 0xD8, 0xE8), C_BLACK);
        DrawLabel(&sNormal, name, tx + StrWidth(&sNormal, name), y + 14, 2, C_WHITE, C_BLACK);
    }
    else
        DrawLabel(&sNormal, name, x + w / 2, y + 8, 2, C_WHITE, C_BLACK);
}

static void DrawEntranceVs(void)
{
    int t = sEntT, slide = EntranceEase(t, ENT_SLIDE_FROM, ENT_SLIDE_TO);
    int plates = EntranceEase(t, ENT_PLATES_FROM, ENT_PLATES_TO);
    int bob = t > ENT_SLIDE_TO ? ((t >> 3) & 1) : 0;
    u8 buf[8];

    EntranceSides();
    EntranceStreaks(TRUE, C_WHITE);
    EntranceStreaks(FALSE, C565(0x90, 0xB8, 0xF8));
    /* the trainer, upper right; you, lower left */
    if (sEntHaveOpp)
        EntrancePicture(sEntOppPic, 214 + ((256 - slide) * 240 >> 8), 186 - sEntOppFeet * 3 + bob, 3, 1, FALSE, 0);
    if (sEntHaveMe)
        EntrancePicture(sEntMePic, -6 - ((256 - slide) * 240 >> 8), 252 - sEntMeFeet * 3 - bob, 3, -1, FALSE, 0);
    EntranceEdge();
    /* the names */
    if (plates > 0)
    {
        EntrancePlate(TOPCARD_W - 176 + ((256 - plates) * 180 >> 8), 190, 180, sEntOppClass, sEntOppName, sEntOppTop,
                      TRUE);
        EntrancePlate(-4 - ((256 - plates) * 180 >> 8), 8, 132, NULL, sEntMeName, sEntMeTop, FALSE);
    }
    /* "VS", slammed down: big, then its size */
    if (t >= ENT_VS_AT)
    {
        int scale = 9 - (t - ENT_VS_AT);

        if (scale < 4)
            scale = 4;
        Ascii("VS", buf, sizeof(buf));
        DrawLabel(&sNormal, buf, 200 + (t < ENT_VS_AT + 8 ? ((t & 1) ? 2 : -2) : 0), 120 - 7 * scale, scale,
                  C565(0xF8, 0xE0, 0x40), C565(0x40, 0x10, 0x08));
    }
    EntranceFlash(t < ENT_FLASH ? 16 - t * 16 / ENT_FLASH : t >= ENT_VS_AT && t < ENT_VS_AT + 5 ? 10 - (t - ENT_VS_AT) * 2 : 0);
}

/* The turning rays behind a legendary: each pixel's angle round the
 * centre, worked out once (the CPU has no divide instruction), in 256ths. */
static u8 sEntAngle[TOPCARD_W * TOPCARD_H];
static bool8 sEntAngleReady;

static void EntranceRays(int cx, int cy, u16 colour, int alpha, int phase)
{
    if (!sEntAngleReady)
    {
        for (int x = 0; x < TOPCARD_W; ++x)
            for (int y = 0; y < TOPCARD_H; ++y)
            {
                int dx = x - cx, dy = y - cy, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
                int sum = ax + ay, a = 0;

                /* the "diamond angle", 0..1023 round the circle */
                if (sum != 0)
                    a = dy >= 0 ? (dx >= 0 ? (dy << 8) / sum : 512 - (dx << 8) / sum)
                                : (dx < 0 ? 512 + (ay << 8) / sum : 768 + (dx << 8) / sum);
                sEntAngle[x * TOPCARD_H + y] = (u8)(a >> 2);
            }
        sEntAngleReady = TRUE;
    }
    for (int x = 0; x < TOPCARD_W; ++x)
    {
        const u8 *angle = &sEntAngle[x * TOPCARD_H];
        u16 *column = sDst + x * TOPCARD_H + TOPCARD_H - 1;

        for (int y = 0; y < TOPCARD_H; ++y)
            if ((((angle[y] + phase) & 255) >> 4) & 1)
                column[-y] = Blend565(column[-y], colour, alpha);
    }
}

static void DrawEntranceLegend(void)
{
    int t = sEntT, revealed = t >= ENT_REVEAL_AT, name = EntranceEase(t, ENT_REVEAL_AT + 4, ENT_REVEAL_AT + 16);
    const u16 top = revealed ? C565(0x30, 0x28, 0x60) : C565(0x10, 0x08, 0x1C);
    const u16 bottom = revealed ? C565(0x08, 0x06, 0x18) : C565(0x02, 0x02, 0x06);
    int grow = EntranceEase(t, 0, ENT_REVEAL_AT);

    SoftBox(0, 0, TOPCARD_W, TOPCARD_H, 0, top, Mix(top, bottom, 1, 2), Mix(top, bottom, 1, 2), bottom, 16);
    EntranceRays(200, 112, revealed ? C565(0xF8, 0xE8, 0xB0) : C565(0xA0, 0x20, 0x30), revealed ? 3 : 2 + grow / 128,
                 t);
    CardDisc(200, 112, 70 + grow / 16, 70 + grow / 16, revealed ? C_WHITE : C565(0xC0, 0x30, 0x40), revealed ? 4 : 3);
    CardDisc(200, 186, 60, 9, C_BLACK, 8);
    EntrancePicture(sEntOppPic, 200 - CTR_DEX_TOP_DIM * 3 / 2, 190 - sEntOppFeet * 3 + (revealed ? 0 : (t >> 4) & 1),
                    3, 0, !revealed, C565(0x08, 0x02, 0x08));
    if (name > 0)
        DrawLabel(&sNormal, sEntOppName, 200, 240 - ((name * 50) >> 8), 3, C_WHITE, C565(0x30, 0x10, 0x40));
    EntranceFlash(t < ENT_FLASH ? 12 - t * 2 : revealed && t < ENT_REVEAL_AT + 10 ? 16 - (t - ENT_REVEAL_AT) * 16 / 10 : 0);
}

/* The fold: everything but a narrowing strip along the split (or the
 * middle, for a legendary) goes black. */
static void EntranceFoldTo(int k)
{
    int reach = 300 - k * 300 / ENT_FOLD;

    if (k >= ENT_FOLD)
    {
        memset(sDst, 0, sizeof(u16) * TOPCARD_W * TOPCARD_H);
        return;
    }

    for (int x = 0; x < TOPCARD_W; ++x)
    {
        int line = sEntKind == ENT_VS ? EntranceSplit(x) : TOPCARD_H / 2;
        u16 *column = sDst + x * TOPCARD_H + TOPCARD_H - 1;

        for (int y = 0; y < TOPCARD_H; ++y)
        {
            int d = y - line;

            if (d < 0)
                d = -d;
            if (d > reach)
                column[-y] = 0;
            else if (d > reach - 6)
                column[-y] = C_WHITE;
        }
    }
}

/* Each frame: true while the entrance is on the top screen. */
static bool8 EntranceFrame(void)
{
    if (!sEntHold)
        return FALSE;
    /* the battle can't start without it, but never wait on a lost card */
    if (++sEntFrames > ENTRANCE_SAFETY || gMain.inBattle)
    {
        sEntHold = FALSE;
        return FALSE;
    }
    if (sEntFrames <= ENTRANCE_DELAY)
        return FALSE;
    if (sEntT >= sEntEnd + ENT_FOLD)
    {
        /* folded: black until the transition under it is done */
        if (sEntSawDone)
        {
            sEntHold = FALSE;
            return FALSE;
        }
        if (sCardKind != CARD_ENTRANCE)
            return FALSE;
        return TRUE;
    }
    if (sEntT >= ENT_SKIP_FROM && sEntT < sEntEnd && (CtrInput_Get()->down & (A_BUTTON | B_BUTTON)))
        sEntEnd = sEntT;
    if (sEntKind == ENT_VS && sEntT == ENT_VS_AT)
        PlaySE(SE_BANG);
    Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
    if (sEntKind == ENT_VS)
        DrawEntranceVs();
    else
        DrawEntranceLegend();
    if (sEntT >= sEntEnd)
        EntranceFoldTo(sEntT - sEntEnd + 1);
    Target(sCanvas, W, H);
    CardShow(CTR_CARD_PLAIN);
    sCardKind = CARD_ENTRANCE;
    ++sEntT;
    return TRUE;
}
