/*
 * The touch PC boxes (included by 3ds_frlg_bottom.c, after the party and the
 * bag: it draws its top card with the party's).
 *
 * BOXES (the party's extras) opens them on the bottom screen, where you
 * stand: the box shown as a grid of its 30 places, its name between two
 * arrows across the top, the party beside it, and the buttons under them
 * (MOVE, STATS, GAME PC and CLOSE). The top screen shows the Pokémon picked
 * at large, as the party's card does, or the box itself when the place
 * picked is empty.
 *
 * A Pokémon moves by dragging it onto another place (the two swap when it is
 * taken), across to the party and back, or onto an arrow to carry it to the
 * next box. A tap picks a place; a second tap on it, MOVE or A takes the
 * Pokémon up, and the next place tapped puts it down. The game's own rules
 * hold: the party keeps one Pokémon that can fight, a Pokémon holding MAIL
 * stays out of the boxes, and one put in a box has its PP restored (one
 * taken out, its HP).
 *
 * GAME PC opens the game's own boxes (items, marks, release, the wallpaper
 * and the names), coming back here after.
 *
 * Bill's PC opens them too (pokemon_storage_system_menu.c): WITHDRAW,
 * DEPOSIT and MOVE POKéMON open the touch boxes over its menu, which waits
 * for them (CtrBox_PcState), the pick on the party for DEPOSIT. CLOSE goes
 * back to the menu; GAME PC there goes into the game's boxes as the option
 * chosen would have. The game's buttons are held while
 * it is open: the +Control Pad moves the pick, L and R change boxes, A takes
 * up or puts down, B puts back or closes and START closes.
 */

#define BOX_CELL 34
#define BOX_GRID_X 6
#define BOX_GRID_Y (HEADER_H + 6)
#define BOX_GRID_W (IN_BOX_COLUMNS * BOX_CELL)
#define BOX_GRID_H (IN_BOX_ROWS * BOX_CELL)
#define BOX_PARTY_X (BOX_GRID_X + BOX_GRID_W + 8)
#define BOX_PARTY_W (W - 4 - BOX_PARTY_X)
#define BOX_PARTY_TOP 16
#define BOX_PCELL_W ((BOX_PARTY_W - 4) / 2)
#define BOX_PCELL_H ((BOX_GRID_H - BOX_PARTY_TOP - 2) / 3)
#define BOX_PCELL_X(p) (BOX_PARTY_X + 2 + ((p) & 1) * BOX_PCELL_W)
#define BOX_PCELL_Y(p) (BOX_GRID_Y + BOX_PARTY_TOP + ((p) >> 1) * BOX_PCELL_H)
#define BOX_BTN_Y (BOX_GRID_Y + BOX_GRID_H + 5)
#define BOX_BTN_H (H - 3 - BOX_BTN_Y)
#define BOX_BTN_W ((W - 8 - 3 * 4) / 4)
#define BOX_BTN_X(b) (4 + (b) * (BOX_BTN_W + 4))
#define BOX_ARROW_W 40
#define BOX_ARROW_X(b) ((b) == BOXB_LEFT ? 3 : W - 3 - BOX_ARROW_W)
/* places: the box's 0-29, then the party's */
#define BOX_PARTY_SLOT IN_BOX_COUNT
#define BOX_SLOTS (IN_BOX_COUNT + PARTY_SIZE)
#define BOX_IN_PARTY TOTAL_BOXES_COUNT /* a place's "box": the party */
#define BOX_NONE 0xFF
#define BOX_DRAG 6
#define BOX_HOVER_FRAMES 40 /* held on an arrow: the next box, then each BOX_HOVER_AGAIN */
#define BOX_HOVER_AGAIN 70
#define BOX_TOAST_FRAMES 100

enum { BOXB_MOVE, BOXB_STATS, BOXB_PC, BOXB_CLOSE, BOXB_LEFT, BOXB_RIGHT, BOXB_COUNT };
enum { BOX_TOAST_NONE, BOX_TOAST_LAST, BOX_TOAST_MAIL };

static bool8 sShowBox, sBoxFresh, sBoxResume;
static u8 sBoxNum, sBoxCursor;
static u8 sBoxHeldBox = BOX_NONE, sBoxHeldPos; /* the Pokémon taken up, where it still is */
static bool8 sBoxTouching, sBoxDragging;
static s16 sBoxDownX, sBoxDownY, sBoxLastX, sBoxLastY;
static u8 sBoxDownSlot, sBoxRepeat, sBoxToast;
static s16 sBoxHover;
/* Opened by Bill's PC (sBoxFromPc): how they closed (CTR_BOX_PC_*), for
 * its menu. */
static u8 sBoxPcResult;
static u16 sBoxToastFrames;

/* ── The places ── */

static u8 SlotBox(u8 slot)
{
    return slot < BOX_PARTY_SLOT ? sBoxNum : BOX_IN_PARTY;
}

static u8 SlotPos(u8 slot)
{
    return slot < BOX_PARTY_SLOT ? slot : slot - BOX_PARTY_SLOT;
}

static struct BoxPokemon *BoxMonAt(u8 box, u8 pos)
{
    return &gPokemonStoragePtr->boxes[box][pos];
}

static bool8 BoxHas(u8 box, u8 pos)
{
    if (box == BOX_IN_PARTY)
        return pos < gPlayerPartyCount && GetMonData(&gPlayerParty[pos], MON_DATA_SPECIES) != SPECIES_NONE;
    return GetBoxMonData(BoxMonAt(box, pos), MON_DATA_SPECIES) != SPECIES_NONE;
}

