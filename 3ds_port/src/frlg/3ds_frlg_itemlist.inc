/*
 * The shop's buy list, the TM Case and the Berry Pouch on the touch screen
 * (included by 3ds_frlg_bottom.c, after the game's bag: it draws with the
 * touch bag's list and rows).
 *
 * The bottom screen shows what the screen lists as the touch bag looks:
 * a list to drag and tap, with each row's icon, name and price or how many
 * there are (a TM or HM as its move, coloured by type), and buttons down
 * the side; the top screen shows the item picked at large. list_menu.c and
 * menu.c (CtrList_Send, CtrMenu_Send) take each pick as if made by hand, so
 * what follows is the game's own:
 *
 *  - the list: a tap picks a row (the game's cursor goes there too) and a
 *    second tap, or BUY or SELECT, chooses it; CLOSE closes;
 *  - a TM's or berry's menu (USE, GIVE, TOSS, EXIT): its entries as the
 *    side buttons;
 *  - anything else it asks (how many, YES/NO, a message): +1, -1, +10, OK
 *    and BACK, which press the game's Up, Down, Right, A and B.
 *
 * Nothing is held: the game's buttons work as ever, and the list follows
 * its cursor.
 */

enum { ILB_0, ILB_1, ILB_2, ILB_3, ILB_CLOSE, ILB_COUNT };

static struct CtrItemList sIl;
static bool8 sIlShown;
static u8 sIlKind, sIlPhase, sIlWait, sIlListTask;
static u16 sIlCursor;
static s32 sIlScroll, sIlTarget, sIlVelocity, sIlScroll0;
static bool8 sIlAnimating, sIlTouching, sIlDragging;
static s16 sIlDownX, sIlDownY, sIlLastX, sIlLastY;

static const u16 sIlBusyKeys[ILB_COUNT] = { DPAD_UP, DPAD_DOWN, DPAD_RIGHT, A_BUTTON, B_BUTTON };
static const char *const sIlBusyLabels[ILB_COUNT] = { "+1", "-1", "+10", "OK", "BACK" };

static bool8 IlGet(struct CtrItemList *l)
{
    return CtrShop_GetList(l) || CtrTmCase_GetList(l) || CtrBerryPouch_GetList(l);
}

static bool8 IlIsMove(u16 item)
{
    return item >= ITEM_TM01 && item <= ITEM_HM08;
}

static u16 IlMove(u16 item)
{
    return IlIsMove(item) ? ItemIdToBattleMoveId(item) : MOVE_NONE;
}

/* What a row shows on the right: the price at a shop, else how many. */
static u16 IlValue(u8 kind, u16 i)
{
    u16 item = sIl.items[i];

    if (kind == CTR_ITEMLIST_SHOP)
        return ItemId_GetPrice(item);
    return kind == CTR_ITEMLIST_TMCASE ? BagGetQuantityByPocketPosition(POCKET_TM_CASE, i)
                                       : BagGetQuantityByPocketPosition(POCKET_BERRY_POUCH, i);
}

static u32 IlHash(void)
{
    u32 h = 0x2545F491u ^ sIl.kind ^ (u32)sIl.count << 8;

    for (int i = 0; i < sIl.count; ++i)
        h = (h ^ sIl.items[i] ^ (u32)IlValue(sIl.kind, i) << 16) * 0x01000193u;
    return h;
}

static s32 IlClamp(s32 scroll, u16 count)
{
    s32 max = BagMaxScroll(count);

    return scroll < 0 ? 0 : scroll > max ? max : scroll;
}

static void IlShowCursor(u16 count)
{
    s32 top = (s32)sIlCursor * BAG_ROW_H, target = sIlScroll;

    if (sIlCursor >= count)
        return;
    if (top < target + 2)
        target = top - 2;
    else if (top + BAG_ROW_H > target + BAG_LIST_H - 2)
        target = top + BAG_ROW_H - BAG_LIST_H + 2;
    sIlTarget = IlClamp(target, count);
    sIlAnimating = sIlTarget != sIlScroll;
    sIlVelocity = 0;
}

