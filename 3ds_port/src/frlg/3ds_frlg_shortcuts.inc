/*
 * The item shortcuts: a row on the field's touch panel, between the party
 * and the START menu's buttons (included by 3ds_frlg_bottom.c after the bag,
 * whose item icons it draws).
 *
 * The Bicycle, the best rod, the Itemfinder and the best Repel in the bag,
 * each a tap away, as SELECT is for the one registered item. A tap asks the
 * field (SHORTCUT_REQUEST + slot); where the START menu would open, the
 * field uses the item as SELECT does (start_menu.c, CtrStartMenu_Open ->
 * item_menu.c, CtrField_UseItem). A slot whose item the bag hasn't got is
 * greyed and does nothing.
 */

static const u16 sShortcutChoices[SHORTCUTS][3] = {
    {ITEM_BICYCLE},
    {ITEM_SUPER_ROD, ITEM_GOOD_ROD, ITEM_OLD_ROD},
    {ITEM_ITEMFINDER},
    {ITEM_MAX_REPEL, ITEM_SUPER_REPEL, ITEM_REPEL},
};
static const char *const sShortcutNames[SHORTCUTS] = {"BIKE", "ROD", "FINDER", "REPEL"};

/* The item a slot would use now, or ITEM_NONE (the field asks: start_menu.c). */
u16 CtrShortcut_Item(u8 slot)
{
    if (slot >= SHORTCUTS)
        return ITEM_NONE;
    for (int c = 0; c < 3 && sShortcutChoices[slot][c] != ITEM_NONE; ++c)
        if (CheckBagHasItem(sShortcutChoices[slot][c], 1))
            return sShortcutChoices[slot][c];
    return ITEM_NONE;
}

static void ReadShortcuts(View *v)
{
    for (int i = 0; i < SHORTCUTS; ++i)
    {
        v->shortcut[i] = CtrShortcut_Item(i);
        v->shortcutCount[i] = 0;
        if (i == 3 && v->shortcut[i] != ITEM_NONE)
            v->shortcutCount[i] = BagGetQuantityByItemId(v->shortcut[i]);
    }
    v->statsMode = sStatsMode;
    if (v->partyPick >= 0) /* the party's extras: whether each would do anything */
    {
        struct Pokemon *mon = &gPlayerParty[v->partyPick];
        bool8 egg = GetMonData(mon, MON_DATA_IS_EGG);

        memset(v->shortcut, 0, sizeof(v->shortcut));
        memset(v->shortcutCount, 0, sizeof(v->shortcutCount));
        v->shortcut[PX_BOXES] = TRUE;
        v->shortcutCount[PX_RELEARN] = egg ? 0 : GetNumberOfRelearnableMoves(mon);
        v->shortcut[PX_RELEARN] = v->shortcutCount[PX_RELEARN] != 0;
        v->shortcut[PX_STATS] = !egg;
    }
}

/* ── The party's extras, in the row while a Pokémon is picked ──
 *
 * BOXES opens the PC's boxes where you stand (start_menu.c ->
 * pokemon_storage_system, which then returns to the field); RELEARN the
 * move relearner for the Pokémon picked (learn_move.c), free, when it has
 * moves to remember; STATS turns its card on the top screen through its
 * stats, its IVs and its EVs. */

#define PX_W ((W - 8 - (PX_COUNT - 1) * 4) / PX_COUNT)
#define PX_X(i) (4 + (i) * (PX_W + 4))

static u8 PartyExtraAt(int x, int y)
{
    for (int i = 0; i < PX_COUNT; ++i)
        if (Inside(x, y, PX_X(i), SHORTCUT_Y, PX_W, SHORTCUT_H))
            return i;
    return NO_ACTION;
}

static bool8 PartyExtraReleased(const View *v, int x, int y)
{
    u8 hit;

    if (v->partyPick < 0 || sCardDragging)
        return FALSE;
    hit = PartyExtraAt(x, y);
    if (hit == NO_ACTION)
        return FALSE;
    if (hit != PartyExtraAt(sTouchStartX, sTouchStartY) || !v->shortcut[hit] || sRequest != NO_ACTION)
        return TRUE;
    switch (hit)
    {
    case PX_BOXES:
        Request(REQUEST_BOXES);
        break;
    case PX_RELEARN:
        Request(REQUEST_RELEARN | v->partyPick);
        break;
    case PX_STATS:
        sStatsMode = (sStatsMode + 1) % STATS_COUNT;
        PlaySE(SE_SELECT);
        break;
    }
    return TRUE;
}