/* The Pokémon at a place, as the party keeps one (a boxed one with its HP
 * full, as it would come out); FALSE for none. */
static bool8 BoxRead(u8 box, u8 pos, struct Pokemon *out)
{
    if (!BoxHas(box, pos))
        return FALSE;
    if (box == BOX_IN_PARTY)
        *out = gPlayerParty[pos];
    else
        BoxMonToMon(BoxMonAt(box, pos), out);
    return TRUE;
}

static void BoxWrite(u8 box, u8 pos, struct Pokemon *mon)
{
    if (box == BOX_IN_PARTY)
    {
        if (mon != NULL)
            gPlayerParty[pos] = *mon;
        else
            ZeroMonData(&gPlayerParty[pos]);
    }
    else if (mon != NULL)
    {
        struct BoxPokemon boxed = mon->box;

        BoxMonRestorePP(&boxed);
        *BoxMonAt(box, pos) = boxed;
    }
    else
        ZeroBoxMonData(BoxMonAt(box, pos));
}

static void BoxIconOf(u8 box, u8 pos, MonView *m)
{
    memset(m, 0, sizeof(*m));
    if (!BoxHas(box, pos))
        return;
    if (box == BOX_IN_PARTY)
    {
        struct Pokemon *mon = &gPlayerParty[pos];

        m->species = GetMonData(mon, MON_DATA_SPECIES);
        m->personality = GetMonData(mon, MON_DATA_PERSONALITY);
        m->isEgg = GetMonData(mon, MON_DATA_IS_EGG);
        m->level = GetMonData(mon, MON_DATA_LEVEL);
        m->hp = GetMonData(mon, MON_DATA_HP);
        m->maxHP = GetMonData(mon, MON_DATA_MAX_HP);
        m->status = GetMonData(mon, MON_DATA_STATUS);
    }
    else
    {
        struct BoxPokemon *mon = BoxMonAt(box, pos);

        m->species = GetBoxMonData(mon, MON_DATA_SPECIES);
        m->personality = GetBoxMonData(mon, MON_DATA_PERSONALITY);
        m->isEgg = GetBoxMonData(mon, MON_DATA_IS_EGG);
        m->level = GetLevelFromBoxMonExp(mon);
        m->hp = m->maxHP = 1;
    }
}

static u8 BoxCount(u8 box)
{
    u8 n = 0;

    for (u8 i = 0; i < IN_BOX_COUNT; ++i)
        n += BoxHas(box, i);
    return n;
}

static bool8 BoxFighter(struct Pokemon *mon)
{
    return GetMonData(mon, MON_DATA_SPECIES) != SPECIES_NONE && !GetMonData(mon, MON_DATA_IS_EGG)
        && GetMonData(mon, MON_DATA_HP) != 0;
}

/* Moves the Pokémon at one place to another, the one there (if any) to the
 * first: BOX_TOAST_NONE when done, else why not. */
static u8 BoxMove(u8 fromBox, u8 fromPos, u8 toBox, u8 toPos)
{
    struct Pokemon a, b;
    bool8 hasB;
    int fighters = 0;

    if ((fromBox == toBox && fromPos == toPos) || !BoxRead(fromBox, fromPos, &a))
        return BOX_TOAST_NONE;
    hasB = BoxRead(toBox, toPos, &b);
    if (toBox != BOX_IN_PARTY && ItemIsMail(GetMonData(&a, MON_DATA_HELD_ITEM)))
        return BOX_TOAST_MAIL;
    if (hasB && fromBox != BOX_IN_PARTY && ItemIsMail(GetMonData(&b, MON_DATA_HELD_ITEM)))
        return BOX_TOAST_MAIL;
    /* the party as it would be: one that can fight left in it */
    for (u8 i = 0; i < PARTY_SIZE; ++i)
    {
        struct Pokemon *mon = &gPlayerParty[i];

        if (fromBox == BOX_IN_PARTY && i == fromPos)
            mon = hasB ? &b : NULL;
        if (toBox == BOX_IN_PARTY && i == toPos)
            mon = &a;
        if (mon != NULL && (i < gPlayerPartyCount || mon == &a || mon == &b) && BoxFighter(mon))
            ++fighters;
    }
    if (fighters == 0)
        return BOX_TOAST_LAST;
    BoxWrite(toBox, toPos, &a);
    BoxWrite(fromBox, fromPos, hasB ? &b : NULL);
    CompactPartySlots();
    CalculatePlayerPartyCount();
    return BOX_TOAST_NONE;
}

/* ── Opening, closing ── */

static void OpenBox(int partySlot)
{
    sShowBox = TRUE;
    sBoxFresh = TRUE;
    sShowMap = sShowDex = sShowOptions = sShowBag = FALSE;
    sBoxNum = gPokemonStoragePtr->currentBox < TOTAL_BOXES_COUNT ? gPokemonStoragePtr->currentBox : 0;
    sBoxCursor = partySlot >= 0 ? BOX_PARTY_SLOT + partySlot : 0;
    sBoxHeldBox = BOX_NONE;
    PartyClose();
    PlaySE(SE_PC_LOGIN);
}

void CtrBox_OpenFromPc(u8 option)
{
    OpenBox(-1);
    if (option == 1) /* DEPOSIT: the pick on the party */
        sBoxCursor = BOX_PARTY_SLOT;
    sBoxFromPc = TRUE;
    sBoxPcResult = CTR_BOX_PC_CLOSED;
}

u8 CtrBox_PcState(void)
{
    if (sBoxFromPc && sShowBox)
        return CTR_BOX_PC_OPEN;
    sBoxFromPc = FALSE;
    return sBoxPcResult;
}