static void IlMotion(u16 count)
{
    if (sIlTouching)
        return;
    if (sIlVelocity)
    {
        sIlScroll += sIlVelocity / 16;
        sIlVelocity = sIlVelocity * 15 / 16;
        if (sIlScroll <= 0 || sIlScroll >= BagMaxScroll(count) || (sIlVelocity < 16 && sIlVelocity > -16))
            sIlVelocity = 0;
        sIlScroll = IlClamp(sIlScroll, count);
    }
    else if (sIlAnimating)
    {
        s32 d = sIlTarget - sIlScroll;

        sIlScroll += d > 3 || d < -3 ? d / 3 : d;
        sIlAnimating = sIlScroll != sIlTarget;
    }
}

static u8 IlButtonAt(int x, int y)
{
    for (int b = 0; b < ILB_COUNT; ++b)
        if (Inside(x, y, BAG_SIDE_X, BAG_SIDE_Y(b), BAG_SIDE_W, BAG_SIDE_H))
            return b;
    return NO_ACTION;
}

static bool8 IlButtonOn(const View *v, u8 b)
{
    switch (v->ilPhase)
    {
    case CTR_ITEMLIST_LIST:
        return (b == ILB_0 && v->bagCursor < v->bagCount) || (b == ILB_CLOSE && v->ilCanClose);
    case CTR_ITEMLIST_MENU:
        return b < v->ilMenuCount || b == ILB_CLOSE;
    }
    return TRUE;
}

static void IlSendRow(u8 act, u16 row)
{
    if (sIlListTask == 0xFF)
        return;
    CtrList_Send(sIlListTask, act, row);
    sIlWait = 4; /* the game's cursor not read back until it has had it */
}

static void IlButton(const View *v, u8 b)
{
    if (!IlButtonOn(v, b))
        return;
    switch (v->ilPhase)
    {
    case CTR_ITEMLIST_LIST:
        if (b == ILB_CLOSE)
            IlSendRow(CTR_LIST_CANCEL, 0);
        else
            IlSendRow(CTR_LIST_CHOOSE, sIlCursor);
        break;
    case CTR_ITEMLIST_MENU:
        CtrMenu_Send(b == ILB_CLOSE ? CTR_MENU_CANCEL : (s8)b);
        break;
    default:
        PlaySE(SE_SELECT);
        sPressKeys |= sIlBusyKeys[b];
        break;
    }
}

static void IlTapped(const View *v, int x, int y)
{
    u8 b = IlButtonAt(x, y);
    int row;

    if (b != NO_ACTION)
    {
        IlButton(v, b);
        return;
    }
    if (v->ilPhase != CTR_ITEMLIST_LIST)
        return;
    row = BagRowAt(v, x, y);
    if (row < 0)
        return;
    if (row == sIlCursor)
        IlSendRow(CTR_LIST_CHOOSE, row); /* a second tap chooses it */
    else
    {
        sIlCursor = row;
        IlSendRow(CTR_LIST_MOVE, row);
        IlShowCursor(v->bagCount);
    }
}

static void IlTouch(View *v)
{
    const CtrInput *input = CtrInput_Get();

    if (input->touchActive)
    {
        int x = input->touchX, y = input->touchY;

        if (!sIlTouching)
        {
            sIlTouching = TRUE;
            sIlDragging = FALSE;
            sIlDownX = x;
            sIlDownY = y;
            sIlScroll0 = sIlScroll;
            sIlVelocity = 0;
            sIlAnimating = FALSE;
        }
        if (!sIlDragging && v->ilPhase == CTR_ITEMLIST_LIST && BagRowAt(v, sIlDownX, sIlDownY) >= 0
            && (y - sIlDownY > BAG_DRAG || sIlDownY - y > BAG_DRAG))
            sIlDragging = TRUE;
        if (sIlDragging)
        {
            s32 was = sIlScroll;

            sIlScroll = IlClamp(sIlScroll0 - (y - sIlDownY), v->bagCount);
            sIlVelocity = (sIlVelocity + (sIlScroll - was) * 16) / 2;
        }
        else
        {
            u8 b = IlButtonAt(x, y);

            if (b != NO_ACTION && b == IlButtonAt(sIlDownX, sIlDownY) && IlButtonOn(v, b))
                v->bagPressed = b;
            if (v->ilPhase == CTR_ITEMLIST_LIST)
                v->bagRowDown = BagRowAt(v, x, y);
        }
        sIlLastX = x;
        sIlLastY = y;
        return;
    }
    if (!sIlTouching)
        return;
    sIlTouching = FALSE;
    if (sIlDragging)
    {
        sIlDragging = FALSE;
        return;
    }
    sIlVelocity = 0;
    if (IlButtonAt(sIlDownX, sIlDownY) != IlButtonAt(sIlLastX, sIlLastY))
        return;
    IlTapped(v, sIlLastX, sIlLastY);
}

