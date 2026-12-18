/*
 * The touch bag (included by 3ds_frlg_bottom.c, after the cards: it draws
 * its top card with their shapes).
 *
 * The BAG button opens it on the bottom screen: the pockets as tabs along
 * the top (ITEMS, KEY ITEMS, POKé BALLS), the pocket's items in a list with
 * their icons and how many, dragged or flicked to scroll, and the buttons
 * for the item picked down the side. The top screen shows the item at
 * large: its icon, its name, how many and what it does.
 *
 * REGISTER (a key item for SELECT) is done here. USE, GIVE and TOSS are the
 * game's own: the bag opens on the item and its entry is chosen as if by
 * hand (item_menu.c, CtrBagMenu_Prepare), so every item works as it would;
 * leaving that bag comes back here.
 *
 * The game's buttons are held while it is open: the +Control Pad moves the
 * pick (left and right, or L and R, change pockets), A uses, SELECT
 * registers and B or START closes.
 */

#define BAG_POCKETS 3
#define BAG_LIST_X 6
#define BAG_LIST_Y (HEADER_H + 6)
#define BAG_LIST_W 210
#define BAG_LIST_H 204
#define BAG_ROW_H 34
#define BAG_ROW_W (BAG_LIST_W - 12)
#define BAG_SIDE_X (BAG_LIST_X + BAG_LIST_W + 8)
#define BAG_SIDE_W (W - 4 - BAG_SIDE_X)
#define BAG_SIDE_H 36
#define BAG_SIDE_Y(b) (HEADER_H + 4 + (b) * (BAG_SIDE_H + 6))
#define BAG_TAB_W ((W - 8) / BAG_POCKETS)
#define BAG_DRAG 6
#define BAG_PAGE_ROWS (BAG_LIST_H / BAG_ROW_H)
#define BAG_ICON 24
#define BAG_KEY 0xF81F /* an icon's clear pixels */
#define C_BAG_LIST C565(0x2C, 0x26, 0x22)
/* item_menu.c's: what the game's bag does with the item picked here */
enum { CTR_BAG_USE, CTR_BAG_GIVE, CTR_BAG_TOSS };
#define REQUEST_BAG 0x30

enum { BAGB_USE, BAGB_GIVE, BAGB_TOSS, BAGB_SORT, BAGB_CLOSE, BAGB_COUNT };

static bool8 sBagFresh;
static u8 sBagPocket;
static u16 sBagCursor[BAG_POCKETS];
static s32 sBagScroll, sBagTarget, sBagVelocity;
static bool8 sBagAnimating;
static bool8 sBagTouching, sBagDragging;
static s16 sBagDownX, sBagDownY, sBagLastX, sBagLastY;
static s32 sBagScroll0;
static u8 sBagRepeat;
/* A hand-off to the game's bag, waiting for the field to take it, and the
 * touch bag waiting to come back once that bag has closed. */
static bool8 sBagPending, sBagResume;
static u8 sBagPendingPocket, sBagPendingAction;
static u16 sBagPendingIndex;
static u16 sBagListCanvas[BAG_LIST_W * BAG_LIST_H] __attribute__((aligned(32)));
static void BagForgetRows(void);

/* ── The pockets ── */

static u16 BagCount(u8 pocket)
{
    const struct BagPocket *p = &gBagPockets[pocket];
    u16 n = 0;

    while (n < p->capacity && p->itemSlots[n].itemId != ITEM_NONE)
        ++n;
    return n;
}

static u16 BagItem(u8 pocket, u16 i)
{
    return BagGetItemIdByPocketPosition(pocket + 1, i);
}

static u16 BagQuantity(u8 pocket, u16 i)
{
    return BagGetQuantityByPocketPosition(pocket + 1, i);
}

static u16 BagPicked(void)
{
    return BagCount(sBagPocket) ? BagItem(sBagPocket, sBagCursor[sBagPocket]) : ITEM_NONE;
}

static s32 BagMaxScroll(u16 count)
{
    s32 max = (s32)count * BAG_ROW_H + 4 - BAG_LIST_H;

    return max > 0 ? max : 0;
}

static s32 BagClamp(s32 scroll)
{
    s32 max = BagMaxScroll(BagCount(sBagPocket));

    return scroll < 0 ? 0 : scroll > max ? max : scroll;
}

