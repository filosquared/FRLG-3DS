/*
 * The party on the bottom screen (included by 3ds_frlg_bottom.c, after the
 * cards: it draws its top card with their shapes).
 *
 * A tap on a card picks that Pokémon: the card turns gold, the START
 * buttons under the cards give way to the party's (SUMMARY, SWITCH, PARTY,
 * PREV, NEXT, DONE) and the top screen shows the Pokémon at large, with its
 * types, HP, stats, nature, ability, held item, moves and their PP.
 *
 * The order changes two ways: a card dragged onto another swaps the two, or
 * SWITCH and then the other card. Another tap on the picked card opens its
 * summary (the game's own screen); PARTY opens the game's party menu with
 * its cursor on it, for the items and the moves used in the field.
 *
 * While a Pokémon is picked the game's buttons are held (as the Pokédex
 * holds them): the +Control Pad moves the pick, A opens the summary, SELECT
 * switches and B or START is done.
 */

/* The start menu's direct entries for a party slot (start_menu.c,
 * CtrStartMenu_Open). */
#define REQUEST_SUMMARY 0x10
#define REQUEST_PARTY   0x20

static s16 sTouchStartX, sTouchStartY;
static bool8 sCardDragging;          /* a card follows the finger */
static s16 sLastDragDX, sLastDragDY; /* where it was last drawn, from its place */
static u8 sPartyRepeat;

static s8 CardIndexAt(int x, int y)
{
    for (int i = 0; i < PARTY_SIZE; ++i)
        if (Inside(x, y, CARD_X(i), CARD_Y(i), CARD_W, CARD_H))
            return i;
    return -1;
}

static bool8 PartySlotUsed(int i)
{
    return i >= 0 && i < gPlayerPartyCount && GetMonData(&gPlayerParty[i], MON_DATA_SPECIES) != SPECIES_NONE;
}

static u8 PartyButtonAt(int x, int y)
{
    for (int b = 0; b < PB_COUNT; ++b)
        if (Inside(x, y, BUTTON_X(b), BUTTON_Y(b), BUTTON_W, BUTTON_H))
            return b;
    return NO_ACTION;
}

static void PartyClose(void)
{
    if (sPartyShown)
        sDexHoldKeys = TRUE; /* the buttons held until let go */
    sPartyPick = -1;
    sPartySwap = FALSE;
}

static void PartyPick(int i)
{
    if (!PartySlotUsed(i) || i == sPartyPick)
        return;
    sPartyPick = i;
    PlaySE(SE_SELECT);
}

/* The next Pokémon in the party from the pick, `step` at a time (wrapping). */
static void PartyStep(int step)
{
    int n = gPlayerPartyCount;

    if (sPartyPick < 0 || n <= 1)
        return;
    PartyPick(((sPartyPick + step) % n + n) % n);
}

static void PartySwapMons(int a, int b)
{
    struct Pokemon mon;

    if (!PartySlotUsed(a) || !PartySlotUsed(b) || a == b)
        return;
    mon = gPlayerParty[a];
    gPlayerParty[a] = gPlayerParty[b];
    gPlayerParty[b] = mon;
    sPartyPick = b; /* the pick follows the Pokémon moved */
    sPartySwap = FALSE;
    PlaySE(SE_SWITCH);
}

static void PartyButton(u8 b)
{
    switch (b)
    {
    case PB_SUMMARY:
        Request(REQUEST_SUMMARY | sPartyPick);
        break;
    case PB_SWITCH:
        if (gPlayerPartyCount > 1)
        {
            sPartySwap = !sPartySwap;
            PlaySE(SE_SELECT);
        }
        break;
    case PB_PARTY:
        Request(REQUEST_PARTY | sPartyPick);
        break;
    case PB_PREV:
        PartyStep(-1);
        break;
    case PB_NEXT:
        PartyStep(1);
        break;
    case PB_DONE:
        PlaySE(SE_SELECT);
        PartyClose();
        break;
    }
}