static void CloseBox(void)
{
    sShowBox = FALSE;
    sDexHoldKeys = TRUE; /* the buttons held until let go */
    sBoxTouching = sBoxDragging = FALSE;
    sBoxHeldBox = BOX_NONE;
    gPokemonStoragePtr->currentBox = sBoxNum; /* the game's PC opens on it */
}

static void BoxToast(u8 toast)
{
    sBoxToast = toast;
    sBoxToastFrames = toast ? BOX_TOAST_FRAMES : 0;
    if (toast)
        PlaySE(SE_FAILURE);
}

static void BoxSetBox(int box)
{
    sBoxNum = (box + TOTAL_BOXES_COUNT) % TOTAL_BOXES_COUNT;
    PlaySE(SE_SELECT);
}

static bool8 BoxHolding(void)
{
    return sBoxHeldBox != BOX_NONE;
}

/* Puts what is held down at a place (or takes up what is there). */
static void BoxDrop(u8 slot)
{
    u8 toast, box = SlotBox(slot), pos = SlotPos(slot);

    if (!BoxHolding())
        return;
    toast = BoxMove(sBoxHeldBox, sBoxHeldPos, box, pos);
    sBoxHeldBox = BOX_NONE;
    if (toast)
    {
        BoxToast(toast);
        return;
    }
    PlaySE(SE_SELECT);
    sBoxCursor = slot;
    /* a party grown into its gap: the pick on where it went */
    if (box == BOX_IN_PARTY && pos >= gPlayerPartyCount)
        sBoxCursor = BOX_PARTY_SLOT + (gPlayerPartyCount ? gPlayerPartyCount - 1 : 0);
}

static void BoxTake(u8 slot)
{
    if (!BoxHas(SlotBox(slot), SlotPos(slot)))
        return;
    sBoxHeldBox = SlotBox(slot);
    sBoxHeldPos = SlotPos(slot);
    PlaySE(SE_SELECT);
}

static void BoxPickOrPut(u8 slot)
{
    if (BoxHolding())
        BoxDrop(slot);
    else if (slot == sBoxCursor)
        BoxTake(slot);
    else
    {
        sBoxCursor = slot;
        PlaySE(SE_SELECT);
    }
}

static bool8 BoxButtonOn(u8 b)
{
    struct Pokemon mon;

    switch (b)
    {
    case BOXB_MOVE:
        return BoxHolding() || BoxHas(SlotBox(sBoxCursor), SlotPos(sBoxCursor));
    case BOXB_STATS:
        return BoxRead(SlotBox(sBoxCursor), SlotPos(sBoxCursor), &mon) && !GetMonData(&mon, MON_DATA_IS_EGG);
    }
    return TRUE;
}

static void BoxButton(u8 b)
{
    if (!BoxButtonOn(b) || sRequest != NO_ACTION)
        return;
    switch (b)
    {
    case BOXB_MOVE:
        if (BoxHolding())
        {
            sBoxHeldBox = BOX_NONE;
            PlaySE(SE_SELECT);
        }
        else
            BoxTake(sBoxCursor);
        break;
    case BOXB_STATS:
        sStatsMode = (sStatsMode + 1) % STATS_COUNT;
        PlaySE(SE_SELECT);
        break;
    case BOXB_PC:
        CloseBox();
        if (sBoxFromPc)
            sBoxPcResult = CTR_BOX_PC_GAME; /* the PC's menu goes in */
        else
        {
            sBoxResume = TRUE;
            Request(REQUEST_BOXES);
        }
        break;
    case BOXB_CLOSE:
        PlaySE(SE_PC_OFF);
        CloseBox();
        break;
    case BOXB_LEFT:
        BoxSetBox(sBoxNum - 1);
        break;
    case BOXB_RIGHT:
        BoxSetBox(sBoxNum + 1);
        break;
    }
}

/* ── The +Control Pad and the buttons ── */

static u8 BoxStep(u8 slot, u16 key)
{
    if (slot < BOX_PARTY_SLOT)
    {
        int r = slot / IN_BOX_COLUMNS, c = slot % IN_BOX_COLUMNS;

        switch (key)
        {
        case DPAD_UP: r = (r + IN_BOX_ROWS - 1) % IN_BOX_ROWS; break;
        case DPAD_DOWN: r = (r + 1) % IN_BOX_ROWS; break;
        case DPAD_LEFT:
            if (c == 0)
                return BOX_PARTY_SLOT + (r * 3 / IN_BOX_ROWS) * 2 + 1;
            --c;
            break;
        case DPAD_RIGHT:
            if (c == IN_BOX_COLUMNS - 1)
                return BOX_PARTY_SLOT + (r * 3 / IN_BOX_ROWS) * 2;
            ++c;
            break;
        }
        return r * IN_BOX_COLUMNS + c;
    }
    {
        int p = slot - BOX_PARTY_SLOT, r = p / 2, c = p % 2;

        switch (key)
        {
        case DPAD_UP: r = (r + 2) % 3; break;
        case DPAD_DOWN: r = (r + 1) % 3; break;
        case DPAD_LEFT:
            if (c == 0)
                return r * 2 * IN_BOX_COLUMNS + IN_BOX_COLUMNS - 1;
            c = 0;
            break;
        case DPAD_RIGHT:
            if (c == 1)
                return r * 2 * IN_BOX_COLUMNS;
            c = 1;
            break;
        }
        return BOX_PARTY_SLOT + r * 2 + c;
    }
}