static void BagShowCursor(void)
{
    s32 top = (s32)sBagCursor[sBagPocket] * BAG_ROW_H, target = sBagScroll;

    if (top < target + 2)
        target = top - 2;
    else if (top + BAG_ROW_H > target + BAG_LIST_H - 2)
        target = top + BAG_ROW_H - BAG_LIST_H + 2;
    sBagTarget = BagClamp(target);
    sBagAnimating = sBagTarget != sBagScroll;
    sBagVelocity = 0;
}

/* The cursor kept on an item (a pocket can shrink: an item used up). */
static void BagKeepCursor(void)
{
    u16 n = BagCount(sBagPocket);

    if (sBagCursor[sBagPocket] >= n)
        sBagCursor[sBagPocket] = n ? n - 1 : 0;
}

static void BagSetPocket(u8 pocket)
{
    if (pocket == sBagPocket)
        return;
    sBagPocket = pocket;
    BagKeepCursor();
    sBagScroll = sBagTarget = BagClamp((s32)sBagCursor[pocket] * BAG_ROW_H - BAG_LIST_H / 2);
    sBagAnimating = FALSE;
    sBagVelocity = 0;
    PlaySE(SE_SELECT);
}

static void BagMove(int by)
{
    u16 n = BagCount(sBagPocket);
    int c = sBagCursor[sBagPocket] + by;

    if (n == 0)
        return;
    if (c < 0) c = by == -1 ? n - 1 : 0;
    if (c >= n) c = by == 1 ? 0 : n - 1;
    if (c != sBagCursor[sBagPocket])
    {
        sBagCursor[sBagPocket] = c;
        PlaySE(SE_SELECT);
    }
    BagShowCursor();
}

/* ── Opening, closing and the buttons ── */

static void OpenBag(void)
{
    sShowBag = TRUE;
    sBagFresh = TRUE;
    sShowMap = FALSE;
    sShowDex = FALSE;
    sShowOptions = FALSE;
}

static void CloseBag(void)
{
    sShowBag = FALSE;
    sDexHoldKeys = TRUE; /* the buttons held until let go */
    sBagTouching = sBagDragging = FALSE;
}

/* ── SORT: the pocket by name, or (when it already is) by number ── */

static int BagCompareName(u16 a, u16 b)
{
    const u8 *x = ItemId_GetName(a), *y = ItemId_GetName(b);

    while (*x != EOS && *x == *y)
        ++x, ++y;
    return (*x == EOS ? 0 : *x) - (*y == EOS ? 0 : *y);
}

static int BagCompare(u16 a, u16 b, bool8 byName)
{
    int c = byName ? BagCompareName(a, b) : 0;

    return c != 0 ? c : (int)a - (int)b;
}

static bool8 BagSorted(u8 pocket, bool8 byName)
{
    u16 n = BagCount(pocket);

    for (u16 i = 1; i < n; ++i)
        if (BagCompare(BagItem(pocket, i - 1), BagItem(pocket, i), byName) > 0)
            return FALSE;
    return TRUE;
}

static void BagSort(u8 pocket)
{
    struct ItemSlot *slots = gBagPockets[pocket].itemSlots;
    u16 n = BagCount(pocket), picked = BagPicked();
    bool8 byName = !BagSorted(pocket, TRUE);

    /* the slots move whole: their quantities stay as the save keeps them */
    for (u16 i = 1; i < n; ++i)
    {
        struct ItemSlot slot = slots[i];
        u16 j = i;

        while (j > 0 && BagCompare(slots[j - 1].itemId, slot.itemId, byName) > 0)
        {
            slots[j] = slots[j - 1];
            --j;
        }
        slots[j] = slot;
    }
    /* the pick stays on the item it was on */
    for (u16 i = 0; i < n; ++i)
        if (slots[i].itemId == picked)
            sBagCursor[pocket] = i;
    BagShowCursor();
    BagForgetRows();
    PlaySE(SE_SELECT);
}

