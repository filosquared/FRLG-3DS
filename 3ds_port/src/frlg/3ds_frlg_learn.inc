/*
 * The touch move-learning screen (included by 3ds_frlg_bottom.c, after the
 * party: it draws its top card with the party's shapes).
 *
 * When a Pokémon with four moves would learn a fifth (a level, a TM or HM,
 * the move relearner, an evolution) the game opens its summary screen on
 * the moves to pick one to forget; the Move Deleter opens it the same way
 * without a new move. Over it (pokemon_summary_screen.c, CtrLearn_Get) the
 * bottom screen shows the new move across the top, the four moves under it
 * as pills in their types' colours, and DON'T LEARN and FORGET; the top
 * screen shows the Pokémon with the new move and the one picked side by
 * side: type, power, accuracy, PP and what each does.
 *
 * A tap picks a move and a second tap (or FORGET) forgets it; DON'T LEARN
 * keeps all four. The choice goes back to the summary screen as if made
 * there with A (CtrLearn_TakePick), so what follows is the game's: "1, 2
 * and... Poof!", or "Stop learning...?". An HM can't be forgotten here,
 * as in the game (the Move Deleter can). The game's buttons are held: the
 * +Control Pad moves the pick, A forgets, B is DON'T LEARN.
 */

#define LEARN_NEW_Y (HEADER_H + 6)
#define LEARN_NEW_H 36
#define LEARN_MOVE_W ((W - 12) / 2)
#define LEARN_MOVE_H 40
#define LEARN_MOVE_X(i) (4 + ((i) & 1) * (LEARN_MOVE_W + 4))
#define LEARN_MOVE_Y(i) (LEARN_NEW_Y + LEARN_NEW_H + 8 + ((i) >> 1) * (LEARN_MOVE_H + 4))
#define LEARN_HINT_Y (LEARN_MOVE_Y(2) + LEARN_MOVE_H + 6)
#define LEARN_BTN_Y (H - 4 - 36)
#define LEARN_BTN_H 36
#define LEARN_BTN_W LEARN_MOVE_W
#define LEARN_BTN_X(b) (4 + (b) * (LEARN_BTN_W + 4))
#define LEARN_KEEP 4 /* the summary screen's "keep them all" */
#define LEARN_NONE 0xFF
#define LEARN_TOAST_FRAMES 90

/* press slots: the four moves, then the two buttons */
enum { LEARNB_KEEP = 4, LEARNB_FORGET, LEARNB_COUNT };

static u8 sLearnPick = LEARN_NONE;  /* the move picked here, 0-3 */
static u8 sLearnSent = LEARN_NONE;  /* the choice waiting for the summary screen */
static u8 sLearnDown = LEARN_NONE;  /* the button under the finger (touch) */
static bool8 sLearnTouching;
static u16 sLearnToast;
static u32 sLearnFor;               /* who it was for: a new one starts afresh */

u8 CtrLearn_TakePick(void)
{
    u8 pick = sLearnSent;

    sLearnSent = LEARN_NONE;
    return pick;
}

static bool8 LearnHm(struct Pokemon *mon, bool8 forgetOnly, u8 slot)
{
    return !forgetOnly && slot < MAX_MON_MOVES && IsMoveHm(GetMonData(mon, MON_DATA_MOVE1 + slot));
}

static void LearnChoose(struct Pokemon *mon, bool8 forgetOnly, u8 slot)
{
    if (sLearnSent != LEARN_NONE)
        return;
    if (LearnHm(mon, forgetOnly, slot))
    {
        PlaySE(SE_FAILURE);
        sLearnToast = LEARN_TOAST_FRAMES;
        return;
    }
    PlaySE(SE_SELECT);
    sLearnSent = slot;
}

static void LearnPick(u8 slot)
{
    if (slot == sLearnPick)
        return;
    sLearnPick = slot;
    sLearnToast = 0;
    PlaySE(SE_SELECT);
}

static u8 LearnMoveAt(int x, int y)
{
    for (int i = 0; i < MAX_MON_MOVES; ++i)
        if (Inside(x, y, LEARN_MOVE_X(i), LEARN_MOVE_Y(i), LEARN_MOVE_W, LEARN_MOVE_H))
            return i;
    if (Inside(x, y, LEARN_BTN_X(0), LEARN_BTN_Y, LEARN_BTN_W, LEARN_BTN_H))
        return LEARNB_KEEP;
    if (Inside(x, y, LEARN_BTN_X(1), LEARN_BTN_Y, LEARN_BTN_W, LEARN_BTN_H))
        return LEARNB_FORGET;
    return LEARN_NONE;
}