/* ReadView, after the summary: TRUE while one of the lists is up. */
static bool8 ReadItemList(View *v)
{
    u16 count;

    if (!IlGet(&sIl))
    {
        if (sIlShown)
        {
            CtrList_Drop();
            CtrMenu_Drop();
        }
        sIlShown = FALSE;
        return FALSE;
    }
    count = sIl.count;
    if (!sIlShown || sIl.kind != sIlKind)
    {
        sIlShown = TRUE;
        sIlKind = sIl.kind;
        sIlPhase = 0xFF;
        sIlWait = 0;
        sIlCursor = sIl.phase == CTR_ITEMLIST_LIST ? CtrList_Row(sIl.listTask) : 0;
        sIlScroll = sIlTarget = IlClamp((s32)sIlCursor * BAG_ROW_H - BAG_LIST_H / 2, count);
        sIlVelocity = 0;
        sIlAnimating = FALSE;
    }
    if (sIl.phase != sIlPhase)
    {
        if (sIl.phase != CTR_ITEMLIST_LIST)
            CtrList_Drop();
        if (sIl.phase != CTR_ITEMLIST_MENU)
            CtrMenu_Drop();
        sIlPhase = sIl.phase;
        sIlTouching = sIlDragging = FALSE;
        sIlWait = 0;
    }
    sIlListTask = sIl.phase == CTR_ITEMLIST_LIST ? sIl.listTask : 0xFF;
    if (sIl.phase == CTR_ITEMLIST_LIST)
    {
        /* the list follows the game's cursor, once it has had a tap's */
        if (sIlWait)
            --sIlWait;
        else
        {
            u16 row = CtrList_Row(sIl.listTask);

            if (row != sIlCursor)
            {
                sIlCursor = row;
                IlShowCursor(count);
            }
        }
    }
    v->screen = SCREEN_ITEMLIST;
    v->inGame = TRUE;
    v->ilKind = sIl.kind;
    v->ilPhase = sIl.phase;
    v->ilCanClose = sIl.canClose;
    v->ilMenuCount = sIl.menuCount;
    for (int i = 0; i < CTR_ITEMLIST_MENU_MAX; ++i)
        v->ilMenu[i] = i < sIl.menuCount ? sIl.menu[i] : NULL;
    v->ilMenuPick = sIl.phase == CTR_ITEMLIST_MENU ? CtrMenu_Cursor() : 0;
    v->ilMoney = sIl.kind == CTR_ITEMLIST_SHOP ? GetMoney(&gSaveBlock1Ptr->money) : 0;
    v->bagCount = count;
    v->bagHash = IlHash();
    v->bagPressed = NO_ACTION;
    v->bagRowDown = -1;
    v->iconFrame = 0;
    v->enabled = 0;
    v->partyOn = FALSE;
    if (sIl.ready || sIl.phase == CTR_ITEMLIST_BUSY)
        IlTouch(v);
    IlMotion(count);
    v->bagCursor = sIlCursor;
    v->bagScroll = sIlScroll;
    return TRUE;
}

/* ── Drawing ── */

static const char *IlTitle(u8 kind)
{
    switch (kind)
    {
    case CTR_ITEMLIST_SHOP:   return "SHOP";
    case CTR_ITEMLIST_TMCASE: return "TM CASE";
    }
    return "BERRY POUCH";
}

static u16 IlColour(u8 kind)
{
    switch (kind)
    {
    case CTR_ITEMLIST_SHOP:   return C565(0x30, 0x78, 0xD0);
    case CTR_ITEMLIST_TMCASE: return C565(0x88, 0x50, 0xC0);
    }
    return C565(0x50, 0x98, 0x40);
}

