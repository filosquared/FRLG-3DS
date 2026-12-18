/*
 * The game's own bag on the touch screen (included by 3ds_frlg_bottom.c,
 * after the touch bag: it draws with its list, rows and card).
 *
 * Wherever the game opens its bag (START's BAG, a battle, giving an item
 * from the party or the PC boxes, selling at a shop, storing at the item
 * PC) the bottom screen shows it as the touch bag looks: the pockets as
 * tabs, the pocket's items in a list to drag and tap, and buttons down the
 * side; the top screen shows the item picked at large (and at a shop what
 * it sells for). item_menu.c (CtrGameBag_Get, CtrGameBag_Send) takes each
 * choice as if made by hand, so what follows is the game's own:
 *
 *  - the list: a tap picks an item and a second tap (or the side's first
 *    button: CHOOSE, GIVE, SELL or STORE) chooses it; CLOSE closes the bag;
 *  - the item's menu (USE, GIVE, TOSS, REGISTER...): its entries as the
 *    side buttons;
 *  - anything else it asks (how many, YES/NO, a message): +1, -1, +10, OK
 *    and BACK, which press the game's Up, Down, Right, A and B.
 *
 * While the list or the menu waits the game's buttons are held: the
 * +Control Pad moves the pick (left and right, or L and R, change pockets),
 * A chooses and B closes or cancels.
 */

enum { GBB_0, GBB_1, GBB_2, GBB_3, GBB_4, GBB_COUNT };
#define GB_MENU_MAX GBB_COUNT

static bool8 sGbShown; /* sGbHold: 3ds_frlg_bottom.c */
static u8 sGbPhase, sGbPocket, sGbMenuPick, sGbRepeat;
static u16 sGbCursor;
static s32 sGbScroll, sGbTarget, sGbVelocity, sGbScroll0;
static bool8 sGbAnimating, sGbTouching, sGbDragging;
static s16 sGbDownX, sGbDownY, sGbLastX, sGbLastY;

/* The keys BUSY's buttons press, in order. */
static const u16 sGbBusyKeys[GBB_COUNT] = { DPAD_UP, DPAD_DOWN, DPAD_RIGHT, A_BUTTON, B_BUTTON };
static const char *const sGbBusyLabels[GBB_COUNT] = { "+1", "-1", "+10", "OK", "BACK" };

static s32 GbClamp(s32 scroll, u16 count)
{
    s32 max = BagMaxScroll(count);

    return scroll < 0 ? 0 : scroll > max ? max : scroll;
}

static void GbShowCursor(u16 count)
{
    s32 top = (s32)sGbCursor * BAG_ROW_H, target = sGbScroll;

    if (top < target + 2)
        target = top - 2;
    else if (top + BAG_ROW_H > target + BAG_LIST_H - 2)
        target = top + BAG_ROW_H - BAG_LIST_H + 2;
    sGbTarget = GbClamp(target, count);
    sGbAnimating = sGbTarget != sGbScroll;
    sGbVelocity = 0;
}

static void GbPick(int i, u16 count)
{
    if (count == 0)
        return;
    if (i < 0) i = 0;
    if (i >= count) i = count - 1;
    if (i == sGbCursor)
        return;
    sGbCursor = i;
    PlaySE(SE_SELECT);
    GbShowCursor(count);
}

static void GbMotion(u16 count)
{
    if (sGbTouching)
        return;
    if (sGbVelocity)
    {
        sGbScroll += sGbVelocity / 16;
        sGbVelocity = sGbVelocity * 15 / 16;
        if (sGbScroll <= 0 || sGbScroll >= BagMaxScroll(count) || (sGbVelocity < 16 && sGbVelocity > -16))
            sGbVelocity = 0;
        sGbScroll = GbClamp(sGbScroll, count);
    }
    else if (sGbAnimating)
    {
        s32 d = sGbTarget - sGbScroll;

        sGbScroll += d > 3 || d < -3 ? d / 3 : d;
        sGbAnimating = sGbScroll != sGbTarget;
    }
}