static void BoxKeys(const CtrInput *input)
{
    static const u16 dirs[4] = {DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT};
    u16 down = input->down, held = input->held;

    if (sRequest != NO_ACTION || sBoxDragging)
        return;
    if (down & DPAD_ANY)
        sBoxRepeat = 18;
    else if ((held & DPAD_ANY) && --sBoxRepeat == 0)
    {
        sBoxRepeat = 4;
        down |= held & DPAD_ANY;
    }
    for (int d = 0; d < 4; ++d)
        if (down & dirs[d])
        {
            sBoxCursor = BoxStep(sBoxCursor, dirs[d]);
            PlaySE(SE_SELECT);
            break;
        }
    if (down & L_BUTTON)
        BoxButton(BOXB_LEFT);
    if (down & R_BUTTON)
        BoxButton(BOXB_RIGHT);
    if (down & A_BUTTON)
    {
        if (BoxHolding())
            BoxDrop(sBoxCursor);
        else
            BoxTake(sBoxCursor);
    }
    if (down & SELECT_BUTTON)
        BoxButton(BOXB_STATS);
    if (down & B_BUTTON)
        BoxButton(BoxHolding() ? BOXB_MOVE : BOXB_CLOSE);
    if (down & START_BUTTON)
        BoxButton(BOXB_CLOSE);
}

/* ── Each frame ── */