static void DrawItemListHeader(const View *v)
{
    u16 c = IlColour(v->ilKind);
    u8 buf[24];

    SoftBox(0, 0, W, HEADER_H, 0, Mix(c, C_WHITE, 1, 4), c, c, Mix(c, C_BLACK, 1, 3), 16);
    FillRect(0, HEADER_H - 1, W, 1, Mix(c, C_WHITE, 1, 2));
    FlatBox(0, HEADER_H, W, 2, 0, C_BLACK, 6);
    DrawStr(&sNormal, Ascii(IlTitle(v->ilKind), buf, sizeof(buf)), 8, 4, C_WHITE, Mix(c, C_BLACK, 1, 2));
    if (v->ilKind == CTR_ITEMLIST_SHOP)
    {
        snprintf((char *)buf, sizeof(buf), "$%lu", (unsigned long)v->ilMoney);
        FlatBox(W - 96, 3, 92, HEADER_H - 6, 8, C_BLACK, 8);
        DrawStrRight(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), W - 10, 4, C_WHITE, C_BLACK);
    }
    else
    {
        snprintf((char *)buf, sizeof(buf), "%u", v->bagCount);
        DrawStrRight(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), W - 10, 4, C_WHITE, Mix(c, C_BLACK, 1, 2));
    }
}

/* "TM05" or "HM01" */
static const u8 *IlMachine(u16 item, u8 *buf, int size)
{
    if (item >= ITEM_HM01)
        snprintf((char *)buf, size, "HM%02u", item - ITEM_HM01 + 1);
    else
        snprintf((char *)buf, size, "TM%02u", item - ITEM_TM01 + 1);
    return Ascii((const char *)buf, buf, size);
}

static void DrawItemListRow(u8 kind, u16 item, u16 value, bool8 picked, bool8 down, int y)
{
    int x = 4, w = BAG_ROW_W, h = BAG_ROW_H - 4, right = x + w - 8;
    u16 move = IlMove(item);
    u8 buf[16];

    if (picked)
    {
        FlatBox(x - 2, y - 2, w + 4, h + 4, 9, C565(0xF8, 0xC8, 0x70), 16);
        FlatBox(x - 1, y - 1, w + 2, h + 2, 8, C_WHITE, 16);
    }
    CardFace(x, y, w, h, down ? C_BUTTON_DOWN : picked ? C565(0xFF, 0xF8, 0xE8) : C_CARD,
             picked ? C565(0xF0, 0xD0, 0x98) : C_CARD_SHADE);
    FlatBox(x + 4, y + 3, 24, 24, 12, Mix(picked ? C565(0xF0, 0xD0, 0x98) : C_CARD_SHADE, C_CARD_RIM, 1, 5), 16);
    DrawItemIcon(item, x + 4, y + 3, 1);
    if (move != MOVE_NONE)
    {
        /* the move, its number and its type */
        DrawStr(&sNormal, gMoveNames[move], x + 34, y + 1, C_TEXT, C_TEXT_SHADOW);
        DrawStr(&sSmall, IlMachine(item, buf, sizeof(buf)), x + 34, y + 16, C_TEXT_OFF, C_TEXT_SHADOW);
        DrawTypeTag(x + 68, y + 16, gBattleMoves[move].type);
    }
    else
        DrawStr(&sNormal, ItemId_GetName(item), x + 34, y + (kind == CTR_ITEMLIST_SHOP ? 3 : 7), C_TEXT, C_TEXT_SHADOW);
    if (kind == CTR_ITEMLIST_SHOP)
    {
        snprintf((char *)buf, sizeof(buf), "$%u", value);
        DrawStrRight(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), right, move ? y + 14 : y + 14,
                     C565(0x30, 0x60, 0xB0), C_TEXT_SHADOW);
    }
    else if (item < ITEM_HM01 || item > ITEM_HM08)
    {
        DrawNumber(&sNormal, value, right, y + 14, C_TEXT, C_TEXT_SHADOW);
        right -= NumberWidth(&sNormal, value) + 1;
        buf[0] = CHAR_x;
        buf[1] = EOS;
        DrawStrRight(&sSmall, buf, right, y + 16, C_TEXT_OFF, C_TEXT_SHADOW);
    }
}