static void GbChoose(u8 phase, u8 pick)
{
    CtrGameBag_Send(phase, pick);
}

static void GbPocket(int p, bool8 canSwitch)
{
    if (canSwitch && p >= 0 && p < BAG_POCKETS && p != sGbPocket)
        GbChoose(CTR_GAMEBAG_LIST, CTR_GAMEBAG_POCKET | p);
}

static u8 GbButtonAt(int x, int y)
{
    for (int b = 0; b < GBB_COUNT; ++b)
        if (Inside(x, y, BAG_SIDE_X, BAG_SIDE_Y(b), BAG_SIDE_W, BAG_SIDE_H))
            return b;
    return NO_ACTION;
}

/* Which side buttons work in each phase. */
static bool8 GbButtonOn(const View *v, u8 b)
{
    switch (v->gbPhase)
    {
    case CTR_GAMEBAG_LIST: return (b == GBB_0 && v->bagCount) || b == GBB_4;
    case CTR_GAMEBAG_MENU: return b < v->gbMenuCount;
    }
    return TRUE;
}

static void GbButton(const View *v, u8 b)
{
    if (!GbButtonOn(v, b))
        return;
    switch (v->gbPhase)
    {
    case CTR_GAMEBAG_LIST:
        GbChoose(CTR_GAMEBAG_LIST, b == GBB_4 ? CTR_GAMEBAG_CANCEL : sGbCursor);
        break;
    case CTR_GAMEBAG_MENU:
        GbChoose(CTR_GAMEBAG_MENU, b);
        break;
    default:
        PlaySE(SE_SELECT);
        sPressKeys |= sGbBusyKeys[b];
        break;
    }
}

static void GbKeys(const View *v, bool8 canSwitch)
{
    const CtrInput *input = CtrInput_Get();
    u16 down = input->down, held = input->held;
    int by = 0;

    if (held & (DPAD_UP | DPAD_DOWN))
    {
        if (down & (DPAD_UP | DPAD_DOWN))
            sGbRepeat = 20;
        else if (sGbRepeat && --sGbRepeat == 0)
        {
            sGbRepeat = 5;
            down |= held & (DPAD_UP | DPAD_DOWN);
        }
    }
    if (down & DPAD_UP) by = -1;
    if (down & DPAD_DOWN) by = 1;
    if (v->gbPhase == CTR_GAMEBAG_MENU)
    {
        if (by && v->gbMenuCount)
        {
            sGbMenuPick = (sGbMenuPick + v->gbMenuCount + by) % v->gbMenuCount;
            PlaySE(SE_SELECT);
        }
        if (down & A_BUTTON)
            GbChoose(CTR_GAMEBAG_MENU, sGbMenuPick);
        else if (down & B_BUTTON)
            GbChoose(CTR_GAMEBAG_MENU, CTR_GAMEBAG_CANCEL);
        return;
    }
    if (by)
        GbPick(sGbCursor + by, v->bagCount);
    if (down & (DPAD_LEFT | L_BUTTON))
        GbPocket(sGbPocket - 1, canSwitch);
    else if (down & (DPAD_RIGHT | R_BUTTON))
        GbPocket(sGbPocket + 1, canSwitch);
    else if ((down & A_BUTTON) && v->bagCount)
        GbChoose(CTR_GAMEBAG_LIST, sGbCursor);
    else if (down & B_BUTTON)
        GbChoose(CTR_GAMEBAG_LIST, CTR_GAMEBAG_CANCEL);
}

static void GbTapped(const View *v, int x, int y, bool8 canSwitch)
{
    u8 b = GbButtonAt(x, y);
    int row;

    if (v->gbPhase == CTR_GAMEBAG_LIST && HeaderAt(x, y))
    {
        GbPocket((x - 4) / BAG_TAB_W, canSwitch);
        return;
    }
    if (b != NO_ACTION)
    {
        GbButton(v, b);
        return;
    }
    if (v->gbPhase != CTR_GAMEBAG_LIST)
        return;
    row = BagRowAt(v, x, y);
    if (row < 0)
        return;
    if (row == sGbCursor)
        GbChoose(CTR_GAMEBAG_LIST, row); /* a second tap chooses it */
    else
    {
        sGbCursor = row;
        PlaySE(SE_SELECT);
        GbShowCursor(v->bagCount);
    }
}