/* What the grid and the party show, as a number: a change draws them again. */
static u32 BoxHash(void)
{
    const u8 *p = (const u8 *)gPokemonStoragePtr->boxes[sBoxNum];
    u32 h = 2166136261u ^ gPlayerPartyCount ^ (u32)gPokemonStoragePtr->boxWallpapers[sBoxNum] << 8;

    for (size_t i = 0; i < sizeof(gPokemonStoragePtr->boxes[0]); ++i)
        h = (h ^ p[i]) * 16777619u;
    p = (const u8 *)gPlayerParty;
    for (size_t i = 0; i < sizeof(gPlayerParty); ++i)
        h = (h ^ p[i]) * 16777619u;
    p = GetBoxNamePtr(sBoxNum);
    for (int i = 0; i <= BOX_NAME_LENGTH && p[i] != EOS; ++i)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

/* ReadView, each frame in the game: back once the game's PC it opened has
 * closed and the field is free again. */
static void BoxResumeCheck(u8 returned, bool8 free)
{
    if (returned != NO_ACTION && returned != REQUEST_BOXES)
        sBoxResume = FALSE;
    if (gMain.inBattle)
        sBoxResume = FALSE;
    if (sBoxResume && returned == REQUEST_BOXES)
        sBoxResume = 2; /* back from it: waiting for the field */
    if (sBoxResume == 2 && free)
    {
        sBoxResume = FALSE;
        sShowBox = TRUE;
        sShowMap = sShowDex = sShowOptions = sShowBag = FALSE;
        sBoxNum = gPokemonStoragePtr->currentBox < TOTAL_BOXES_COUNT ? gPokemonStoragePtr->currentBox : sBoxNum;
        sBoxHeldBox = BOX_NONE;
    }
}

static u8 BoxSlotAt(int x, int y);
static u8 BoxButtonAt(int x, int y);

static void ReadBox(View *v)
{
    if (sBoxFresh)
    {
        sBoxFresh = FALSE;
        sBoxRepeat = 0;
        sBoxToast = BOX_TOAST_NONE;
        sBoxTouching = sBoxDragging = FALSE;
    }
    /* what is held can have gone (the party compacted, the game's PC) */
    if (BoxHolding() && !BoxHas(sBoxHeldBox, sBoxHeldPos))
        sBoxHeldBox = BOX_NONE;
    BoxKeys(CtrInput_Get());
    if (sBoxToastFrames && --sBoxToastFrames == 0)
        sBoxToast = BOX_TOAST_NONE;
    v->screen = SCREEN_BOX;
    /* over Bill's PC: its menu's text waits under the boxes */
    v->talking = FALSE;
    v->messageHash = 0;
    v->boxNum = sBoxNum;
    v->boxCursor = sBoxCursor;
    v->boxHeldBox = sBoxHeldBox;
    v->boxHeldPos = BoxHolding() ? sBoxHeldPos : 0;
    v->boxHash = BoxHash();
    v->boxToast = sBoxToast;
    v->boxPressed = NO_ACTION;
    v->boxOver = BOX_NONE;
    v->boxDragX = v->boxDragY = -1;
    v->boxOn = 0;
    for (int b = 0; b < BOXB_COUNT; ++b)
        if (BoxButtonOn(b))
            v->boxOn |= 1 << b;
    if (sRequest == REQUEST_BOXES)
        v->boxPressed = BOXB_PC;
    v->statsMode = sStatsMode;
    v->iconFrame = (sFrame / 16) & 1;
    v->enabled = 0;
    v->partyOn = FALSE;
}

/* ── Touch ── */

static u8 BoxSlotAt(int x, int y)
{
    if (Inside(x, y, BOX_GRID_X, BOX_GRID_Y, BOX_GRID_W, BOX_GRID_H))
        return (y - BOX_GRID_Y) / BOX_CELL * IN_BOX_COLUMNS + (x - BOX_GRID_X) / BOX_CELL;
    for (int p = 0; p < PARTY_SIZE; ++p)
        if (Inside(x, y, BOX_PCELL_X(p), BOX_PCELL_Y(p), BOX_PCELL_W, BOX_PCELL_H))
            return BOX_PARTY_SLOT + p;
    return BOX_NONE;
}

static u8 BoxButtonAt(int x, int y)
{
    for (int b = 0; b < BOXB_LEFT; ++b)
        if (Inside(x, y, BOX_BTN_X(b), BOX_BTN_Y, BOX_BTN_W, BOX_BTN_H))
            return b;
    if (y < HEADER_H + 4)
    {
        if (x < BOX_ARROW_X(BOXB_LEFT) + BOX_ARROW_W + 6)
            return BOXB_LEFT;
        if (x >= BOX_ARROW_X(BOXB_RIGHT) - 6)
            return BOXB_RIGHT;
    }
    return NO_ACTION;
}

static void BoxTouch(View *v, const CtrInput *input)
{
    if (input->touchActive)
    {
        int x = input->touchX, y = input->touchY;

        if (!sBoxTouching)
        {
            sBoxTouching = TRUE;
            sBoxDragging = FALSE;
            sBoxDownX = x;
            sBoxDownY = y;
            sBoxDownSlot = BoxSlotAt(x, y);
            sBoxHover = 0;
        }
        /* a Pokémon pulled from its place: it follows the finger */
        if (!sBoxDragging && sBoxDownSlot != BOX_NONE && !BoxHolding()
            && BoxHas(SlotBox(sBoxDownSlot), SlotPos(sBoxDownSlot))
            && (x - sBoxDownX > BOX_DRAG || sBoxDownX - x > BOX_DRAG || y - sBoxDownY > BOX_DRAG
                || sBoxDownY - y > BOX_DRAG))
        {
            sBoxDragging = TRUE;
            sBoxHeldBox = SlotBox(sBoxDownSlot);
            sBoxHeldPos = SlotPos(sBoxDownSlot);
            sBoxCursor = sBoxDownSlot;
            PlaySE(SE_SELECT);
        }
        if (sBoxDragging)
        {
            u8 b = BoxButtonAt(x, y);

            /* held on an arrow: on to the next box, and the next */
            if (b == BOXB_LEFT || b == BOXB_RIGHT)
            {
                v->boxPressed = b;
                if (++sBoxHover >= BOX_HOVER_FRAMES)
                {
                    sBoxHover = BOX_HOVER_FRAMES - BOX_HOVER_AGAIN;
                    BoxSetBox(sBoxNum + (b == BOXB_LEFT ? -1 : 1));
                    v->boxNum = sBoxNum;
                    v->boxHash = BoxHash();
                }
            }
            else
                sBoxHover = 0;
            v->boxOver = BoxSlotAt(x, y);
            v->boxHeldBox = sBoxHeldBox;
            v->boxHeldPos = sBoxHeldPos;
            v->boxDragX = x < 16 ? 0 : x > W - 16 ? W - 32 : x - 16;
            v->boxDragY = y - 20 < HEADER_H ? HEADER_H : y - 20 > BOX_BTN_Y - 32 ? BOX_BTN_Y - 32 : y - 20;
        }
        else
        {
            u8 b = BoxButtonAt(x, y);

            if (b != NO_ACTION && BoxButtonOn(b))
                v->boxPressed = b;
        }
        sBoxLastX = x;
        sBoxLastY = y;
        return;
    }
    if (!sBoxTouching)
        return;
    sBoxTouching = FALSE;
    if (sBoxDragging)
    {
        u8 slot = BoxSlotAt(sBoxLastX, sBoxLastY);

        sBoxDragging = FALSE;
        if (slot != BOX_NONE)
            BoxDrop(slot);
        else
            sBoxHeldBox = BOX_NONE; /* let go nowhere: back where it was */
        return;
    }
    {
        u8 b = BoxButtonAt(sBoxLastX, sBoxLastY), slot = BoxSlotAt(sBoxLastX, sBoxLastY);

        if (b != NO_ACTION && b == BoxButtonAt(sBoxDownX, sBoxDownY))
            BoxButton(b);
        else if (slot != BOX_NONE && slot == sBoxDownSlot)
            BoxPickOrPut(slot);
    }
}

/* ── Drawing ── */

/* Each wallpaper's colour (WALLPAPER_*, the game's order). */
static const u16 sBoxWallColours[16] = {
    C565(0x48, 0x98, 0x48), C565(0x70, 0x78, 0x90), C565(0xD0, 0xA8, 0x60), C565(0xA0, 0xB0, 0x40),
    C565(0x98, 0x70, 0x50), C565(0xC0, 0x50, 0x38), C565(0x80, 0xB8, 0xE0), C565(0x80, 0x68, 0x88),
    C565(0x60, 0xC0, 0xC8), C565(0x30, 0x58, 0xA8), C565(0x40, 0x98, 0xA0), C565(0x58, 0xA8, 0xE8),
    C565(0x38, 0x38, 0x78), C565(0xE0, 0x70, 0x88), C565(0xA0, 0xA0, 0xA8), C565(0x88, 0x98, 0xB0),
};

static u16 BoxColour(u8 box)
{
    return sBoxWallColours[gPokemonStoragePtr->boxWallpapers[box] & 15];
}

/* A Pokémon's icon, at alpha 0..16 over what is there. */
static void BoxIcon(const MonView *m, int x, int y, u8 frame, int alpha)
{
    u16 iconSpecies = m->isEgg ? SPECIES_EGG : GetIconSpecies(m->species, m->personality);
    const u8 *tiles = GetMonIconTiles(iconSpecies, FALSE) + frame * 0x200;
    const u16 *pal = GetValidMonIconPalettePtr(m->isEgg ? SPECIES_EGG : m->species);
    u16 colours[16];

    for (int i = 0; i < 16; ++i)
        colours[i] = Rgb565(pal[i]);
    for (int t = 0; t < 16; ++t)
    {
        const u8 *tile = tiles + t * 32;
        int tx = x + (t & 3) * 8, ty = y + (t >> 2) * 8;

        for (int row = 0; row < 8; ++row)
            for (int col = 0; col < 8; ++col)
            {
                u8 byte = tile[row * 4 + col / 2];
                u8 index = col & 1 ? byte >> 4 : byte & 15;
                int px = tx + col, py = ty + row;

                if (!index || (unsigned)px >= (unsigned)sDstW || (unsigned)py >= (unsigned)sDstH)
                    continue;
                Put(px, py, alpha >= 16 ? colours[index] : Blend565(Get(px, py), colours[index], alpha));
            }
    }
}

static bool8 BoxIsHeld(const View *v, u8 box, u8 pos)
{
    return v->boxHeldBox != BOX_NONE && v->boxHeldBox == box && v->boxHeldPos == pos;
}

/* An arrow in the header: a triangle pointing left or right. */
static void BoxArrow(const View *v, u8 b)
{
    int x = BOX_ARROW_X(b), level = v->press[b], dy = PRESS_DY(level);
    u16 c = C_WHITE;

    BattleButtonLevel(x, 3, BOX_ARROW_W, HEADER_H - 6, Mix(BoxColour(v->boxNum), C_BLACK, 1, 3), TRUE, level, FALSE);
    for (int i = 0; i < 6; ++i)
    {
        int cx = x + BOX_ARROW_W / 2 + (b == BOXB_LEFT ? -3 + i : 3 - i);

        FillRect(cx, 3 + (HEADER_H - 6) / 2 - i + dy, 1, i * 2 + 1, c);
    }
}

static void DrawBoxHeader(const View *v)
{
    u16 wall = BoxColour(v->boxNum), top = Mix(wall, C_BLACK, 1, 3), bottom = Mix(wall, C_BLACK, 2, 3);
    u8 buf[24];
    int count = BoxCount(v->boxNum), nameW;

    SoftBox(0, 0, W, HEADER_H, 0, Mix(top, C_WHITE, 1, 5), top, Mix(top, bottom, 1, 2), bottom, 16);
    FillRect(0, HEADER_H - 1, W, 1, Mix(wall, C_WHITE, 1, 2));
    FlatBox(0, HEADER_H, W, 2, 0, C_BLACK, 6);
    BoxArrow(v, BOXB_LEFT);
    BoxArrow(v, BOXB_RIGHT);
    nameW = StrWidth(&sNormal, GetBoxNamePtr(v->boxNum));
    DrawLabel(&sNormal, GetBoxNamePtr(v->boxNum), W / 2 - 18, 5, 1, C_WHITE, Mix(wall, C_BLACK, 3, 4));
    snprintf((char *)buf, sizeof(buf), "%d/30", count);
    Ascii((const char *)buf, buf, sizeof(buf));
    FlatBox(W / 2 - 18 + nameW / 2 + 6, 5, 40, 14, 7, C_BLACK, 6);
    DrawLabel(&sSmall, buf, W / 2 - 18 + nameW / 2 + 26, 6, 1, count == IN_BOX_COUNT ? C565(0xF8, 0xD0, 0x60) : C_WHITE,
              Mix(wall, C_BLACK, 3, 4));
    /* the box's place among them: a dot each */
    for (int b = 0; b < TOTAL_BOXES_COUNT; ++b)
        FlatBox(W / 2 - TOTAL_BOXES_COUNT * 3 + b * 6, HEADER_H - 4, 3, 2, 1,
                b == v->boxNum ? C_WHITE : Mix(wall, C_WHITE, 1, 3), b == v->boxNum ? 16 : 8);
}

static void DrawBoxCell(const View *v, u8 slot)
{
    u8 box = SlotBox(slot), pos = SlotPos(slot);
    bool8 party = slot >= BOX_PARTY_SLOT;
    int x = party ? BOX_PCELL_X(pos) : BOX_GRID_X + (pos % IN_BOX_COLUMNS) * BOX_CELL;
    int y = party ? BOX_PCELL_Y(pos) : BOX_GRID_Y + (pos / IN_BOX_COLUMNS) * BOX_CELL;
    int w = party ? BOX_PCELL_W : BOX_CELL, h = party ? BOX_PCELL_H : BOX_CELL;
    u16 wall = party ? C565(0x40, 0x58, 0x80) : BoxColour(v->boxNum);
    bool8 picked = slot == v->boxCursor, over = slot == v->boxOver && v->boxDragX >= 0;
    bool8 held = v->boxHeldBox != BOX_NONE && BoxIsHeld(v, box, pos);
    MonView m;

    BoxIconOf(box, pos, &m);
    if (over)
        FlatBox(x + 1, y + 1, w - 2, h - 2, 8, C_WHITE, 12);
    else if (picked)
    {
        FlatBox(x + 1, y + 1, w - 2, h - 2, 8, C565(0xF8, 0xC8, 0x50), 16);
        FlatBox(x + 3, y + 3, w - 6, h - 6, 6, Mix(wall, C565(0xFF, 0xF0, 0xC0), 3, 4), 16);
    }
    else
        FlatBox(x + 2, y + 2, w - 4, h - 4, 6, Mix(wall, C_WHITE, 1, 3), m.species ? 9 : 5);
    if (m.species == SPECIES_NONE)
        return;
    {
        int ix = x + (w - 32) / 2, iy = party ? y : y + (h - 32) / 2 - 1;
        bool8 moving = picked && !held && v->boxDragX < 0;

        /* its shadow, then the icon: faded while it is held (it is in the
         * hand, or under the finger) */
        CardDisc(x + w / 2, iy + 28, 9, 2, C_BLACK, held ? 3 : 6);
        BoxIcon(&m, ix, iy - (moving && v->iconFrame ? 1 : 0), m.isEgg ? 0 : moving ? v->iconFrame : 0, held ? 6 : 16);
    }
    if (party && !m.isEgg)
    {
        u8 buf[12];
        u16 hpColour = m.hp * 2 > m.maxHP ? C_HP_GREEN : m.hp * 5 > m.maxHP ? C_HP_YELLOW : C_HP_RED;

        snprintf((char *)buf, sizeof(buf), "Lv%u", m.level);
        DrawLabel(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), x + w / 2, y + 31, 1, C_WHITE, C_BLACK);
        CardBar(x + 7, y + h - 6, w - 14, 4, m.hp, m.maxHP, hpColour);
    }
}