/* The touch bag's row cache, keyed apart from its own rows (bit 31 clear). */
static const u16 *ItemListRow(u8 kind, u16 item, u16 value, bool8 picked, bool8 down)
{
    u32 key = 0x40000000u | (item & 0x1FF) | (u32)(value & 0x3FFF) << 9 | (u32)picked << 23 | (u32)down << 24
            | (u32)(kind & 3) << 25;
    int slot = 0;

    ++sBagRowTick;
    for (int i = 0; i < BAG_CACHE; ++i)
    {
        if (sBagRowKey[i] == key)
        {
            sBagRowUsed[i] = sBagRowTick;
            return sBagRowCache[i];
        }
        if (sBagRowUsed[i] < sBagRowUsed[slot])
            slot = i;
    }
    Target(sBagRowCache[slot], BAG_LIST_W, BAG_ROW_H);
    FillRect(0, 0, BAG_LIST_W, BAG_ROW_H, C_BAG_LIST);
    DrawItemListRow(kind, item, value, picked, down, 2);
    Target(sBagListCanvas, BAG_LIST_W, BAG_LIST_H);
    sBagRowKey[slot] = key;
    sBagRowUsed[slot] = sBagRowTick;
    return sBagRowCache[slot];
}

static void DrawItemListRows(const View *v)
{
    int first = v->bagScroll / BAG_ROW_H, track = BAG_LIST_H - 8;

    Target(sBagListCanvas, BAG_LIST_W, BAG_LIST_H);
    FillRect(0, 0, BAG_LIST_W, BAG_LIST_H, C_BAG_LIST);
    if (v->bagCount == 0)
    {
        u8 buf[32];

        DrawLabel(&sNormal, Ascii("Nothing in here", buf, sizeof(buf)), BAG_LIST_W / 2, BAG_LIST_H / 2 - 7, 1,
                  C565(0xC0, 0xA8, 0x90), C_BAG_LIST);
    }
    for (int i = first; i < v->bagCount && i * BAG_ROW_H - v->bagScroll < BAG_LIST_H; ++i)
        BagPutRow(ItemListRow(v->ilKind, sIl.items[i], IlValue(v->ilKind, i), i == v->bagCursor, i == v->bagRowDown),
                  i * BAG_ROW_H + 2 - v->bagScroll);
    if (BagMaxScroll(v->bagCount) > 0)
    {
        int total = v->bagCount * BAG_ROW_H + 4;
        int len = track * BAG_LIST_H / total, pos;

        if (len < 16) len = 16;
        pos = 4 + (track - len) * v->bagScroll / BagMaxScroll(v->bagCount);
        FlatBox(BAG_LIST_W - 6, 4, 4, track, 2, C565(0x18, 0x14, 0x10), 16);
        FlatBox(BAG_LIST_W - 6, pos, 4, len, 2, C565(0xD0, 0xB0, 0x80), 16);
    }
    Target(sCanvas, W, H);
    for (int c = 0; c < BAG_LIST_W; ++c)
        memcpy(&sCanvas[(BAG_LIST_X + c) * H + (H - (BAG_LIST_Y + BAG_LIST_H))], &sBagListCanvas[c * BAG_LIST_H],
               BAG_LIST_H * sizeof(u16));
}

static void DrawItemListButton(const View *v, u8 b)
{
    int x = BAG_SIDE_X, y = BAG_SIDE_Y(b), w = BAG_SIDE_W, h = BAG_SIDE_H;
    bool8 on = IlButtonOn(v, b);
    u8 buf[16];

    switch (v->ilPhase)
    {
    case CTR_ITEMLIST_LIST:
        if (b == ILB_0)
            LabelButtonLevel(x, y, w, h, C_POKEMON, on, on ? v->press[b] : 0,
                             Ascii(v->ilKind == CTR_ITEMLIST_SHOP ? "BUY" : "SELECT", buf, sizeof(buf)));
        else if (b == ILB_CLOSE && v->ilCanClose)
            LabelButtonLevel(x, y, w, h, C_CANCEL, TRUE, v->press[b], Ascii("CLOSE", buf, sizeof(buf)));
        break;
    case CTR_ITEMLIST_MENU:
        if (b < v->ilMenuCount)
        {
            if (b == v->ilMenuPick)
                FlatBox(x - 2, y - 2, w + 4, h + 4, 9, C565(0xF8, 0xD8, 0x60), 16);
            LabelButtonLevel(x, y, w, h, b == v->ilMenuCount - 1 ? C_CANCEL : b == 0 ? C_POKEMON : C_FIGHT, TRUE,
                             v->press[b], v->ilMenu[b]);
        }
        else if (b == ILB_CLOSE)
            LabelButtonLevel(x, y, w, h, C_CANCEL, TRUE, v->press[b], Ascii("BACK", buf, sizeof(buf)));
        break;
    default:
        LabelButtonLevel(x, y, w, h, b == 3 ? C_POKEMON : b == 4 ? C_CANCEL : C_BAG, TRUE, v->press[b],
                         Ascii(sIlBusyLabels[b], buf, sizeof(buf)));
        break;
    }
}