static bool8 BagButtonOn(u8 b)
{
    u16 item = BagPicked();

    if (b == BAGB_CLOSE)
        return TRUE;
    if (b == BAGB_SORT)
        return BagCount(sBagPocket) > 1;
    if (item == ITEM_NONE)
        return FALSE;
    switch (b)
    {
    case BAGB_USE:
        return sBagPocket != POCKET_POKE_BALLS - 1 && ItemId_GetFieldFunc(item) != NULL;
    case BAGB_GIVE: /* REGISTER in the key items */
        return sBagPocket == POCKET_KEY_ITEMS - 1 || gPlayerPartyCount != 0;
    case BAGB_TOSS:
        return sBagPocket != POCKET_KEY_ITEMS - 1;
    }
    return FALSE;
}

static void BagHandOff(u8 action)
{
    sBagPending = TRUE;
    sBagPendingPocket = sBagPocket;
    sBagPendingIndex = sBagCursor[sBagPocket];
    sBagPendingAction = action;
    Request(REQUEST_BAG);
}

bool8 CtrBag_TakePending(u8 *pocket, u16 *index, u8 *action)
{
    if (!sBagPending)
        return FALSE;
    sBagPending = FALSE;
    *pocket = sBagPendingPocket;
    *index = sBagPendingIndex;
    *action = sBagPendingAction;
    return TRUE;
}

static void BagButton(u8 b)
{
    if (!BagButtonOn(b) || sRequest != NO_ACTION)
        return;
    switch (b)
    {
    case BAGB_USE:
        BagHandOff(CTR_BAG_USE);
        break;
    case BAGB_GIVE:
        if (sBagPocket == POCKET_KEY_ITEMS - 1)
        {
            u16 item = BagPicked();

            gSaveBlock1Ptr->registeredItem = gSaveBlock1Ptr->registeredItem == item ? ITEM_NONE : item;
            PlaySE(SE_SELECT);
            BagForgetRows();
        }
        else
            BagHandOff(CTR_BAG_GIVE);
        break;
    case BAGB_TOSS:
        BagHandOff(CTR_BAG_TOSS);
        break;
    case BAGB_SORT:
        BagSort(sBagPocket);
        break;
    case BAGB_CLOSE:
        PlaySE(SE_SELECT);
        CloseBag();
        break;
    }
}

static void BagKeys(const CtrInput *input)
{
    u16 down = input->down, held = input->held;

    if (sRequest != NO_ACTION)
        return;
    if (down & (DPAD_UP | DPAD_DOWN))
        sBagRepeat = 18;
    else if ((held & (DPAD_UP | DPAD_DOWN)) && --sBagRepeat == 0)
    {
        sBagRepeat = 4;
        down |= held & (DPAD_UP | DPAD_DOWN);
    }
    if (down & DPAD_UP) BagMove(-1);
    if (down & DPAD_DOWN) BagMove(1);
    if (down & (DPAD_LEFT | L_BUTTON))
        BagSetPocket((sBagPocket + BAG_POCKETS - 1) % BAG_POCKETS);
    if (down & (DPAD_RIGHT | R_BUTTON))
        BagSetPocket((sBagPocket + 1) % BAG_POCKETS);
    if (down & A_BUTTON)
    {
        if (BagButtonOn(BAGB_USE))
            BagButton(BAGB_USE);
        else if (sBagPocket != POCKET_KEY_ITEMS - 1 && BagButtonOn(BAGB_GIVE))
            BagButton(BAGB_GIVE);
    }
    if ((down & SELECT_BUTTON) && sBagPocket == POCKET_KEY_ITEMS - 1)
        BagButton(BAGB_GIVE);
    if (down & (B_BUTTON | START_BUTTON))
        BagButton(BAGB_CLOSE);
}

static void BagMotion(void)
{
    if (sBagTouching)
        return;
    if (sBagVelocity)
    {
        sBagScroll += sBagVelocity / 16;
        sBagVelocity = sBagVelocity * 15 / 16;
        if (sBagScroll <= 0 || sBagScroll >= BagMaxScroll(BagCount(sBagPocket)) || (sBagVelocity < 16 && sBagVelocity > -16))
            sBagVelocity = 0;
        sBagScroll = BagClamp(sBagScroll);
    }
    else if (sBagAnimating)
    {
        s32 d = sBagTarget - sBagScroll;

        sBagScroll += d > 3 || d < -3 ? d / 3 : d;
        sBagAnimating = sBagScroll != sBagTarget;
    }
}