static void DrawPartyExtras(const View *v)
{
    static const char *const names[PX_COUNT] = {"BOXES", "RELEARN", "STATS"};
    static const char *const modes[STATS_COUNT] = {"STATS", "IVs", "EVs"};
    static const u16 accents[PX_COUNT] = {C565(0x58, 0x98, 0xE8), C565(0xE8, 0x80, 0x58), C565(0x68, 0xC0, 0x78)};
    u8 buf[16];
    char detail[12];

    for (int i = 0; i < PX_COUNT; ++i)
    {
        int x = PX_X(i), y = SHORTCUT_Y;
        bool8 on = v->shortcut[i] != 0;
        bool8 down = on && v->shortcutDown == i;
        u16 top = down ? C_BUTTON_DOWN : on ? C565(0xF4, 0xF6, 0xFA) : C565(0x50, 0x5C, 0x70);
        u16 bottom = down ? C_BUTTON_DOWN : on ? C565(0xC8, 0xD4, 0xE0) : C565(0x40, 0x4A, 0x5C);
        int dy = down ? 1 : 0;
        const char *d = "";

        switch (i)
        {
        case PX_BOXES: d = "PC"; break;
        case PX_RELEARN:
            if (on)
                snprintf(detail, sizeof(detail), "%u MOVE%s", v->shortcutCount[i], v->shortcutCount[i] == 1 ? "" : "S");
            else
                snprintf(detail, sizeof(detail), "NONE");
            d = detail;
            break;
        case PX_STATS:
            snprintf(detail, sizeof(detail), "SHOW %s", modes[(v->statsMode + 1) % STATS_COUNT]);
            d = detail;
            break;
        }
        FlatBox(x, y + 1, PX_W, SHORTCUT_H, 7, C_BLACK, 8);
        CardFace(x, y + dy, PX_W, SHORTCUT_H - 1, top, bottom);
        FlatBox(x + 5, y + 5 + dy, 5, SHORTCUT_H - 11, 2, on ? accents[i] : C565(0x38, 0x42, 0x52), 16);
        DrawStr(&sSmall, Ascii(names[i], buf, sizeof(buf)), x + 15, y + 1 + dy,
                on ? C_TEXT : C565(0x98, 0xA4, 0xB4), on ? C_TEXT_SHADOW : C565(0x38, 0x42, 0x52));
        DrawStr(&sSmall, Ascii(d, buf, sizeof(buf)), x + 15, y + 12 + dy, on ? C_TEXT_OFF : C565(0x98, 0xA4, 0xB4),
                on ? C_TEXT_SHADOW : C565(0x38, 0x42, 0x52));
    }
}

static u8 ShortcutAt(int x, int y)
{
    for (int i = 0; i < SHORTCUTS; ++i)
        if (Inside(x, y, SHORTCUT_X(i), SHORTCUT_Y, SHORTCUT_W, SHORTCUT_H))
            return i;
    return NO_ACTION;
}

static const char *ShortcutDetail(const View *v, int i, char *buf, int size)
{
    switch (v->shortcut[i])
    {
    case ITEM_OLD_ROD: return "OLD";
    case ITEM_GOOD_ROD: return "GOOD";
    case ITEM_SUPER_ROD: return "SUPER";
    case ITEM_BICYCLE: return TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_MACH_BIKE | PLAYER_AVATAR_FLAG_ACRO_BIKE) ? "OFF" : "RIDE";
    case ITEM_ITEMFINDER: return "SEEK";
    case ITEM_REPEL: case ITEM_SUPER_REPEL: case ITEM_MAX_REPEL:
        snprintf(buf, size, "x%u", v->shortcutCount[i]);
        return buf;
    }
    return "";
}

static void DrawShortcuts(const View *v)
{
    u8 buf[16];
    char detail[8];

    if (v->partyPick >= 0)
    {
        DrawPartyExtras(v);
        return;
    }
    for (int i = 0; i < SHORTCUTS; ++i)
    {
        int x = SHORTCUT_X(i), y = SHORTCUT_Y;
        bool8 have = v->shortcut[i] != ITEM_NONE, on = have && v->enabled;
        bool8 down = on && v->shortcutDown == i;
        u16 top = down ? C_BUTTON_DOWN : on ? C565(0xF4, 0xF6, 0xFA) : C565(0x50, 0x5C, 0x70);
        u16 bottom = down ? C_BUTTON_DOWN : on ? C565(0xC8, 0xD4, 0xE0) : C565(0x40, 0x4A, 0x5C);
        int dy = down ? 1 : 0;

        FlatBox(x, y + 1, SHORTCUT_W, SHORTCUT_H, 7, C_BLACK, 8);
        CardFace(x, y + dy, SHORTCUT_W, SHORTCUT_H - 1, top, bottom);
        if (have)
            DrawItemIcon(v->shortcut[i], x + 1, y + dy, 1);
        else
            FlatBox(x + 6, y + 6 + dy, 14, 14, 7, C565(0x38, 0x42, 0x52), 16);
        DrawStr(&sSmall, Ascii(sShortcutNames[i], buf, sizeof(buf)), x + 27, y + 1 + dy,
                on ? C_TEXT : C565(0x98, 0xA4, 0xB4), on ? C_TEXT_SHADOW : C565(0x38, 0x42, 0x52));
        if (have)
            DrawStr(&sSmall, Ascii(ShortcutDetail(v, i, detail, sizeof(detail)), buf, sizeof(buf)), x + 27,
                    y + 12 + dy, on ? C_TEXT_OFF : C565(0x98, 0xA4, 0xB4),
                    on ? C_TEXT_SHADOW : C565(0x38, 0x42, 0x52));
    }
}