static void DrawItemList(const View *v)
{
    DrawItemListHeader(v);
    Shadow(BAG_LIST_X - 2, BAG_LIST_Y - 2, BAG_LIST_W + 4, BAG_LIST_H + 4, 6, 3, 7);
    FlatBox(BAG_LIST_X - 2, BAG_LIST_Y - 2, BAG_LIST_W + 4, BAG_LIST_H + 4, 6, C_CARD_RIM, 16);
    DrawItemListRows(v);
    if (v->ilPhase != CTR_ITEMLIST_LIST)
        FlatBox(BAG_LIST_X - 2, BAG_LIST_Y - 2, BAG_LIST_W + 4, BAG_LIST_H + 4, 6, C_BLACK, 10);
    for (int b = 0; b < ILB_COUNT; ++b)
        DrawItemListButton(v, b);
}

static bool8 RedrawItemList(const View *a, const View *b)
{
    View same = *b;

    same.bagCursor = a->bagCursor;
    same.bagScroll = a->bagScroll;
    same.bagPressed = a->bagPressed;
    same.bagRowDown = a->bagRowDown;
    same.ilMenuPick = a->ilMenuPick;
    memcpy(same.press, a->press, sizeof(same.press));
    if (memcmp(&same, a, sizeof(same)) != 0)
        return FALSE;
    if (a->bagCursor != b->bagCursor || a->bagScroll != b->bagScroll || a->bagRowDown != b->bagRowDown)
    {
        if (b->ilPhase != CTR_ITEMLIST_LIST)
            return FALSE;
        DrawItemListRows(b);
        Dirty(BAG_LIST_X, BAG_LIST_Y, BAG_LIST_W, BAG_LIST_H);
    }
    for (int i = 0; i < ILB_COUNT; ++i)
        if (a->press[i] != b->press[i] || a->bagCursor != b->bagCursor || a->ilMenuPick != b->ilMenuPick)
        {
            Restore(BAG_SIDE_X - 2, BAG_SIDE_Y(i) - 2, BAG_SIDE_W + 5, BAG_SIDE_H + 6);
            DrawItemListButton(b, i);
        }
    return TRUE;
}

/* ── The top card: the item picked ── */