static void LearnKeys(struct Pokemon *mon, bool8 forgetOnly, int count)
{
    u16 down = CtrInput_Get()->down;
    int p = sLearnPick == LEARN_NONE ? 0 : sLearnPick;

    if (down & (DPAD_LEFT | DPAD_RIGHT))
        p ^= 1;
    if (down & (DPAD_UP | DPAD_DOWN))
        p ^= 2;
    if ((down & DPAD_ANY) && p < count)
        LearnPick(p);
    else if ((down & DPAD_ANY) && sLearnPick == LEARN_NONE)
        LearnPick(0);
    if ((down & A_BUTTON) && sLearnPick != LEARN_NONE)
        LearnChoose(mon, forgetOnly, sLearnPick);
    if (down & B_BUTTON)
        LearnChoose(mon, forgetOnly, LEARN_KEEP);
}

static void LearnTouch(View *v, struct Pokemon *mon, bool8 forgetOnly, int count)
{
    const CtrInput *input = CtrInput_Get();

    if (input->touchActive)
    {
        u8 at = LearnMoveAt(input->touchX, input->touchY);

        if (!sLearnTouching)
            sLearnDown = at;
        sLearnTouching = TRUE;
        v->learnPressed = at == sLearnDown ? at : LEARN_NONE;
        sTouchX = input->touchX;
        sTouchY = input->touchY;
        return;
    }
    if (!sLearnTouching)
        return;
    sLearnTouching = FALSE;
    {
        u8 at = LearnMoveAt(sTouchX, sTouchY);

        if (at != sLearnDown)
            return;
        if (at < count)
        {
            if (at == sLearnPick)
                LearnChoose(mon, forgetOnly, at); /* a second tap forgets it */
            else
                LearnPick(at);
        }
        else if (at == LEARNB_KEEP)
            LearnChoose(mon, forgetOnly, LEARN_KEEP);
        else if (at == LEARNB_FORGET && sLearnPick != LEARN_NONE)
            LearnChoose(mon, forgetOnly, sLearnPick);
    }
}

/* ReadView, first: TRUE while the summary screen waits for a move to go. */
static bool8 ReadLearn(View *v)
{
    struct Pokemon *mon;
    u16 newMove;
    bool8 forgetOnly, ready;
    u32 who;
    int count = 0;

    v->learnPressed = LEARN_NONE;
    if (!CtrLearn_Get(&mon, &newMove, &forgetOnly, &ready))
    {
        if (sLearnShown)
            sDexHoldKeys = TRUE; /* the buttons held until let go */
        sLearnShown = FALSE;
        sLearnSent = LEARN_NONE;
        sLearnFor = 0;
        return FALSE;
    }
    who = GetMonData(mon, MON_DATA_PERSONALITY) ^ newMove << 16 ^ forgetOnly;
    if (!sLearnShown || who != sLearnFor)
    {
        sLearnShown = TRUE;
        sLearnFor = who;
        sLearnPick = LEARN_NONE;
        sLearnSent = LEARN_NONE;
        sLearnToast = 0;
        sLearnTouching = FALSE;
    }
    for (int i = 0; i < MAX_MON_MOVES; ++i)
        if (GetMonData(mon, MON_DATA_MOVE1 + i) != MOVE_NONE)
            count = i + 1;
    if (ready && sLearnSent == LEARN_NONE)
    {
        LearnKeys(mon, forgetOnly, count);
        LearnTouch(v, mon, forgetOnly, count);
    }
    if (sLearnToast)
        --sLearnToast;
    v->screen = SCREEN_LEARN;
    v->inGame = TRUE;
    v->learnNew = newMove;
    v->learnForget = forgetOnly;
    v->learnPick = sLearnPick;
    v->learnToast = sLearnToast != 0;
    v->learnSent = sLearnSent != LEARN_NONE;
    v->learnSpecies = GetMonData(mon, MON_DATA_SPECIES);
    for (int i = 0; i < MAX_MON_MOVES; ++i)
    {
        v->moves[i] = GetMonData(mon, MON_DATA_MOVE1 + i);
        v->pp[i] = GetMonData(mon, MON_DATA_PP1 + i);
        v->maxPP[i] = v->moves[i] ? CalculatePPWithBonus(v->moves[i], GetMonData(mon, MON_DATA_PP_BONUSES), i) : 0;
        v->moveHint[i] = LearnHm(mon, forgetOnly, i);
    }
    return TRUE;
}

/* ── Drawing ── */