static void DrawBoxGrid(const View *v)
{
    u16 wall = BoxColour(v->boxNum);

    Shadow(BOX_GRID_X - 3, BOX_GRID_Y - 3, BOX_GRID_W + 6, BOX_GRID_H + 6, 8, 3, 7);
    FlatBox(BOX_GRID_X - 3, BOX_GRID_Y - 3, BOX_GRID_W + 6, BOX_GRID_H + 6, 8, C_CARD_RIM, 16);
    SoftBox(BOX_GRID_X - 1, BOX_GRID_Y - 1, BOX_GRID_W + 2, BOX_GRID_H + 2, 7, Mix(wall, C_BLACK, 1, 4),
            Mix(wall, C_BLACK, 2, 5), Mix(wall, C_BLACK, 1, 2), Mix(wall, C_BLACK, 3, 5), 16);
    for (u8 s = 0; s < IN_BOX_COUNT; ++s)
        DrawBoxCell(v, s);
}

static void DrawBoxParty(const View *v)
{
    const u16 c = C565(0x40, 0x58, 0x80);
    u8 buf[16];

    Shadow(BOX_PARTY_X - 1, BOX_GRID_Y - 3, BOX_PARTY_W + 2, BOX_GRID_H + 6, 8, 3, 7);
    FlatBox(BOX_PARTY_X - 1, BOX_GRID_Y - 3, BOX_PARTY_W + 2, BOX_GRID_H + 6, 8, C_CARD_RIM, 16);
    SoftBox(BOX_PARTY_X + 1, BOX_GRID_Y - 1, BOX_PARTY_W - 2, BOX_GRID_H + 2, 7, Mix(c, C_BLACK, 1, 4),
            Mix(c, C_BLACK, 2, 5), Mix(c, C_BLACK, 1, 2), Mix(c, C_BLACK, 3, 5), 16);
    snprintf((char *)buf, sizeof(buf), "PARTY %u/6", gPlayerPartyCount);
    DrawLabel(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), BOX_PARTY_X + BOX_PARTY_W / 2, BOX_GRID_Y + 1, 1,
              C565(0xC8, 0xD8, 0xF0), C_BLACK);
    for (u8 p = 0; p < PARTY_SIZE; ++p)
        DrawBoxCell(v, BOX_PARTY_SLOT + p);
}