static void DrawItemListCard(u8 kind, u16 item, u16 value, u32 money)
{
    const int cx = 96, cy = 104, tx = 196;
    u16 top = Mix(IlColour(kind), C_WHITE, 1, 4), bottom = Mix(IlColour(kind), C_BLACK, 1, 2);
    u16 outline = Mix(IlColour(kind), C_BLACK, 3, 4), soft = Mix(IlColour(kind), C_WHITE, 3, 4);
    u16 move = IlMove(item);
    u8 buf[40];
    int y;

    SoftBox(0, 0, TOPCARD_W, TOPCARD_H, 0, top, Mix(top, bottom, 1, 2), Mix(top, bottom, 1, 2), bottom, 16);
    CardStripes(C_WHITE, 2);
    DrawLabel(&sSmall, Ascii(IlTitle(kind), buf, sizeof(buf)), cx, 10, 1, soft, outline);
    if (item == ITEM_NONE)
    {
        CardDisc(cx, cy, 70, 70, C_WHITE, 3);
        DrawLabel(&sNormal, Ascii("Close", buf, sizeof(buf)), cx, cy - 14, 2, C_WHITE, outline);
        return;
    }
    CardDisc(cx, cy, 78, 78, C_WHITE, 3);
    CardDisc(cx, cy, 66, 66, soft, 9);
    CardDisc(cx, cy + 52, 40, 7, C_BLACK, 6);
    DrawItemIcon(item, cx - BAG_ICON * 2, cy - BAG_ICON * 2, 4);
    DrawLabel(&sNormal, move ? gMoveNames[move] : ItemId_GetName(item), cx, 190, 2, C_WHITE, outline);
    FlatBox(tx - 4, 24, 208, 196, 10, C_BLACK, 7);
    y = 32;
    if (kind == CTR_ITEMLIST_SHOP)
    {
        snprintf((char *)buf, sizeof(buf), "$%u each", value);
        DrawStr(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), tx + 6, y, C_WHITE, C_WHITE_SHADOW);
        snprintf((char *)buf, sizeof(buf), "In the bag x%u", BagGetQuantityByItemId(item));
        DrawStrRight(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), tx + 194, y + 2, soft, C_WHITE_SHADOW);
    }
    else if (move != MOVE_NONE && item >= ITEM_HM01)
        DrawStr(&sNormal, IlMachine(item, buf, sizeof(buf)), tx + 6, y, soft, C_WHITE_SHADOW);
    else
    {
        snprintf((char *)buf, sizeof(buf), "In the %s x%u", kind == CTR_ITEMLIST_TMCASE ? "case" : "pouch", value);
        DrawStr(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), tx + 6, y, C_WHITE, C_WHITE_SHADOW);
    }
    FillRect(tx + 6, y + 20, 186, 1, Mix(IlColour(kind), C_WHITE, 1, 2));
    y += 28;
    if (move != MOVE_NONE)
    {
        /* the move: its type, power, accuracy and PP */
        const struct BattleMove *m = &gBattleMoves[move];

        DrawTypeTag(tx + 6, y, m->type);
        if (m->power > 1)
            snprintf((char *)buf, sizeof(buf), "POW %u", m->power);
        else
            snprintf((char *)buf, sizeof(buf), "POW ---");
        DrawStr(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), tx + 46, y, C_WHITE, C_WHITE_SHADOW);
        if (m->accuracy)
            snprintf((char *)buf, sizeof(buf), "ACC %u", m->accuracy);
        else
            snprintf((char *)buf, sizeof(buf), "ACC ---");
        DrawStr(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), tx + 96, y, C_WHITE, C_WHITE_SHADOW);
        snprintf((char *)buf, sizeof(buf), "PP %u", m->pp);
        DrawStrRight(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), tx + 194, y, C_WHITE, C_WHITE_SHADOW);
        y += 18;
    }
    DrawDexLines(ItemId_GetDescription(item), tx + 6, y, 18, move ? 4 : 5, C_WHITE, C_WHITE_SHADOW);
    if (kind == CTR_ITEMLIST_SHOP)
    {
        bool8 afford = money >= value;
        u16 c = afford ? C_POKEMON : C_FIGHT;

        FlatBox(tx + 6, 186, 186, 22, 8, c, 16);
        if (afford)
            snprintf((char *)buf, sizeof(buf), "You can buy %lu", (unsigned long)(value ? money / value > 99 ? 99 : money / value : 99));
        else
            snprintf((char *)buf, sizeof(buf), "Not enough money");
        DrawLabel(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), tx + 99, 190, 1, C_WHITE, Mix(c, C_BLACK, 1, 2));
    }
}

static bool8 ItemListCardFrame(void)
{
    u16 item, value;
    u32 hash;

    if (!sIlShown || sView.screen != SCREEN_ITEMLIST || sView.ilPhase == CTR_ITEMLIST_BUSY)
        return FALSE;
    item = sView.bagCursor < sView.bagCount ? sIl.items[sView.bagCursor] : ITEM_NONE;
    value = item != ITEM_NONE ? IlValue(sView.ilKind, sView.bagCursor) : 0;
    hash = 0x6A09E667u ^ item ^ (u32)value << 12 ^ (u32)sView.ilKind << 28 ^ sView.ilMoney * 0x9E3779B1u;
    if (sCardKind != CARD_ITEMLIST || hash != sCardHash)
    {
        Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
        DrawItemListCard(sView.ilKind, item, value, sView.ilMoney);
        Target(sCanvas, W, H);
        CardShow(CTR_CARD_PLAIN);
        sCardKind = CARD_ITEMLIST;
        sCardHash = hash;
    }
    return TRUE;
}