static u16 LearnTypeColour(u16 move)
{
    u8 type = gBattleMoves[move].type;

    return sTypeColours[type < NUMBER_OF_MON_TYPES ? type : TYPE_NORMAL];
}

/* "POW 40", "ACC 100", "---" for none. */
static const u8 *LearnStat(const char *label, u8 value, u8 *buf, int size)
{
    if (value)
        snprintf((char *)buf, size, "%s %u", label, value);
    else
        snprintf((char *)buf, size, "%s ---", label);
    return Ascii((const char *)buf, buf, size);
}

static void DrawLearnMove(const View *v, int i)
{
    int x = LEARN_MOVE_X(i), y = LEARN_MOVE_Y(i), w = LEARN_MOVE_W, h = LEARN_MOVE_H;
    u16 move = v->moves[i];
    bool8 picked = v->learnPick == i, hm = v->moveHint[i];
    int level = v->press[i], dy = PRESS_DY(level);
    u8 buf[24];

    if (move == MOVE_NONE)
    {
        FlatBox(x, y, w, h, 8, C_BATTLE_EDGE, 9);
        FlatBox(x + 2, y + 2, w - 4, h - 4, 6, C_BATTLE_EMPTY, 9);
        return;
    }
    {
        u16 c = LearnTypeColour(move), outline = Mix(c, C_BLACK, 1, 2);

        if (picked)
            FlatBox(x - 2, y - 2, w + 4, h + 4, 10, C565(0xF0, 0x50, 0x40), 16);
        BattleButtonLevel(x, y, w, h, c, TRUE, level, FALSE);
        DrawStr(&sNormal, gMoveNames[move], x + 10, y + 4 + dy, C_WHITE, outline);
        DrawTypeTag(x + 8, y + 22 + dy, gBattleMoves[move].type);
        snprintf((char *)buf, sizeof(buf), "PP %u/%u", v->pp[i], v->maxPP[i]);
        DrawStrRight(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), x + w - 8, y + 23 + dy, C_WHITE, outline);
        if (hm)
        {
            FlatBox(x + w - 30, y + 5 + dy, 24, 13, 6, C_BLACK, 9);
            DrawLabel(&sSmall, Ascii("HM", buf, sizeof(buf)), x + w - 18, y + 5 + dy, 1, C565(0xF8, 0xD0, 0x60), C_BLACK);
        }
        if (picked)
        {
            FlatBox(x + w - 64, y - 6, 58, 13, 6, C565(0xF0, 0x50, 0x40), 16);
            DrawLabel(&sSmall, Ascii("FORGET", buf, sizeof(buf)), x + w - 35, y - 6, 1, C_WHITE, C565(0x70, 0x18, 0x10));
        }
    }
}