static void DrawBoxButton(const View *v, u8 b)
{
    static const u16 colours[BOXB_LEFT] = {C_POKEMON, C565(0x58, 0x98, 0xE8), C_SAVE, C_CANCEL};
    static const char *const stats[STATS_COUNT] = {"STATS", "IVs", "EVs"};
    const char *label = b == BOXB_MOVE ? (v->boxHeldBox != BOX_NONE ? "PUT BACK" : "MOVE")
                      : b == BOXB_STATS ? stats[v->statsMode % STATS_COUNT]
                      : b == BOXB_PC ? "GAME PC" : "CLOSE";
    bool8 on = (v->boxOn >> b) & 1;
    u8 buf[16];

    LabelButtonLevel(BOX_BTN_X(b), BOX_BTN_Y, BOX_BTN_W, BOX_BTN_H, colours[b], on, on ? v->press[b] : 0,
                     Ascii(label, buf, sizeof(buf)));
}

/* Ascii, with "POKeMON" spelt as the game spells it. */
static const u8 *BoxText(const char *text, u8 *buf, int size)
{
    Ascii(text, buf, size);
    for (int i = 1; buf[i] != EOS; ++i)
        if (buf[i] == 0xD5 + ('e' - 'a') && buf[i - 1] == 0xBB + ('K' - 'A'))
            buf[i] = CHAR_e_ACUTE;
    return buf;
}

static void DrawBoxToast(const View *v)
{
    u8 buf[48];
    int w;

    BoxText(v->boxToast == BOX_TOAST_LAST ? "Your last POKeMON that can fight!" : "Take its MAIL off first.",
            buf, sizeof(buf));
    w = StrWidth(&sNormal, buf) + 24;
    FlatBox(W / 2 - w / 2 + 1, BOX_BTN_Y - 30, w, 24, 10, C_BLACK, 8);
    FlatBox(W / 2 - w / 2, BOX_BTN_Y - 32, w, 24, 10, C565(0xC0, 0x40, 0x38), 16);
    DrawLabel(&sNormal, buf, W / 2, BOX_BTN_Y - 27, 1, C_WHITE, C565(0x60, 0x18, 0x10));
}

static void DrawBoxDragged(const View *v)
{
    MonView m;

    if (v->boxDragX < 0 || v->boxHeldBox == BOX_NONE)
        return;
    BoxIconOf(v->boxHeldBox, v->boxHeldPos, &m);
    if (m.species == SPECIES_NONE)
        return;
    CardDisc(v->boxDragX + 16, v->boxDragY + 36, 11, 3, C_BLACK, 7);
    BoxIcon(&m, v->boxDragX, v->boxDragY, m.isEgg ? 0 : 1, 16);
}