/* What the list shows, as a number: a change draws it again. */
static u32 BagHash(u8 pocket)
{
    u32 h = 2166136261u ^ gSaveBlock1Ptr->registeredItem;
    u16 n = BagCount(pocket);

    for (u16 i = 0; i < n; ++i)
        h = (h ^ (BagItem(pocket, i) | (u32)BagQuantity(pocket, i) << 16)) * 16777619u;
    return h ^ n;
}

/* ReadView, each frame in the game: the touch bag back once the game's bag
 * it handed an item to has closed and the field is free again. */
static void BagResume(bool8 free)
{
    u8 returned = CtrStartMenu_TakeReturned();

    BoxResumeCheck(returned, free);
    if (returned == REQUEST_BAG)
        sBagResume = TRUE;
    else if (returned != NO_ACTION || gMain.inBattle)
        sBagResume = FALSE;
    if (sBagResume && free)
    {
        sBagResume = FALSE;
        sShowBag = TRUE;
        sShowMap = sShowDex = sShowOptions = FALSE;
        BagKeepCursor();
        BagForgetRows();
        sBagScroll = sBagTarget = BagClamp((s32)sBagCursor[sBagPocket] * BAG_ROW_H - BAG_LIST_H / 2);
    }
}

static void ReadBag(View *v)
{
    if (sBagFresh)
    {
        sBagFresh = FALSE;
        if (sBagPocket >= BAG_POCKETS)
            sBagPocket = 0;
        BagKeepCursor();
        BagForgetRows();
        sBagScroll = sBagTarget = BagClamp((s32)sBagCursor[sBagPocket] * BAG_ROW_H - BAG_LIST_H / 2);
        sBagAnimating = FALSE;
        sBagVelocity = 0;
        sBagRepeat = 0;
    }
    BagKeepCursor();
    BagKeys(CtrInput_Get());
    BagMotion();
    sBagScroll = BagClamp(sBagScroll);
    v->screen = SCREEN_BAG;
    v->bagPocket = sBagPocket;
    v->bagCount = BagCount(sBagPocket);
    v->bagCursor = sBagCursor[sBagPocket];
    v->bagScroll = sBagScroll;
    v->bagHash = BagHash(sBagPocket);
    v->bagPressed = NO_ACTION;
    v->bagRowDown = -1;
    v->bagOn = 0;
    for (int b = 0; b < BAGB_COUNT; ++b)
        if (BagButtonOn(b))
            v->bagOn |= 1 << b;
    if (sRequest == REQUEST_BAG)
        v->bagPressed = sBagPendingAction == CTR_BAG_USE ? BAGB_USE : sBagPendingAction == CTR_BAG_GIVE ? BAGB_GIVE : BAGB_TOSS;
    v->iconFrame = 0;
    v->enabled = 0;
    v->partyOn = FALSE;
}

/* ── Item icons: decoded once, a few kept ── */

#define BAG_ICON_CACHE 24
static u16 sBagIcons[BAG_ICON_CACHE][BAG_ICON * BAG_ICON];
static u16 sBagIconItem[BAG_ICON_CACHE];
static u32 sBagIconUsed[BAG_ICON_CACHE], sBagIconTick;