static void DrawLearn(const View *v)
{
    u8 buf[48];

    /* the header: what is asked */
    SoftBox(0, 0, W, HEADER_H, 0, C565(0x50, 0x60, 0x80), C565(0x38, 0x46, 0x60), C565(0x2C, 0x38, 0x50),
            C565(0x22, 0x2C, 0x40), 16);
    FillRect(0, HEADER_H - 1, W, 1, C_HEADER_LINE);
    DrawLabel(&sNormal, Ascii(v->learnForget ? "Forget which move?" : "Make room for a new move", buf, sizeof(buf)),
              W / 2, 5, 1, C_WHITE, C_BLACK);
    /* the new move across the top */
    if (v->learnNew != MOVE_NONE)
    {
        u16 c = LearnTypeColour(v->learnNew), outline = Mix(c, C_BLACK, 1, 2);
        int x = 4, y = LEARN_NEW_Y, w = W - 8;

        Shadow(x, y, w, LEARN_NEW_H, 9, 3, 7);
        FlatBox(x, y, w, LEARN_NEW_H, 9, C565(0xF8, 0xD8, 0x60), 16);
        SoftBox(x + 2, y + 2, w - 4, LEARN_NEW_H - 4, 7, Mix(c, C_WHITE, 1, 3), c, c, Mix(c, C_BLACK, 1, 3), 16);
        FlatBox(x + 8, y + 10, 36, 15, 7, C565(0xF8, 0xD8, 0x60), 16);
        DrawLabel(&sSmall, Ascii("NEW", buf, sizeof(buf)), x + 26, y + 11, 1, C565(0x60, 0x40, 0x00), C565(0xFF, 0xF0, 0xB0));
        DrawLabel(&sNormal, gMoveNames[v->learnNew], x + 54 + StrWidth(&sNormal, gMoveNames[v->learnNew]), y + 10, 2,
                  C_WHITE, outline);
        DrawTypeTag(x + w - 8 - TypeTagWidth(gBattleMoves[v->learnNew].type), y + 6, gBattleMoves[v->learnNew].type);
        snprintf((char *)buf, sizeof(buf), "PP %u", gBattleMoves[v->learnNew].pp);
        DrawStrRight(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), x + w - 10, y + 21, C_WHITE, outline);
    }
    else
    {
        FlatBox(4, LEARN_NEW_Y, W - 8, LEARN_NEW_H, 9, C_BLACK, 7);
        DrawLabel(&sNormal, Ascii("The MOVE DELETER", buf, sizeof(buf)), W / 2, LEARN_NEW_Y + 11, 1, C_WHITE, C_BLACK);
    }
    for (int i = 0; i < MAX_MON_MOVES; ++i)
        DrawLearnMove(v, i);
    /* the hint, or why not */
    {
        const char *hint = v->learnToast ? "HM moves can't be forgotten now."
                         : v->learnPick == LEARN_NONE ? "Tap the move to forget."
                         : "Tap it again, or FORGET.";
        u16 fg = v->learnToast ? C565(0xFF, 0x90, 0x80) : C565(0xC0, 0xCC, 0xE0);

        DrawLabel(&sNormal, Ascii(hint, buf, sizeof(buf)), W / 2, LEARN_HINT_Y + 4, 1, fg, C_BLACK);
    }
    /* DON'T LEARN and FORGET */
    {
        bool8 forget = v->learnPick != LEARN_NONE && !v->moveHint[v->learnPick];

        LabelButtonLevel(LEARN_BTN_X(0), LEARN_BTN_Y, LEARN_BTN_W, LEARN_BTN_H, C_CANCEL, TRUE, v->press[LEARNB_KEEP],
                         Ascii(v->learnForget ? "CANCEL" : "DON'T LEARN", buf, sizeof(buf)));
        LabelButtonLevel(LEARN_BTN_X(1), LEARN_BTN_Y, LEARN_BTN_W, LEARN_BTN_H, C_FIGHT, forget,
                         forget ? v->press[LEARNB_FORGET] : 0, Ascii("FORGET", buf, sizeof(buf)));
    }
}

/* ── The top card: the new move and the one picked, side by side ── */

static void DrawLearnDetail(u16 move, int x, int y, int w, const char *tag, u16 tagColour, int lines)
{
    u16 c = LearnTypeColour(move), outline = Mix(c, C_BLACK, 1, 2);
    u8 buf[24];
    int sx = x + 8;

    FlatBox(x, y, w, 26, 8, Mix(c, C_BLACK, 1, 3), 16);
    SoftBox(x + 1, y + 1, w - 2, 24, 7, Mix(c, C_WHITE, 1, 4), c, c, Mix(c, C_BLACK, 1, 4), 16);
    DrawStr(&sNormal, gMoveNames[move], x + 10, y + 6, C_WHITE, outline);
    {
        int tw = StrWidth(&sSmall, Ascii(tag, buf, sizeof(buf))) + 12;

        FlatBox(x + w - tw - 6, y + 6, tw, 14, 7, tagColour, 16);
        DrawLabel(&sSmall, buf, x + w - 6 - tw / 2, y + 6, 1, C_WHITE, Mix(tagColour, C_BLACK, 1, 2));
    }
    DrawTypeTag(sx, y + 32, gBattleMoves[move].type);
    sx += TypeTagWidth(gBattleMoves[move].type) + 8;
    sx = DrawStr(&sSmall, LearnStat("POW", gBattleMoves[move].power, buf, sizeof(buf)), sx, y + 32, C_WHITE, C_WHITE_SHADOW) + 10;
    sx = DrawStr(&sSmall, LearnStat("ACC", gBattleMoves[move].accuracy, buf, sizeof(buf)), sx, y + 32, C_WHITE, C_WHITE_SHADOW) + 10;
    DrawStr(&sSmall, LearnStat("PP", gBattleMoves[move].pp, buf, sizeof(buf)), sx, y + 32, C_WHITE, C_WHITE_SHADOW);
    DrawDexLines(gMoveDescriptionPointers[move - 1], x + 8, y + 49, 13, lines, C565(0xE0, 0xE8, 0xF0), C_WHITE_SHADOW);
}

/* The left of the card: the Pokémon on its disc, its name and level. Gives
 * its type's colour. (The relearner's card has it too.) */