static void GbTouch(View *v, bool8 canSwitch)
{
    const CtrInput *input = CtrInput_Get();

    if (input->touchActive)
    {
        int x = input->touchX, y = input->touchY;

        if (!sGbTouching)
        {
            sGbTouching = TRUE;
            sGbDragging = FALSE;
            sGbDownX = x;
            sGbDownY = y;
            sGbScroll0 = sGbScroll;
            sGbVelocity = 0;
            sGbAnimating = FALSE;
        }
        if (!sGbDragging && v->gbPhase == CTR_GAMEBAG_LIST && BagRowAt(v, sGbDownX, sGbDownY) >= 0
            && (y - sGbDownY > BAG_DRAG || sGbDownY - y > BAG_DRAG))
            sGbDragging = TRUE;
        if (sGbDragging)
        {
            s32 was = sGbScroll;

            sGbScroll = GbClamp(sGbScroll0 - (y - sGbDownY), v->bagCount);
            sGbVelocity = (sGbVelocity + (sGbScroll - was) * 16) / 2;
            v->bagScroll = sGbScroll;
        }
        else
        {
            u8 b = GbButtonAt(x, y);

            if (b != NO_ACTION && b == GbButtonAt(sGbDownX, sGbDownY) && GbButtonOn(v, b))
                v->bagPressed = b;
            if (v->gbPhase == CTR_GAMEBAG_LIST)
                v->bagRowDown = BagRowAt(v, x, y);
        }
        sGbLastX = x;
        sGbLastY = y;
        return;
    }
    if (!sGbTouching)
        return;
    sGbTouching = FALSE;
    if (sGbDragging)
    {
        sGbDragging = FALSE;
        return;
    }
    sGbVelocity = 0;
    {
        u8 b0 = GbButtonAt(sGbDownX, sGbDownY), b1 = GbButtonAt(sGbLastX, sGbLastY);

        if (b0 != b1)
            return;
    }
    GbTapped(v, sGbLastX, sGbLastY, canSwitch);
}

/* ReadView, after the relearner: TRUE while the game's bag is up. */
static bool8 ReadGameBag(View *v)
{
    u8 location, pocket, phase;
    u16 cursor, count;
    bool8 ready, canSwitch, hold;

    if (!CtrGameBag_Get(&location, &pocket, &cursor, &phase, &ready, &canSwitch))
    {
        if (sGbHold)
            sDexHoldKeys = TRUE; /* the buttons held until let go */
        sGbShown = sGbHold = FALSE;
        return FALSE;
    }
    count = BagCount(pocket);
    if (!sGbShown || pocket != sGbPocket || (phase != sGbPhase && phase == CTR_GAMEBAG_LIST))
    {
        /* the list as the game has it: its pocket and its cursor */
        bool8 fresh = !sGbShown || pocket != sGbPocket;

        sGbPocket = pocket;
        sGbCursor = cursor < count ? cursor : count ? count - 1 : 0;
        if (fresh)
        {
            sGbScroll = sGbTarget = GbClamp((s32)sGbCursor * BAG_ROW_H - BAG_LIST_H / 2, count);
            sGbVelocity = 0;
            sGbAnimating = FALSE;
        }
        else
            GbShowCursor(count);
    }
    if (!sGbShown || phase != sGbPhase)
    {
        sGbShown = TRUE;
        sGbPhase = phase;
        sGbMenuPick = 0;
        sGbTouching = sGbDragging = FALSE;
        sGbRepeat = 0;
    }
    hold = phase != CTR_GAMEBAG_BUSY;
    if (sGbHold && !hold)
        sDexHoldKeys = TRUE;
    sGbHold = hold;
    if (sGbCursor >= count)
        sGbCursor = count ? count - 1 : 0;
    v->screen = SCREEN_GAMEBAG;
    v->inGame = TRUE;
    v->gbPhase = phase;
    v->gbLocation = location;
    v->gbCanSwitch = canSwitch;
    v->gbMenuCount = phase == CTR_GAMEBAG_MENU ? CtrGameBag_Menu(v->gbMenu, GB_MENU_MAX) : 0;
    v->gbMenuPick = sGbMenuPick;
    v->bagPocket = pocket;
    v->bagCount = count;
    v->bagCursor = sGbCursor;
    v->bagScroll = sGbScroll;
    v->bagHash = BagHash(pocket);
    v->bagPressed = NO_ACTION;
    v->bagRowDown = -1;
    v->iconFrame = 0;
    v->enabled = 0;
    v->partyOn = FALSE;
    if (ready || phase == CTR_GAMEBAG_BUSY)
    {
        if (phase != CTR_GAMEBAG_BUSY)
            GbKeys(v, canSwitch);
        GbTouch(v, canSwitch);
    }
    GbMotion(count);
    v->bagCursor = sGbCursor;
    v->bagScroll = sGbScroll;
    v->gbMenuPick = sGbMenuPick;
    return TRUE;
}