static const u16 *BagIcon(u16 item)
{
    static u8 tiles[9 * 32];
    static u16 palette[16];
    int slot = 0;
    u16 *out;

    ++sBagIconTick;
    for (int i = 0; i < BAG_ICON_CACHE; ++i)
    {
        if (sBagIconUsed[i] && sBagIconItem[i] == item)
        {
            sBagIconUsed[i] = sBagIconTick;
            return sBagIcons[i];
        }
        if (sBagIconUsed[i] < sBagIconUsed[slot])
            slot = i;
    }
    LZDecompressWram(GetItemIconGfxPtr(item, ITEMICON_TILES), tiles);
    LZDecompressWram(GetItemIconGfxPtr(item, ITEMICON_PAL), palette);
    out = sBagIcons[slot];
    for (int y = 0; y < BAG_ICON; ++y)
        for (int x = 0; x < BAG_ICON; ++x)
        {
            u8 byte = tiles[((y >> 3) * 3 + (x >> 3)) * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
            u8 index = x & 1 ? byte >> 4 : byte & 15;
            u16 c = palette[index];
            u8 r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;

            out[y * BAG_ICON + x] = index == 0 ? BAG_KEY : (u16)(r << 11 | ((g << 1) | (g >> 4)) << 5 | b);
            if (out[y * BAG_ICON + x] == BAG_KEY && index != 0)
                out[y * BAG_ICON + x] ^= 0x20;
        }
    sBagIconItem[slot] = item;
    sBagIconUsed[slot] = sBagIconTick;
    return out;
}

static void DrawItemIcon(u16 item, int x, int y, int scale)
{
    const u16 *icon = BagIcon(item);

    for (int py = 0; py < BAG_ICON; ++py)
        for (int px = 0; px < BAG_ICON; ++px)
        {
            u16 c = icon[py * BAG_ICON + px];

            if (c == BAG_KEY)
                continue;
            if (scale == 1)
            {
                if ((unsigned)(x + px) < (unsigned)sDstW && (unsigned)(y + py) < (unsigned)sDstH)
                    Put(x + px, y + py, c);
            }
            else
                FillRect(x + px * scale, y + py * scale, scale, scale, c);
        }
}

/* ── Drawing ── */

static const u8 *const sBagPocketNames[BAG_POCKETS] = {gText_Items2, gText_KeyItems2, gText_PokeBalls2};

static void DrawBagHeader(const View *v)
{
    SoftBox(0, 0, W, HEADER_H, 0, C565(0x70, 0x50, 0x34), C565(0x5C, 0x40, 0x28), C565(0x48, 0x32, 0x20),
            C565(0x38, 0x26, 0x18), 16);
    FillRect(0, HEADER_H - 1, W, 1, C565(0xB0, 0x88, 0x58));
    FlatBox(0, HEADER_H, W, 2, 0, C_BLACK, 6);
    for (int p = 0; p < BAG_POCKETS; ++p)
    {
        int x = 4 + p * BAG_TAB_W;
        bool8 on = p == v->bagPocket;
        u16 c = on ? C_BAG : C565(0x4C, 0x38, 0x26);

        FlatBox(x + 1, 3, BAG_TAB_W - 2, HEADER_H - 5, 8, Mix(c, C_BLACK, 1, 2), 16);
        SoftBox(x + 2, 4, BAG_TAB_W - 4, HEADER_H - 7, 7, Mix(c, C_WHITE, on ? 2 : 1, 5), c, c, Mix(c, C_BLACK, 1, 4), 16);
        DrawLabel(&sSmall, sBagPocketNames[p], x + BAG_TAB_W / 2, 5, 1,
                  on ? C_WHITE : C565(0xC8, 0xB0, 0x90), Mix(c, C_BLACK, 1, 2));
    }
}

static void DrawBagRow(u16 item, u16 quantity, bool8 picked, bool8 down, bool8 registered, int y)
{
    int x = 4, w = BAG_ROW_W, h = BAG_ROW_H - 4;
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
    DrawStr(&sNormal, ItemId_GetName(item), x + 34, y + 3, C_TEXT, C_TEXT_SHADOW);
    if (registered)
    {
        FlatBox(x + 34, y + 17, 40, 11, 5, C_RUN, 16);
        DrawLabel(&sSmall, Ascii("SELECT", buf, sizeof(buf)), x + 54, y + 16, 1, C_WHITE, Mix(C_RUN, C_BLACK, 1, 2));
    }
    if (ItemId_GetImportance(item) == 0)
    {
        int right = x + w - 8;

        DrawNumber(&sNormal, quantity, right, y + 14, C_TEXT, C_TEXT_SHADOW);
        right -= NumberWidth(&sNormal, quantity) + 1;
        buf[0] = CHAR_x;
        buf[1] = EOS;
        DrawStrRight(&sSmall, buf, right, y + 16, C_TEXT_OFF, C_TEXT_SHADOW);
    }
}

#define BAG_CACHE 12
static u16 sBagRowCache[BAG_CACHE][BAG_LIST_W * BAG_ROW_H] __attribute__((aligned(32)));
static u32 sBagRowKey[BAG_CACHE], sBagRowUsed[BAG_CACHE], sBagRowTick;

static void BagForgetRows(void)
{
    memset(sBagRowKey, 0, sizeof(sBagRowKey));
}

static const u16 *BagRow(u16 item, u16 quantity, bool8 picked, bool8 down)
{
    bool8 registered = item == gSaveBlock1Ptr->registeredItem;
    u32 key = 0x80000000u | item | (u32)(quantity & 0x3FF) << 16 | (u32)picked << 26 | (u32)down << 27
            | (u32)registered << 28;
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
    DrawBagRow(item, quantity, picked, down, registered, 2);
    Target(sBagListCanvas, BAG_LIST_W, BAG_LIST_H);
    sBagRowKey[slot] = key;
    sBagRowUsed[slot] = sBagRowTick;
    return sBagRowCache[slot];
}

static void BagPutRow(const u16 *row, int top)
{
    int r0 = top < 0 ? -top : 0, r1 = top + BAG_ROW_H > BAG_LIST_H ? BAG_LIST_H - top : BAG_ROW_H;

    if (r0 >= r1)
        return;
    for (int c = 0; c < BAG_LIST_W - 8; ++c)
        memcpy(&sBagListCanvas[c * BAG_LIST_H + BAG_LIST_H - top - r1], &row[c * BAG_ROW_H + BAG_ROW_H - r1],
               (size_t)(r1 - r0) * sizeof(u16));
}

static void DrawBagList(const View *v)
{
    int first = v->bagScroll / BAG_ROW_H, track = BAG_LIST_H - 8;
    u8 pocket = v->bagPocket;

    Target(sBagListCanvas, BAG_LIST_W, BAG_LIST_H);
    FillRect(0, 0, BAG_LIST_W, BAG_LIST_H, C_BAG_LIST);
    if (v->bagCount == 0)
    {
        u8 buf[32];

        DrawLabel(&sNormal, Ascii("Nothing in here", buf, sizeof(buf)), BAG_LIST_W / 2, BAG_LIST_H / 2 - 7, 1,
                  C565(0xC0, 0xA8, 0x90), C_BAG_LIST);
    }
    for (int i = first; i < v->bagCount && i * BAG_ROW_H - v->bagScroll < BAG_LIST_H; ++i)
        BagPutRow(BagRow(BagItem(pocket, i), BagQuantity(pocket, i), i == v->bagCursor, i == v->bagRowDown),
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

static void DrawBagButton(const View *v, u8 b)
{
    static const u16 colours[BAGB_COUNT] = { C_POKEMON, C_RUN, C_FIGHT, C_BAG, C_CANCEL };
    const char *label = b == BAGB_USE ? "USE" : b == BAGB_TOSS ? "TOSS" : b == BAGB_CLOSE ? "CLOSE"
                      : b == BAGB_SORT ? (BagSorted(v->bagPocket, TRUE) ? "SORT No." : "SORT A-Z")
                      : v->bagPocket != POCKET_KEY_ITEMS - 1 ? "GIVE"
                      : v->bagCount && BagItem(v->bagPocket, v->bagCursor) == gSaveBlock1Ptr->registeredItem ? "UNSET"
                      : "SELECT";
    u8 buf[16];
    bool8 on = (v->bagOn >> b) & 1;

    LabelButtonLevel(BAG_SIDE_X, BAG_SIDE_Y(b), BAG_SIDE_W, BAG_SIDE_H, colours[b], on, on ? v->press[b] : 0,
                Ascii(label, buf, sizeof(buf)));
}

static void DrawBag(const View *v)
{
    DrawBagHeader(v);
    Shadow(BAG_LIST_X - 2, BAG_LIST_Y - 2, BAG_LIST_W + 4, BAG_LIST_H + 4, 6, 3, 7);
    FlatBox(BAG_LIST_X - 2, BAG_LIST_Y - 2, BAG_LIST_W + 4, BAG_LIST_H + 4, 6, C_CARD_RIM, 16);
    DrawBagList(v);
    for (int b = 0; b < BAGB_COUNT; ++b)
        DrawBagButton(v, b);
}

/* ── Touch ── */

static u8 BagButtonAt(int x, int y)
{
    for (int b = 0; b < BAGB_COUNT; ++b)
        if (Inside(x, y, BAG_SIDE_X, BAG_SIDE_Y(b), BAG_SIDE_W, BAG_SIDE_H))
            return b;
    return NO_ACTION;
}

static int BagRowAt(const View *v, int x, int y)
{
    int row;

    if (!Inside(x, y, BAG_LIST_X, BAG_LIST_Y, BAG_LIST_W - 8, BAG_LIST_H))
        return -1;
    row = (y - BAG_LIST_Y - 4 + v->bagScroll) / BAG_ROW_H;
    return row >= 0 && row < v->bagCount ? row : -1;
}

static void BagTapped(const View *v, int x, int y)
{
    u8 b = BagButtonAt(x, y);
    int row;

    if (HeaderAt(x, y))
    {
        int p = (x - 4) / BAG_TAB_W;

        if (p >= 0 && p < BAG_POCKETS)
            BagSetPocket(p);
        return;
    }
    if (b != NO_ACTION)
    {
        BagButton(b);
        return;
    }
    row = BagRowAt(v, x, y);
    if (row < 0)
        return;
    if (row != sBagCursor[sBagPocket])
    {
        sBagCursor[sBagPocket] = row;
        PlaySE(SE_SELECT);
        BagShowCursor();
    }
}

static void BagTouch(View *v, const CtrInput *input)
{
    if (input->touchActive)
    {
        int x = input->touchX, y = input->touchY;

        if (!sBagTouching)
        {
            sBagTouching = TRUE;
            sBagDragging = FALSE;
            sBagDownX = x;
            sBagDownY = sBagLastY = y;
            sBagScroll0 = sBagScroll;
            sBagVelocity = 0;
            sBagAnimating = FALSE;
        }
        if (!sBagDragging && BagRowAt(v, sBagDownX, sBagDownY) >= 0
            && (y - sBagDownY > BAG_DRAG || sBagDownY - y > BAG_DRAG))
            sBagDragging = TRUE;
        if (sBagDragging)
        {
            s32 was = sBagScroll;

            sBagScroll = BagClamp(sBagScroll0 - (y - sBagDownY));
            sBagVelocity = (sBagVelocity + (sBagScroll - was) * 16) / 2;
            v->bagScroll = sBagScroll;
        }
        else
        {
            u8 b = BagButtonAt(x, y);

            if (b != NO_ACTION && BagButtonOn(b))
                v->bagPressed = b;
            v->bagRowDown = BagRowAt(v, x, y);
        }
        sBagLastX = x;
        sBagLastY = y;
        return;
    }
    if (!sBagTouching)
        return;
    sBagTouching = FALSE;
    if (sBagDragging)
    {
        sBagDragging = FALSE;
        return;
    }
    sBagVelocity = 0;
    BagTapped(v, sBagLastX, sBagLastY);
}

/* ── Partial redraws: the list as it scrolls, a button alone ── */

#define BAGB_RECT(b) BAG_SIDE_X, BAG_SIDE_Y(b), BAG_SIDE_W + 1, BAG_SIDE_H + 3

static bool8 RedrawBag(const View *a, const View *b)
{
    View same = *b;

    same.bagCursor = a->bagCursor;
    same.bagScroll = a->bagScroll;
    same.bagPressed = a->bagPressed;
    same.bagRowDown = a->bagRowDown;
    memcpy(same.press, a->press, sizeof(same.press));
    if (memcmp(&same, a, sizeof(same)) != 0)
        return FALSE;
    if (a->bagCursor != b->bagCursor || a->bagScroll != b->bagScroll || a->bagRowDown != b->bagRowDown)
    {
        DrawBagList(b);
        Dirty(BAG_LIST_X, BAG_LIST_Y, BAG_LIST_W, BAG_LIST_H);
    }
    for (int i = 0; i < BAGB_COUNT; ++i)
        if (a->press[i] != b->press[i] || a->bagCursor != b->bagCursor)
        {
            Restore(BAGB_RECT(i));
            DrawBagButton(b, i);
        }
    return TRUE;
}

/* ── The top card: the item picked, at large ── */

static void DrawBagCard(u8 pocket, u16 item, u16 quantity)
{
    const int cx = 96, cy = 104, tx = 196;
    const u16 top = C565(0x88, 0x60, 0x38), bottom = C565(0x3C, 0x28, 0x18), outline = C565(0x30, 0x1C, 0x0C);
    u8 buf[32];

    SoftBox(0, 0, TOPCARD_W, TOPCARD_H, 0, top, Mix(top, bottom, 1, 2), Mix(top, bottom, 1, 2), bottom, 16);
    CardStripes(C_WHITE, 2);
    DrawLabel(&sSmall, sBagPocketNames[pocket < BAG_POCKETS ? pocket : 0], cx, 10, 1, C565(0xF0, 0xD8, 0xB0), outline);
    if (item == ITEM_NONE)
    {
        CardDisc(cx, cy, 70, 70, C_WHITE, 3);
        DrawLabel(&sNormal, Ascii("Empty", buf, sizeof(buf)), cx, cy - 14, 2, C_WHITE, outline);
        DrawLabel(&sNormal, Ascii("Nothing in this pocket yet.", buf, sizeof(buf)), 296, 110, 1, C_WHITE, outline);
        return;
    }
    CardDisc(cx, cy, 78, 78, C_WHITE, 3);
    CardDisc(cx, cy, 66, 66, C565(0xF8, 0xE0, 0xB8), 9);
    CardDisc(cx, cy + 52, 40, 7, C_BLACK, 6);
    DrawItemIcon(item, cx - BAG_ICON * 2, cy - BAG_ICON * 2, 4);
    DrawLabel(&sNormal, ItemId_GetName(item), cx, 190, 2, C_WHITE, outline);
    /* the text box on the right: how many, then what it does */
    FlatBox(tx - 4, 24, 208, 196, 10, C_BLACK, 7);
    if (ItemId_GetImportance(item) == 0)
    {
        int x = DrawStr(&sNormal, Ascii("In the bag", buf, sizeof(buf)), tx + 6, 32, C565(0xF0, 0xD8, 0xB0), C_WHITE_SHADOW);

        buf[0] = CHAR_x;
        buf[1] = EOS;
        x = DrawStr(&sNormal, buf, x + 8, 32, C_WHITE, C_WHITE_SHADOW);
        DrawNumber(&sNormal, quantity, x + 2 + NumberWidth(&sNormal, quantity), 32, C_WHITE, C_WHITE_SHADOW);
    }
    else
        DrawStr(&sNormal, Ascii("Key item", buf, sizeof(buf)), tx + 6, 32, C565(0xF0, 0xD8, 0xB0), C_WHITE_SHADOW);
    FillRect(tx + 6, 52, 186, 1, C565(0x70, 0x58, 0x40));
    DrawDexLines(ItemId_GetDescription(item), tx + 6, 60, 18, 5, C_WHITE, C_WHITE_SHADOW);
    if (item == gSaveBlock1Ptr->registeredItem)
    {
        FlatBox(tx + 6, 186, 186, 22, 8, C_RUN, 16);
        DrawLabel(&sNormal, Ascii("On the SELECT button", buf, sizeof(buf)), tx + 99, 190, 1, C_WHITE,
                  Mix(C_RUN, C_BLACK, 1, 2));
    }
}

static bool8 BagCardFrame(void)
{
    u16 item, quantity;
    u32 hash;

    if (!sShowBag || sView.screen != SCREEN_BAG)
        return FALSE;
    item = sView.bagCount ? BagItem(sView.bagPocket, sView.bagCursor) : ITEM_NONE;
    quantity = sView.bagCount ? BagQuantity(sView.bagPocket, sView.bagCursor) : 0;
    hash = 0x9E3779B9u ^ item ^ (u32)quantity << 16 ^ (u32)sView.bagPocket << 28
         ^ (item == gSaveBlock1Ptr->registeredItem ? 0x40000000u : 0);
    if (sCardKind != CARD_BAG || hash != sCardHash)
    {
        Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
        DrawBagCard(sView.bagPocket, item, quantity);
        Target(sCanvas, W, H);
        CardShow(CTR_CARD_PLAIN);
        sCardKind = CARD_BAG;
        sCardHash = hash;
    }
    return TRUE;
}