static u16 DrawLearnMon(struct Pokemon *mon)
{
    u16 species = GetMonData(mon, MON_DATA_SPECIES);
    u8 type1 = gSpeciesInfo[species].types[0];
    u16 tc = sTypeColours[type1 < NUMBER_OF_MON_TYPES ? type1 : TYPE_NORMAL];
    u16 top = Mix(tc, C_BLACK, 2, 5), bottom = Mix(tc, C_BLACK, 4, 5), outline = Mix(tc, C_BLACK, 3, 4);
    const int cx = 84, floor = 168;
    u8 name[POKEMON_NAME_LENGTH + 1], buf[16];

    SoftBox(0, 0, TOPCARD_W, TOPCARD_H, 0, top, Mix(top, bottom, 1, 2), Mix(top, bottom, 1, 2), bottom, 16);
    CardStripes(C_WHITE, 2);
    CardDisc(cx, 104, 74, 74, C_WHITE, 3);
    CardDisc(cx, 104, 62, 62, Mix(tc, C_WHITE, 1, 2), 9);
    CardDisc(cx, floor, 46, 8, C_BLACK, 7);
    if (species <= SPECIES_EGG
        && CtrFrlg_DecodePic(gMonFrontPicTable[species].data,
                             (IsMonShiny(mon) ? gMonShinyPaletteTable : gMonPaletteTable)[species].data, sCardPic, 1))
        CardPicture(sCardPic, cx - CTR_DEX_TOP_DIM, floor + 4 - CardPictureBottom(sCardPic) * 2, 2);
    GetMonData(mon, MON_DATA_NICKNAME, name);
    name[POKEMON_NAME_LENGTH] = EOS;
    DrawLabel(&sNormal, name, cx, 180, 2, C_WHITE, outline);
    snprintf((char *)buf, sizeof(buf), "Lv%u", (unsigned)GetMonData(mon, MON_DATA_LEVEL));
    DrawLabel(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), cx, 210, 1, C_WHITE, outline);
    return tc;
}

static void DrawLearnCard(struct Pokemon *mon, u16 newMove, bool8 forgetOnly, u8 pick)
{
    const int px = 166, pw = TOPCARD_W - px - 6;
    u16 old = pick < MAX_MON_MOVES ? GetMonData(mon, MON_DATA_MOVE1 + pick) : MOVE_NONE;
    u16 tc = DrawLearnMon(mon);
    u8 buf[40];

    FlatBox(px - 4, 6, pw + 4, 228, 10, C_BLACK, 7);
    if (newMove != MOVE_NONE)
        DrawLearnDetail(newMove, px, 12, pw - 4, "NEW", C565(0xD8, 0xA8, 0x20), 4);
    {
        int y = newMove != MOVE_NONE ? 122 : 12;

        if (newMove != MOVE_NONE)
            FillRect(px + 4, y - 6, pw - 12, 1, Mix(tc, C_WHITE, 1, 2));
        if (old != MOVE_NONE)
            DrawLearnDetail(old, px, y, pw - 4, IsMoveHm(old) && !forgetOnly ? "HM" : "FORGET",
                            IsMoveHm(old) && !forgetOnly ? C_CANCEL : C565(0xE0, 0x48, 0x38), newMove ? 4 : 8);
        else
        {
            DrawStrCentred(&sNormal, Ascii(forgetOnly ? "Pick a move to forget." : "Pick a move to forget", buf,
                           sizeof(buf)), px + pw / 2, y + 30, C_WHITE, C_WHITE_SHADOW);
            if (!forgetOnly)
                DrawStrCentred(&sSmall, Ascii("or DON'T LEARN to keep them all.", buf, sizeof(buf)), px + pw / 2,
                               y + 52, C565(0xC8, 0xD4, 0xE4), C_WHITE_SHADOW);
        }
    }
}

static bool8 LearnCardFrame(void)
{
    struct Pokemon *mon;
    u16 newMove;
    bool8 forgetOnly, ready;
    u32 hash;

    if (!CtrLearn_Get(&mon, &newMove, &forgetOnly, &ready))
        return FALSE;
    hash = 0x6C3A1F05u ^ sLearnFor ^ (u32)sLearnPick << 24;
    for (int i = 0; i < MAX_MON_MOVES; ++i)
        hash = (hash ^ GetMonData(mon, MON_DATA_MOVE1 + i)) * 16777619u;
    if (sCardKind != CARD_LEARN || hash != sCardHash)
    {
        Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
        DrawLearnCard(mon, newMove, forgetOnly, sLearnPick);
        Target(sCanvas, W, H);
        CardShow(CTR_CARD_PLAIN);
        sCardKind = CARD_LEARN;
        sCardHash = hash;
    }
    return TRUE;
}