/* ── Drawing ── */

static const char *GbChooseLabel(u8 location)
{
    switch (location)
    {
    case ITEMMENULOCATION_PARTY:
    case ITEMMENULOCATION_PCBOX:  return "GIVE";
    case ITEMMENULOCATION_SHOP:   return "SELL";
    case ITEMMENULOCATION_ITEMPC: return "STORE";
    }
    return "CHOOSE";
}

static u16 GbActionColour(u8 action)
{
    switch (action)
    {
    case ITEMMENUACTION_USE: case ITEMMENUACTION_BATTLE_USE: case ITEMMENUACTION_CHECK:
    case ITEMMENUACTION_OPEN: case ITEMMENUACTION_OPEN_BERRIES: case ITEMMENUACTION_WALK:
        return C_POKEMON;
    case ITEMMENUACTION_GIVE: return C_FIGHT;
    case ITEMMENUACTION_TOSS: return C_BAG;
    case ITEMMENUACTION_REGISTER: case ITEMMENUACTION_DESELECT: return C_RUN;
    }
    return C_CANCEL;
}

static void DrawGameBagButton(const View *v, u8 b)
{
    int x = BAG_SIDE_X, y = BAG_SIDE_Y(b), w = BAG_SIDE_W, h = BAG_SIDE_H;
    bool8 on = GbButtonOn(v, b);
    u8 buf[16];

    switch (v->gbPhase)
    {
    case CTR_GAMEBAG_LIST:
        if (b == GBB_0)
            LabelButtonLevel(x, y, w, h, C_POKEMON, on, on ? v->press[b] : 0,
                             Ascii(GbChooseLabel(v->gbLocation), buf, sizeof(buf)));
        else if (b == GBB_4)
            LabelButtonLevel(x, y, w, h, C_CANCEL, TRUE, v->press[b], Ascii("CLOSE", buf, sizeof(buf)));
        break;
    case CTR_GAMEBAG_MENU:
        if (b < v->gbMenuCount)
        {
            u8 action = v->gbMenu[b];

            if (b == v->gbMenuPick)
                FlatBox(x - 2, y - 2, w + 4, h + 4, 9, C565(0xF8, 0xD8, 0x60), 16);
            LabelButtonLevel(x, y, w, h, GbActionColour(action), TRUE, v->press[b], CtrGameBag_ActionName(action));
        }
        break;
    default:
        LabelButtonLevel(x, y, w, h, b == 3 ? C_POKEMON : b == 4 ? C_CANCEL : C_BAG, TRUE, v->press[b],
                         Ascii(sGbBusyLabels[b], buf, sizeof(buf)));
        break;
    }
}