static void DrawBox(const View *v)
{
    DrawBoxHeader(v);
    DrawBoxGrid(v);
    DrawBoxParty(v);
    for (int b = 0; b < BOXB_LEFT; ++b)
        DrawBoxButton(v, b);
    if (v->boxToast)
        DrawBoxToast(v);
    DrawBoxDragged(v);
}

/* ── Partial redraws: the buttons alone, as they are pressed ── */

#define BOXB_RECT(b) BOX_BTN_X(b), BOX_BTN_Y, BOX_BTN_W + 1, BOX_BTN_H + 3

static bool8 RedrawBox(const View *a, const View *b)
{
    View same = *b;

    same.boxPressed = a->boxPressed;
    memcpy(same.press, a->press, sizeof(same.press));
    if (memcmp(&same, a, sizeof(same)) != 0)
        return FALSE;
    for (int i = 0; i < BOXB_LEFT; ++i)
        if (a->press[i] != b->press[i])
        {
            Restore(BOXB_RECT(i));
            DrawBoxButton(b, i);
        }
    if (a->press[BOXB_LEFT] != b->press[BOXB_LEFT] || a->press[BOXB_RIGHT] != b->press[BOXB_RIGHT])
    {
        DrawBoxHeader(b);
        Dirty(0, 0, W, HEADER_H + 2);
    }
    return TRUE;
}

/* ── The top card: the Pokémon picked, or the box ── */

static void DrawBoxCard(u8 box)
{
    u16 wall = BoxColour(box), top = Mix(wall, C_BLACK, 1, 4), bottom = Mix(wall, C_BLACK, 3, 4);
    u16 outline = Mix(wall, C_BLACK, 4, 5);
    int stored = 0, count = BoxCount(box), x = 214;
    u8 buf[40];

    for (u8 b = 0; b < TOTAL_BOXES_COUNT; ++b)
        stored += BoxCount(b);
    SoftBox(0, 0, TOPCARD_W, TOPCARD_H, 0, top, Mix(top, bottom, 1, 2), Mix(top, bottom, 1, 2), bottom, 16);
    CardStripes(C_WHITE, 2);
    CardDisc(104, 112, 88, 88, C_WHITE, 3);
    CardDisc(104, 196, 64, 10, C_BLACK, 7);
    CardBox(104, 196);
    DrawLabel(&sNormal, GetBoxNamePtr(box), 104, 24, 2, C_WHITE, outline);
    FlatBox(x - 6, 30, 186, 180, 10, C_BLACK, 7);
    snprintf((char *)buf, sizeof(buf), "%d/30", count);
    DrawLabel(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), x + 87, 44, 3, C_WHITE, outline);
    DrawStrCentred(&sSmall, Ascii(count == IN_BOX_COUNT ? "This box is full." : "places taken", buf, sizeof(buf)),
                   x + 87, 92, C565(0xE0, 0xE8, 0xF0), C_WHITE_SHADOW);
    FillRect(x + 6, 112, 162, 1, Mix(wall, C_WHITE, 1, 2));
    snprintf((char *)buf, sizeof(buf), "In the PC: %d", stored);
    DrawStr(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), x + 6, 122, C_WHITE, C_WHITE_SHADOW);
    snprintf((char *)buf, sizeof(buf), "Party: %u/6", gPlayerPartyCount);
    DrawStr(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), x + 6, 142, C_WHITE, C_WHITE_SHADOW);
    DrawStr(&sSmall, BoxText("Drag a POKeMON to move it,", buf, sizeof(buf)), x + 6, 170, C565(0xC8, 0xD8, 0xE8),
            C_WHITE_SHADOW);
    DrawStr(&sSmall, Ascii("or onto an arrow for", buf, sizeof(buf)), x + 6, 184, C565(0xC8, 0xD8, 0xE8),
            C_WHITE_SHADOW);
    DrawStr(&sSmall, Ascii("another box.", buf, sizeof(buf)), x + 6, 198, C565(0xC8, 0xD8, 0xE8), C_WHITE_SHADOW);
}

static bool8 BoxCardFrame(void)
{
    static struct Pokemon mon;
    u8 box, pos, badge[BOX_NAME_LENGTH + 2];
    u32 hash;
    bool8 has;

    if (!sShowBox || sView.screen != SCREEN_BOX)
        return FALSE;
    /* what is held, else what is picked */
    if (sView.boxHeldBox != BOX_NONE)
        box = sView.boxHeldBox, pos = sView.boxHeldPos;
    else
        box = SlotBox(sView.boxCursor), pos = SlotPos(sView.boxCursor);
    has = BoxRead(box, pos, &mon);
    if (has)
    {
        const u8 *p = (const u8 *)&mon;

        hash = 2166136261u ^ box ^ (u32)pos << 8 ^ (u32)sStatsMode << 16;
        for (size_t i = 0; i < sizeof(mon); ++i)
            hash = (hash ^ p[i]) * 16777619u;
    }
    else
        hash = 0x51ED270Bu ^ sView.boxNum ^ sView.boxHash;
    if (sCardKind != CARD_BOX || hash != sCardHash)
    {
        Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
        if (has)
        {
            if (box == BOX_IN_PARTY)
            {
                badge[0] = CHAR_0 + pos + 1;
                badge[1] = EOS;
            }
            else
                StringCopy(badge, GetBoxNamePtr(box));
            DrawMonCard(&mon, badge);
        }
        else
            DrawBoxCard(sView.boxNum);
        Target(sCanvas, W, H);
        CardShow(CTR_CARD_PLAIN);
        sCardKind = CARD_BOX;
        sCardHash = hash;
    }
    return TRUE;
}