/* The game's buttons, while the party's are up. */
static void PartyKeys(const CtrInput *input)
{
    u16 down = input->down, held = input->held;

    if (sRequest != NO_ACTION)
        return;
    if (down & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT))
        sPartyRepeat = 18;
    else if ((held & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT)) && --sPartyRepeat == 0)
    {
        sPartyRepeat = 6;
        down |= held & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT);
    }
    if (down & DPAD_LEFT)
        PartyStep(-1);
    else if (down & DPAD_RIGHT)
        PartyStep(1);
    else if (down & DPAD_UP)
        PartyStep(-2);
    else if (down & DPAD_DOWN)
        PartyStep(2);
    if (down & A_BUTTON)
    {
        if (sPartySwap)
            sPartySwap = FALSE;
        else
            PartyButton(PB_SUMMARY);
    }
    else if (down & SELECT_BUTTON)
        PartyButton(PB_SWITCH);
    else if (down & (B_BUTTON | START_BUTTON))
    {
        if (sPartySwap)
        {
            sPartySwap = FALSE;
            PlaySE(SE_SELECT);
        }
        else
            PartyButton(PB_DONE);
    }
}

/* ReadView, on the field with its cards up: the pick, if still there. */
static void ReadPartyPick(View *v)
{
    if (sPartyPick >= 0 && !PartySlotUsed(sPartyPick))
        PartyClose();
    sPartyShown = sPartyPick >= 0 && v->partyOn && !v->talking;
    if (!sPartyShown)
    {
        v->partyPick = -1;
        return;
    }
    PartyKeys(CtrInput_Get());
    if (sPartyPick < 0) /* B: done */
    {
        sPartyShown = FALSE;
        v->partyPick = -1;
        return;
    }
    v->partyPick = sPartyPick;
    v->partySwap = sPartySwap;
    if (sRequest != NO_ACTION && sRequest >= REQUEST_SUMMARY && sRequest < 0x30)
        v->partyPressed = (sRequest & 0xF0) == REQUEST_SUMMARY ? PB_SUMMARY : PB_PARTY;
    /* the START buttons don't show, nor light up */
    v->pressed = NO_ACTION;
}

/* While the finger is down on the field (HandleTouch). */
static void PartyTouching(View *v, int x, int y)
{
    s8 from = CardIndexAt(sTouchStartX, sTouchStartY), over = CardIndexAt(x, y);

    if (!v->partyOn)
        return;
    /* A card dragged: it follows the finger (kept over the cards), and the
     * one it would swap with lights up. */
    if (from >= 0 && PartySlotUsed(from))
    {
        int dx = x - sTouchStartX, dy = y - sTouchStartY;

        if (sCardDragging || dx * dx + dy * dy > 36)
        {
            int cx = CARD_X(from) + dx, cy = CARD_Y(from) + dy;

            sCardDragging = TRUE;
            if (cx < 2) cx = 2;
            if (cx > W - CARD_W - 2) cx = W - CARD_W - 2;
            if (cy < CARD_Y(0) - 2) cy = CARD_Y(0) - 2;
            if (cy > CARDS_BOTTOM - CARD_H + 2) cy = CARDS_BOTTOM - CARD_H + 2;
            v->dragFrom = from;
            v->dragDX = sLastDragDX = cx - CARD_X(from);
            v->dragDY = sLastDragDY = cy - CARD_Y(from);
            if (over >= 0 && over != from && PartySlotUsed(over))
                v->partyOver = over;
        }
        else if (over == from)
            v->cardDown = from;
    }
    if (v->partyPick >= 0)
    {
        u8 b = PartyButtonAt(x, y);

        if (b != NO_ACTION && PartyButtonAt(sTouchStartX, sTouchStartY) == b)
            v->partyPressed = b;
        v->pressed = NO_ACTION;
    }
}

/* The finger lifted on the field: TRUE when the party took the tap. */
static bool8 PartyReleased(const View *v, int x, int y)
{
    s8 from = CardIndexAt(sTouchStartX, sTouchStartY), to = CardIndexAt(x, y);

    if (!v->partyOn || !gPlayerPartyCount)
        return FALSE;
    /* Dragged from one card onto another: the two swap, gliding to their
     * places; dropped anywhere else, the card glides back. */
    if (sCardDragging && from >= 0)
    {
        sCardDragging = FALSE;
        if (to >= 0 && to != from && PartySlotUsed(from) && PartySlotUsed(to))
        {
            PartySwapMons(from, to);
            GlideStart(from, to, sLastDragDX, sLastDragDY);
        }
        else
            GlideStart(from, from, sLastDragDX, sLastDragDY);
        return TRUE;
    }
    if (v->partyPick >= 0)
    {
        u8 b = PartyButtonAt(x, y);

        if (b != NO_ACTION)
        {
            if (b == PartyButtonAt(sTouchStartX, sTouchStartY))
                PartyButton(b);
            return TRUE;
        }
        if (to >= 0 && PartySlotUsed(to))
        {
            if (sPartySwap && to != sPartyPick)
            {
                int was = sPartyPick;

                PartySwapMons(was, to);
                GlideStart(was, to, 0, 0);
            }
            else if (to == sPartyPick)
            {
                if (sPartySwap)
                    sPartySwap = FALSE;
                else
                    PartyButton(PB_SUMMARY); /* a second tap: its summary */
            }
            else
                PartyPick(to);
            return TRUE;
        }
        return !HeaderAt(x, y); /* the header still opens the map */
    }
    if (to >= 0 && PartySlotUsed(to))
    {
        PartyPick(to);
        return TRUE;
    }
    return FALSE;
}