static void DrawGameBag(const View *v)
{
    DrawBagHeader(v);
    Shadow(BAG_LIST_X - 2, BAG_LIST_Y - 2, BAG_LIST_W + 4, BAG_LIST_H + 4, 6, 3, 7);
    FlatBox(BAG_LIST_X - 2, BAG_LIST_Y - 2, BAG_LIST_W + 4, BAG_LIST_H + 4, 6, C_CARD_RIM, 16);
    DrawBagList(v);
    if (v->gbPhase != CTR_GAMEBAG_LIST)
    {
        /* the list only shown while the game asks */
        FlatBox(BAG_LIST_X - 2, BAG_LIST_Y - 2, BAG_LIST_W + 4, BAG_LIST_H + 4, 6, C_BLACK, 10);
        if (!v->gbCanSwitch || v->gbPhase == CTR_GAMEBAG_BUSY)
            FlatBox(0, 0, W, HEADER_H, 0, C_BLACK, 7);
    }
    else if (!v->gbCanSwitch)
        FlatBox(0, 0, W, HEADER_H, 0, C_BLACK, 7);
    for (int b = 0; b < GBB_COUNT; ++b)
        DrawGameBagButton(v, b);
}

static bool8 RedrawGameBag(const View *a, const View *b)
{
    View same = *b;

    same.bagCursor = a->bagCursor;
    same.bagScroll = a->bagScroll;
    same.bagPressed = a->bagPressed;
    same.bagRowDown = a->bagRowDown;
    same.gbMenuPick = a->gbMenuPick;
    memcpy(same.press, a->press, sizeof(same.press));
    if (memcmp(&same, a, sizeof(same)) != 0)
        return FALSE;
    if (a->bagCursor != b->bagCursor || a->bagScroll != b->bagScroll || a->bagRowDown != b->bagRowDown)
    {
        if (b->gbPhase != CTR_GAMEBAG_LIST)
            return FALSE;
        DrawBagList(b);
        Dirty(BAG_LIST_X, BAG_LIST_Y, BAG_LIST_W, BAG_LIST_H);
    }
    for (int i = 0; i < GBB_COUNT; ++i)
        if (a->press[i] != b->press[i] || a->bagCursor != b->bagCursor || a->gbMenuPick != b->gbMenuPick)
        {
            Restore(BAG_SIDE_X - 2, BAG_SIDE_Y(i) - 2, BAG_SIDE_W + 5, BAG_SIDE_H + 6);
            DrawGameBagButton(b, i);
        }
    return TRUE;
}

/* ── The top card: the item picked; at a shop, what it sells for ── */

static bool8 GameBagCardFrame(void)
{
    u16 item, quantity;
    u32 hash;
    u8 buf[32];

    if (!sGbShown || sView.screen != SCREEN_GAMEBAG || sView.gbPhase == CTR_GAMEBAG_BUSY)
        return FALSE;
    item = sView.bagCount ? BagItem(sView.bagPocket, sView.bagCursor) : ITEM_NONE;
    quantity = sView.bagCount ? BagQuantity(sView.bagPocket, sView.bagCursor) : 0;
    hash = 0x51ED270Bu ^ item ^ (u32)quantity << 16 ^ (u32)sView.bagPocket << 28 ^ (u32)sView.gbLocation << 24
         ^ (item == gSaveBlock1Ptr->registeredItem ? 0x40000000u : 0);
    if (sCardKind != CARD_GAMEBAG || hash != sCardHash)
    {
        Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
        DrawBagCard(sView.bagPocket, item, quantity);
        if (sView.gbLocation == ITEMMENULOCATION_SHOP && item != ITEM_NONE)
        {
            u16 price = ItemId_GetPrice(item) / 2;
            bool8 sells = price != 0 && ItemId_GetImportance(item) == 0;
            u16 c = sells ? C_POKEMON : C_FIGHT;

            FlatBox(202, 186, 186, 22, 8, c, 16);
            if (sells)
                snprintf((char *)buf, sizeof(buf), "Sells for $%u", price);
            else
                snprintf((char *)buf, sizeof(buf), "Can't be sold");
            DrawLabel(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), 295, 190, 1, C_WHITE, Mix(c, C_BLACK, 1, 2));
        }
        Target(sCanvas, W, H);
        CardShow(CTR_CARD_PLAIN);
        sCardKind = CARD_GAMEBAG;
        sCardHash = hash;
    }
    return TRUE;
}