/* ── Drawing on the bottom screen ── */

static u8 CardLook(const View *v, int i)
{
    if (v->party[i].species == SPECIES_NONE)
        return CARD_LOOK_NORMAL;
    if (i == v->partyOver)
        return CARD_LOOK_TARGET;
    if (i == v->partyPick || i == v->dragFrom)
        return v->partySwap ? CARD_LOOK_SWAP : CARD_LOOK_PICKED;
    if (i == v->cardDown)
        return CARD_LOOK_PRESSED;
    return CARD_LOOK_NORMAL;
}

static const u8 *PartyButtonLabel(u8 b, u8 *buf, int size)
{
    static const char *const labels[PB_COUNT] = {
        [PB_SUMMARY] = "SUMMARY", [PB_SWITCH] = "SWITCH", [PB_PARTY] = "PARTY",
        [PB_PREV] = "PREV", [PB_NEXT] = "NEXT", [PB_DONE] = "DONE",
    };

    return Ascii(labels[b], buf, size);
}

static void DrawPartyButton(u8 b, const View *v)
{
    static const u16 colours[PB_COUNT] = {
        [PB_SUMMARY] = C_FIGHT, [PB_SWITCH] = C_BAG, [PB_PARTY] = C_POKEMON,
        [PB_PREV] = C_RUN, [PB_NEXT] = C_RUN, [PB_DONE] = C_CANCEL,
    };
    u8 buf[12];
    bool8 on = b == PB_SWITCH || b == PB_PREV || b == PB_NEXT ? gPlayerPartyCount > 1 : TRUE;
    int level = on ? v->press[b] : 0;
    bool8 down = level >= 8;
    int x = BUTTON_X(b), y = BUTTON_Y(b);

    if (b == PB_SWITCH && v->partySwap)
    {
        /* waiting for the other card: lit, with a ring */
        BattleButtonLevel(x + 3, y + 3, BUTTON_W - 6, BUTTON_H - 6, C565(0xF8, 0xC8, 0x40), TRUE, level, TRUE);
        DrawLabel(&sSmall, Ascii("SWAP?", buf, sizeof(buf)), x + BUTTON_W / 2, y + (BUTTON_H - 24) / 2 + PRESS_DY(level), 2,
                  C_WHITE, C565(0x70, 0x40, 0x08));
        return;
    }
    (void)down;
    LabelButtonLevel(x, y, BUTTON_W, BUTTON_H, colours[b], on, level, PartyButtonLabel(b, buf, sizeof(buf)));
}

/* ── The top card: the Pokémon picked, at large ── */

static u32 PartyCardHash(int slot)
{
    const u8 *p = (const u8 *)&gPlayerParty[slot];
    u32 h = 2166136261u ^ (u32)slot;

    for (size_t i = 0; i < sizeof(struct Pokemon); ++i)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

static void CardBar(int x, int y, int w, int h, u32 value, u32 max, u16 colour)
{
    FlatBox(x, y, w, h, h / 2, C565(0x18, 0x20, 0x28), 16);
    if (max && value)
    {
        int fill = (int)((w - 2) * (value > max ? max : value) / max);

        if (fill < h - 2) fill = h - 2;
        FlatBox(x + 1, y + 1, fill, h - 2, (h - 2) / 2, colour, 16);
        if (h > 4)
            FillRect(x + 2, y + 2, fill - 2, 1, Mix(colour, C_WHITE, 1, 2));
    }
}

/* A Pokémon at large: the party's, or one in the boxes (3ds_frlg_box.inc);
 * `badge` says where it is, top left. */
static void DrawMonCard(struct Pokemon *mon, const u8 *badge)
{
    u16 species = GetMonData(mon, MON_DATA_SPECIES);
    bool8 egg = GetMonData(mon, MON_DATA_IS_EGG);
    const int cx = 98, floor = 160, px = 200;
    u8 type1 = egg ? TYPE_NORMAL : gSpeciesInfo[species].types[0], type2 = gSpeciesInfo[species].types[1];
    u16 tc = sTypeColours[type1 < NUMBER_OF_MON_TYPES ? type1 : TYPE_NORMAL];
    u16 top = Mix(tc, C_BLACK, 2, 5), bottom = Mix(tc, C_BLACK, 4, 5), light = C565(0xC8, 0xD8, 0xEC);
    u16 outline = Mix(tc, C_BLACK, 3, 4);
    u8 buf[40], name[POKEMON_NAME_LENGTH + 1];
    u16 picSpecies = egg ? SPECIES_EGG : species;

    SoftBox(0, 0, TOPCARD_W, TOPCARD_H, 0, top, Mix(top, bottom, 1, 2), Mix(top, bottom, 1, 2), bottom, 16);
    CardStripes(C_WHITE, 2);
    /* The Pokémon, on a lit disc, its shadow under it. */
    CardDisc(cx, 98, 86, 86, C_WHITE, 3);
    CardDisc(cx, 98, 74, 74, Mix(tc, C_WHITE, 1, 2), 9);
    CardDisc(cx, floor, 52, 9, C_BLACK, 7);
    if (picSpecies <= SPECIES_EGG
        && CtrFrlg_DecodePic(gMonFrontPicTable[picSpecies].data,
                             (!egg && IsMonShiny(mon) ? gMonShinyPaletteTable : gMonPaletteTable)[picSpecies].data,
                             sCardPic, 1))
        CardPicture(sCardPic, cx - CTR_DEX_TOP_DIM, floor + 4 - CardPictureBottom(sCardPic) * 2, 2);
    /* Its name, large, and the level under it. */
    GetMonData(mon, MON_DATA_NICKNAME, name);
    name[POKEMON_NAME_LENGTH] = EOS;
    DrawLabel(&sNormal, egg ? Ascii("EGG", buf, sizeof(buf)) : name, cx, 172, 2, C_WHITE, outline);
    /* where it is, top left */
    int badgeW = StrWidth(&sNormal, badge) + 16;

    if (badgeW < 30)
        badgeW = 30;
    FlatBox(6, 6, badgeW, 18, 9, C_BLACK, 7);
    DrawLabel(&sNormal, badge, 6 + badgeW / 2, 8, 1, C_WHITE, outline);
    if (egg)
    {
        FlatBox(px, 70, 192, 64, 10, C_BLACK, 7);
        DrawStrCentred(&sNormal, Ascii("An EGG. What will", buf, sizeof(buf)), px + 96, 82, C_WHITE, C_WHITE_SHADOW);
        DrawStrCentred(&sNormal, Ascii("hatch from it?", buf, sizeof(buf)), px + 96, 102, C_WHITE, C_WHITE_SHADOW);
        return;
    }
    {
        u8 level = GetMonData(mon, MON_DATA_LEVEL), gender = GetMonGender(mon);
        u32 exp = GetMonData(mon, MON_DATA_EXP);
        u8 rate = gSpeciesInfo[species].growthRate;
        int w, x;

        Ascii("Lv", buf, sizeof(buf));
        w = StrWidth(&sNormal, buf) + 2 + NumberWidth(&sNormal, level);
        if (gender != MON_GENDERLESS)
            w += 12;
        x = cx - w / 2;
        x = DrawStr(&sNormal, buf, x, 204, light, C_WHITE_SHADOW) + 2;
        DrawNumber(&sNormal, level, x + NumberWidth(&sNormal, level), 204, C_WHITE, C_WHITE_SHADOW);
        x += NumberWidth(&sNormal, level) + 4;
        if (gender != MON_GENDERLESS)
        {
            buf[0] = gender == MON_MALE ? CHAR_MALE : CHAR_FEMALE;
            buf[1] = EOS;
            DrawStr(&sNormal, buf, x, 204, gender == MON_MALE ? C565(0x80, 0xC0, 0xFF) : C565(0xFF, 0x90, 0xA8),
                    C_WHITE_SHADOW);
        }
        /* EXP to the next level */
        if (level < MAX_LEVEL)
        {
            u32 base = gExperienceTables[rate][level], next = gExperienceTables[rate][level + 1];

            CardBar(cx - 60, 224, 120, 6, exp > base ? exp - base : 0, next - base, C565(0x58, 0xB8, 0xF8));
        }
    }
    /* The panel on the right. */
    FlatBox(px - 4, 6, 200, 228, 10, C_BLACK, 7);
    {
        int x = px + 4;
        const u8 *nature = gNatureNamePointers[GetNature(mon)];

        DrawTypeTag(x, 12, type1);
        if (type2 != type1)
            DrawTypeTag(x + TypeTagWidth(type1) + 4, 12, type2);
        DrawStrRight(&sSmall, nature, px + 188, 12, C565(0xF8, 0xE0, 0x90), C_WHITE_SHADOW);
    }
    /* HP */
    {
        u16 hp = GetMonData(mon, MON_DATA_HP), maxHP = GetMonData(mon, MON_DATA_MAX_HP);
        u32 status = GetMonData(mon, MON_DATA_STATUS);
        MonView m = {.species = species, .hp = hp, .maxHP = maxHP, .status = status};
        u16 tagColour, colour = hp * 2 > maxHP ? C_HP_GREEN : hp * 5 > maxHP ? C_HP_YELLOW : C_HP_RED;
        const char *tag = StatusTag(&m, &tagColour);
        int x = px + 4, right;

        if (tag)
        {
            FlatBox(x, 30, 27, 13, 5, tagColour, 16);
            DrawLabel(&sSmall, Ascii(tag, buf, sizeof(buf)), x + 13, 30, 1, C_WHITE, Mix(tagColour, C_BLACK, 1, 2));
            x += 31;
        }
        DrawStr(&sSmall, Ascii("HP", buf, sizeof(buf)), x, 30, C565(0xF8, 0xE0, 0x90), C_WHITE_SHADOW);
        right = px + 188;
        DrawNumber(&sSmall, maxHP, right, 30, C_WHITE, C_WHITE_SHADOW);
        right -= NumberWidth(&sSmall, maxHP);
        DrawStrRight(&sSmall, Ascii("/", buf, sizeof(buf)), right, 30, light, C_WHITE_SHADOW);
        right -= StrWidth(&sSmall, buf);
        DrawNumber(&sSmall, hp, right, 30, C_WHITE, C_WHITE_SHADOW);
        right -= NumberWidth(&sSmall, hp);
        CardBar(x + 18, 33, right - 6 - (x + 18), 7, hp, maxHP, colour);
    }
    /* The stats, three to a row; or, with STATS, its IVs or EVs. */
    if (sStatsMode == STATS_PLAIN)
    {
        static const char *const labels[5] = {"ATK", "DEF", "SPD", "SP.ATK", "SP.DEF"};
        static const u8 stats[5] = {MON_DATA_ATK, MON_DATA_DEF, MON_DATA_SPEED, MON_DATA_SPATK, MON_DATA_SPDEF};

        for (int s = 0; s < 5; ++s)
        {
            int x = px + 4 + (s % 3) * 66, y = 50 + (s / 3) * 15;

            DrawStr(&sSmall, Ascii(labels[s], buf, sizeof(buf)), x, y, light, C_WHITE_SHADOW);
            DrawNumber(&sSmall, GetMonData(mon, stats[s]), x + 54, y, C_WHITE, C_WHITE_SHADOW);
        }
    }
    else
    {
        static const char *const labels[6] = {"HP", "ATK", "DEF", "SPD", "SP.ATK", "SP.DEF"};
        static const u8 ivs[6] = {MON_DATA_HP_IV, MON_DATA_ATK_IV, MON_DATA_DEF_IV,
                                  MON_DATA_SPEED_IV, MON_DATA_SPATK_IV, MON_DATA_SPDEF_IV};
        static const u8 evs[6] = {MON_DATA_HP_EV, MON_DATA_ATK_EV, MON_DATA_DEF_EV,
                                  MON_DATA_SPEED_EV, MON_DATA_SPATK_EV, MON_DATA_SPDEF_EV};
        bool8 iv = sStatsMode == STATS_IV;
        u16 tint = iv ? C565(0xF8, 0xC8, 0x60) : C565(0x80, 0xE0, 0x90);

        for (int s = 0; s < 6; ++s)
        {
            int x = px + 4 + (s % 3) * 66, y = 50 + (s / 3) * 15;
            u32 value = GetMonData(mon, iv ? ivs[s] : evs[s]);
            /* a perfect IV, or EVs at their cap, in gold */
            bool8 best = iv ? value == 31 : value >= 252;

            DrawStr(&sSmall, Ascii(labels[s], buf, sizeof(buf)), x, y, tint, C_WHITE_SHADOW);
            DrawNumber(&sSmall, value, x + 54, y, best ? C565(0xFF, 0xE0, 0x40) : C_WHITE, C_WHITE_SHADOW);
        }
        /* what the numbers are, by the place in the party */
        FlatBox(10 + badgeW, 6, 34, 18, 9, tint, 16);
        DrawLabel(&sSmall, Ascii(iv ? "IVs" : "EVs", buf, sizeof(buf)), 27 + badgeW, 8, 1, C_WHITE,
                  Mix(tint, C_BLACK, 1, 2));
    }
    /* The moves: a pill each in its type's colour, with its PP. */
    {
        u8 bonuses = GetMonData(mon, MON_DATA_PP_BONUSES);

        for (int i = 0; i < MAX_MON_MOVES; ++i)
        {
            u16 move = GetMonData(mon, MON_DATA_MOVE1 + i);
            int y = 84 + i * 25;

            if (move == MOVE_NONE)
            {
                FlatBox(px + 2, y, 188, 21, 8, C_BLACK, 6);
                DrawStrCentred(&sSmall, Ascii("-", buf, sizeof(buf)), px + 96, y + 4, light, C_WHITE_SHADOW);
                continue;
            }
            {
                u8 type = gBattleMoves[move].type;
                u16 c = sTypeColours[type < NUMBER_OF_MON_TYPES ? type : TYPE_NORMAL];
                u8 pp = GetMonData(mon, MON_DATA_PP1 + i), maxPP = CalculatePPWithBonus(move, bonuses, i);
                u16 ppColour = pp == 0 ? C565(0xFF, 0x80, 0x70) : pp * 4 <= maxPP ? C565(0xF8, 0xD0, 0x60) : C_WHITE;
                int right = px + 182;

                FlatBox(px + 2, y, 188, 21, 8, Mix(c, C_BLACK, 1, 2), 16);
                SoftBox(px + 3, y + 1, 186, 19, 7, Mix(c, C_WHITE, 1, 4), c, c, Mix(c, C_BLACK, 1, 4), 16);
                DrawStr(&sNormal, gMoveNames[move], px + 10, y + 3, C_WHITE, Mix(c, C_BLACK, 1, 2));
                DrawNumber(&sSmall, maxPP, right, y + 4, C_WHITE, Mix(c, C_BLACK, 1, 2));
                right -= NumberWidth(&sSmall, maxPP);
                DrawStrRight(&sSmall, Ascii("/", buf, sizeof(buf)), right, y + 4, C_WHITE, Mix(c, C_BLACK, 1, 2));
                right -= StrWidth(&sSmall, buf);
                DrawNumber(&sSmall, pp, right, y + 4, ppColour, Mix(c, C_BLACK, 1, 2));
            }
        }
    }
    /* The ability and the item held. */
    {
        u16 item = GetMonData(mon, MON_DATA_HELD_ITEM);
        u8 ability = GetAbilityBySpecies(species, GetMonData(mon, MON_DATA_ABILITY_NUM));

        DrawStr(&sSmall, Ascii("ABILITY", buf, sizeof(buf)), px + 4, 190, light, C_WHITE_SHADOW);
        DrawStrRight(&sSmall, gAbilityNames[ability], px + 188, 190, C_WHITE, C_WHITE_SHADOW);
        DrawStr(&sSmall, Ascii("ITEM", buf, sizeof(buf)), px + 4, 208, light, C_WHITE_SHADOW);
        DrawStrRight(&sSmall, item == ITEM_NONE ? Ascii("None", buf, sizeof(buf)) : ItemId_GetName(item), px + 188, 208,
                     item == ITEM_NONE ? light : C_WHITE, C_WHITE_SHADOW);
    }
}

static void DrawPartyCard(int slot)
{
    u8 badge[2] = {CHAR_0 + slot + 1, EOS};

    DrawMonCard(&gPlayerParty[slot], badge);
}

/* CardFrame: TRUE while the party's card shows. */
static bool8 PartyCardFrame(void)
{
    u32 hash;

    if (!sPartyShown || sView.partyPick < 0 || gMain.inBattle)
        return FALSE;
    hash = PartyCardHash(sView.partyPick) ^ (sStatsMode * 0x9E3779B9u);
    if (sCardKind != CARD_PARTY || hash != sCardHash)
    {
        Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
        DrawPartyCard(sView.partyPick);
        Target(sCanvas, W, H);
        CardShow(CTR_CARD_PLAIN);
        sCardKind = CARD_PARTY;
        sCardHash = hash;
    }
    return TRUE;
}
