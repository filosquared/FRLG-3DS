/*
 * The touch move relearner (included by 3ds_frlg_bottom.c, after the
 * move-learning screen: it borrows its top card's shapes).
 *
 * While the relearner's list waits for a move (learn_move.c,
 * CtrRelearn_Get) the bottom screen shows the moves the Pokémon could
 * remember as rows in their types' colours, with type, power and PP,
 * dragged or flicked to scroll, and CANCEL and TEACH under them; the top
 * screen shows the Pokémon, the move picked at large (what it does) and the
 * four it knows now.
 *
 * A tap picks a move and a second tap (or TEACH) teaches it; CANCEL gives
 * up. The choice goes back to the relearner as if made there with A
 * (CtrRelearn_TakePick). Its questions ("Teach ...?", "Give up...?") stay
 * on the bottom screen too: the list dimmed, the question over it and NO
 * and YES; its messages get NEXT. With four moves already, the
 * move-learning screen follows to forget one. While the list or a question
 * waits the game's buttons are held: Up and Down move the pick, L and R a
 * page, A teaches (YES), B is CANCEL (NO).
 */

#define RELEARN_LIST_X 6
#define RELEARN_LIST_Y (HEADER_H + 6)
#define RELEARN_LIST_W (W - 12)
#define RELEARN_BTN_H 36
#define RELEARN_BTN_Y (H - 4 - RELEARN_BTN_H)
#define RELEARN_LIST_H (RELEARN_BTN_Y - 8 - RELEARN_LIST_Y)
#define RELEARN_ROW_H 34
#define RELEARN_ROW_W (RELEARN_LIST_W - 12)
#define RELEARN_BTN_W ((W - 12) / 2)
#define RELEARN_BTN_X(b) (4 + (b) * (RELEARN_BTN_W + 4))
#define RELEARN_DRAG 6
#define RELEARN_PAGE (RELEARN_LIST_H / RELEARN_ROW_H)
#define RELEARN_NONE 0xFF
#define RELEARN_CANCEL 0xFE /* sent: give up */
#define C_RELEARN_LIST C565(0x20, 0x28, 0x38)

/* press slots: the two buttons */
enum { RELEARNB_CANCEL, RELEARNB_TEACH, RELEARNB_COUNT };

static u8 sRelearnPick;               /* the move picked, an index in the list */
static u8 sRelearnSent = RELEARN_NONE;
static u32 sRelearnFor;               /* who and what for: a new list starts afresh */
static s32 sRelearnScroll, sRelearnTarget, sRelearnVelocity, sRelearnScroll0;
static bool8 sRelearnAnimating, sRelearnTouching, sRelearnDragging;
static s16 sRelearnDownX, sRelearnDownY, sRelearnLastX, sRelearnLastY;
static u8 sRelearnRepeat;
static u8 sRelearnPhase;
static bool8 sRelearnHold;           /* the game's buttons held (the list or a question) */
static u16 sRelearnListCanvas[RELEARN_LIST_W * RELEARN_LIST_H] __attribute__((aligned(32)));

u8 CtrRelearn_TakePick(void)
{
    u8 pick = sRelearnSent;

    sRelearnSent = RELEARN_NONE;
    return pick;
}

static s32 RelearnMaxScroll(int count)
{
    s32 max = (s32)count * RELEARN_ROW_H + 4 - RELEARN_LIST_H;

    return max > 0 ? max : 0;
}

static s32 RelearnClamp(s32 scroll, int count)
{
    s32 max = RelearnMaxScroll(count);

    return scroll < 0 ? 0 : scroll > max ? max : scroll;
}

static void RelearnShowPick(int count)
{
    s32 top = (s32)sRelearnPick * RELEARN_ROW_H, target = sRelearnScroll;

    if (top < target + 2)
        target = top - 2;
    else if (top + RELEARN_ROW_H > target + RELEARN_LIST_H - 2)
        target = top + RELEARN_ROW_H - RELEARN_LIST_H + 2;
    sRelearnTarget = RelearnClamp(target, count);
    sRelearnAnimating = sRelearnTarget != sRelearnScroll;
    sRelearnVelocity = 0;
}

static void RelearnPick(int i, int count)
{
    if (i < 0) i = 0;
    if (i >= count) i = count - 1;
    if (i == sRelearnPick)
        return;
    sRelearnPick = i;
    PlaySE(SE_SELECT);
    RelearnShowPick(count);
}

static void RelearnSend(u8 what)
{
    if (sRelearnSent != RELEARN_NONE)
        return;
    PlaySE(SE_SELECT);
    sRelearnSent = what;
}

static void RelearnKeys(int count)
{
    const CtrInput *input = CtrInput_Get();
    u16 down = input->down, held = input->held;
    int by = 0;

    if (held & (DPAD_UP | DPAD_DOWN))
    {
        if (down & (DPAD_UP | DPAD_DOWN))
            sRelearnRepeat = 20;
        else if (sRelearnRepeat && --sRelearnRepeat == 0)
        {
            sRelearnRepeat = 5;
            down |= held & (DPAD_UP | DPAD_DOWN);
        }
    }
    if (down & DPAD_UP) by = -1;
    if (down & DPAD_DOWN) by = 1;
    if (down & L_BUTTON) by = -RELEARN_PAGE;
    if (down & R_BUTTON) by = RELEARN_PAGE;
    if (by)
        RelearnPick(sRelearnPick + by, count);
    if (down & A_BUTTON)
        RelearnSend(sRelearnPick);
    else if (down & B_BUTTON)
        RelearnSend(RELEARN_CANCEL);
}

static void RelearnMotion(int count)
{
    if (sRelearnTouching)
        return;
    if (sRelearnVelocity)
    {
        sRelearnScroll += sRelearnVelocity / 16;
        sRelearnVelocity = sRelearnVelocity * 15 / 16;
        if (sRelearnScroll <= 0 || sRelearnScroll >= RelearnMaxScroll(count)
         || (sRelearnVelocity < 16 && sRelearnVelocity > -16))
            sRelearnVelocity = 0;
        sRelearnScroll = RelearnClamp(sRelearnScroll, count);
    }
    else if (sRelearnAnimating)
    {
        s32 d = sRelearnTarget - sRelearnScroll;

        sRelearnScroll += d > 3 || d < -3 ? d / 3 : d;
        sRelearnAnimating = sRelearnScroll != sRelearnTarget;
    }
}

static u8 RelearnButtonAt(int x, int y)
{
    for (int b = 0; b < RELEARNB_COUNT; ++b)
        if (Inside(x, y, RELEARN_BTN_X(b), RELEARN_BTN_Y, RELEARN_BTN_W, RELEARN_BTN_H))
            return b;
    return NO_ACTION;
}

static int RelearnRowAt(int x, int y, int count)
{
    int row;

    if (!Inside(x, y, RELEARN_LIST_X, RELEARN_LIST_Y, RELEARN_LIST_W - 8, RELEARN_LIST_H))
        return -1;
    row = (y - RELEARN_LIST_Y - 2 + sRelearnScroll) / RELEARN_ROW_H;
    return row >= 0 && row < count ? row : -1;
}

static void RelearnTouch(View *v, int count)
{
    const CtrInput *input = CtrInput_Get();

    if (input->touchActive)
    {
        int x = input->touchX, y = input->touchY;

        if (!sRelearnTouching)
        {
            sRelearnTouching = TRUE;
            sRelearnDragging = FALSE;
            sRelearnDownX = x;
            sRelearnDownY = y;
            sRelearnScroll0 = sRelearnScroll;
            sRelearnVelocity = 0;
            sRelearnAnimating = FALSE;
        }
        if (!sRelearnDragging && RelearnRowAt(sRelearnDownX, sRelearnDownY, count) >= 0
            && (y - sRelearnDownY > RELEARN_DRAG || sRelearnDownY - y > RELEARN_DRAG))
            sRelearnDragging = TRUE;
        if (sRelearnDragging)
        {
            s32 was = sRelearnScroll;

            sRelearnScroll = RelearnClamp(sRelearnScroll0 - (y - sRelearnDownY), count);
            sRelearnVelocity = (sRelearnVelocity + (sRelearnScroll - was) * 16) / 2;
        }
        else
        {
            u8 b = RelearnButtonAt(x, y);

            if (b != NO_ACTION && b == RelearnButtonAt(sRelearnDownX, sRelearnDownY))
                v->relearnPressed = b;
            v->relearnDown = RelearnRowAt(x, y, count);
        }
        sRelearnLastX = x;
        sRelearnLastY = y;
        return;
    }
    if (!sRelearnTouching)
        return;
    sRelearnTouching = FALSE;
    if (sRelearnDragging)
    {
        sRelearnDragging = FALSE;
        return;
    }
    sRelearnVelocity = 0;
    {
        u8 b = RelearnButtonAt(sRelearnLastX, sRelearnLastY);
        int row = RelearnRowAt(sRelearnLastX, sRelearnLastY, count);

        if (b != NO_ACTION && b == RelearnButtonAt(sRelearnDownX, sRelearnDownY))
            RelearnSend(b == RELEARNB_TEACH ? sRelearnPick : RELEARN_CANCEL);
        else if (sRelearnPhase != CTR_RELEARN_LIST)
            ; /* the list is only shown */
        else if (row >= 0 && row == RelearnRowAt(sRelearnDownX, sRelearnDownY, count))
        {
            if (row == sRelearnPick)
                RelearnSend(row); /* a second tap teaches it */
            else
                RelearnPick(row, count);
        }
    }
}

/* A question's buttons: NO (0, left) and YES (1, right), the game's answers 1 and 0. */
static void RelearnAskTouch(View *v)
{
    const CtrInput *input = CtrInput_Get();
    u16 down = input->down;

    if (down & A_BUTTON)
    {
        RelearnSend(0);
        return;
    }
    if (down & B_BUTTON)
    {
        RelearnSend(1);
        return;
    }
    if (input->touchActive)
    {
        u8 b = RelearnButtonAt(input->touchX, input->touchY);

        if (!sRelearnTouching)
        {
            sRelearnTouching = TRUE;
            sRelearnDownX = input->touchX;
            sRelearnDownY = input->touchY;
        }
        if (b != NO_ACTION && b == RelearnButtonAt(sRelearnDownX, sRelearnDownY))
            v->relearnPressed = b;
        sRelearnLastX = input->touchX;
        sRelearnLastY = input->touchY;
        return;
    }
    if (!sRelearnTouching)
        return;
    sRelearnTouching = FALSE;
    {
        u8 b = RelearnButtonAt(sRelearnLastX, sRelearnLastY);

        if (b != NO_ACTION && b == RelearnButtonAt(sRelearnDownX, sRelearnDownY))
            RelearnSend(b == RELEARNB_TEACH ? 0 : 1);
    }
}

/* A message: NEXT is A for it (the game's own A works too). While a
 * question prints (onlySkip) a tap only shows it whole. */
static void RelearnBusyTouch(View *v, bool8 onlySkip)
{
    const CtrInput *input = CtrInput_Get();

    if (input->touchActive)
    {
        if (!sRelearnTouching)
        {
            sRelearnTouching = TRUE;
            sRelearnDownX = input->touchX;
            sRelearnDownY = input->touchY;
        }
        if (Inside(input->touchX, input->touchY, 4, RELEARN_BTN_Y, W - 8, RELEARN_BTN_H)
         && Inside(sRelearnDownX, sRelearnDownY, 4, RELEARN_BTN_Y, W - 8, RELEARN_BTN_H))
            v->relearnPressed = RELEARNB_CANCEL;
        sRelearnLastX = input->touchX;
        sRelearnLastY = input->touchY;
        return;
    }
    if (!sRelearnTouching)
        return;
    sRelearnTouching = FALSE;
    if (Inside(sRelearnLastX, sRelearnLastY, 4, RELEARN_BTN_Y, W - 8, RELEARN_BTN_H)
     && Inside(sRelearnDownX, sRelearnDownY, 4, RELEARN_BTN_Y, W - 8, RELEARN_BTN_H))
    {
        if (CtrText_IsPrinting(7))
            CtrText_SkipPage(7);
        else if (!onlySkip)
            sPressA = TRUE;
    }
}

/* The relearner's text box, as a number: what it shows changes it. */
static u32 RelearnTextHash(void)
{
    const struct Window *win = &gWindows[7];
    const u32 *p = (const u32 *)win->tileData;
    u32 h = 2166136261u;

    if (p == NULL)
        return 0;
    for (int i = 0, n = win->window.width * win->window.height * 8; i < n; ++i)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

/* ReadView, after the move-learning screen: TRUE while the relearner is up. */
static bool8 ReadRelearn(View *v)
{
    struct Pokemon *mon;
    const u16 *moves;
    const u8 *text;
    u8 count, phase;
    bool8 ready, hold;
    u32 who;

    v->relearnPressed = NO_ACTION;
    v->relearnDown = -1;
    if (!CtrRelearn_Get(&mon, &moves, &count, &phase, &ready, &text) || count == 0)
    {
        if (sRelearnHold)
            sDexHoldKeys = TRUE; /* the buttons held until let go */
        sRelearnShown = sRelearnHold = FALSE;
        sRelearnSent = RELEARN_NONE;
        return FALSE;
    }
    who = GetMonData(mon, MON_DATA_PERSONALITY) ^ count;
    for (int i = 0; i < count; ++i)
        who = (who ^ moves[i]) * 16777619u;
    if (who != sRelearnFor)
    {
        sRelearnFor = who;
        sRelearnPick = 0;
        sRelearnScroll = sRelearnTarget = 0;
        sRelearnVelocity = 0;
        sRelearnAnimating = FALSE;
    }
    if (!sRelearnShown || phase != sRelearnPhase)
    {
        sRelearnShown = TRUE;
        sRelearnPhase = phase;
        sRelearnSent = RELEARN_NONE;
        sRelearnTouching = sRelearnDragging = FALSE;
        sRelearnRepeat = 0;
    }
    hold = phase != CTR_RELEARN_BUSY;
    if (sRelearnHold && !hold)
        sDexHoldKeys = TRUE;
    sRelearnHold = hold;
    if (sRelearnPick >= count)
        sRelearnPick = count - 1;
    if (phase == CTR_RELEARN_LIST && ready && sRelearnSent == RELEARN_NONE)
    {
        RelearnKeys(count);
        RelearnTouch(v, count);
    }
    else if (phase == CTR_RELEARN_ASK && ready && sRelearnSent == RELEARN_NONE)
        RelearnAskTouch(v);
    else if (phase == CTR_RELEARN_BUSY)
        RelearnBusyTouch(v, FALSE);
    else if (phase == CTR_RELEARN_ASK && !ready)
    {
        RelearnBusyTouch(v, TRUE);
        v->relearnPressed = NO_ACTION;
    }
    RelearnMotion(count);
    v->screen = SCREEN_RELEARN;
    v->inGame = TRUE;
    v->relearnPhase = phase;
    v->relearnCount = count;
    v->relearnPick = sRelearnPick;
    v->relearnScroll = sRelearnScroll;
    v->relearnSent = sRelearnSent != RELEARN_NONE;
    v->relearnHash = who;
    v->relearnText = phase == CTR_RELEARN_LIST ? 0 : RelearnTextHash();
    v->relearnSpecies = GetMonData(mon, MON_DATA_SPECIES);
    GetMonData(mon, MON_DATA_NICKNAME, v->name);
    v->name[POKEMON_NAME_LENGTH] = EOS;
    for (int i = 0; i < count && i < (int)ARRAY_COUNT(v->relearnMoves); ++i)
        v->relearnMoves[i] = moves[i];
    return TRUE;
}

/* ── Drawing ── */

static void DrawRelearnRow(u16 move, bool8 picked, bool8 down, int y)
{
    int x = 4, w = RELEARN_ROW_W, h = RELEARN_ROW_H - 4;
    u16 c = LearnTypeColour(move), outline = Mix(c, C_BLACK, 1, 2);
    u8 buf[24];

    if (down)
        c = Mix(c, C_BLACK, 1, 4);
    if (picked)
        FlatBox(x - 2, y - 2, w + 4, h + 4, 10, C565(0xF8, 0xD8, 0x60), 16);
    SoftBox(x, y, w, h, 8, Mix(c, C_WHITE, picked ? 2 : 1, 5), c, c, Mix(c, C_BLACK, 1, 3), 16);
    DrawStr(&sNormal, gMoveNames[move], x + 10, y + 8, C_WHITE, outline);
    DrawTypeTag(x + 112, y + 8, gBattleMoves[move].type);
    DrawStrRight(&sSmall, LearnStat("POW", gBattleMoves[move].power, buf, sizeof(buf)), x + w - 62, y + 9, C_WHITE,
                 outline);
    snprintf((char *)buf, sizeof(buf), "PP %u", gBattleMoves[move].pp);
    DrawStrRight(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), x + w - 10, y + 9, C_WHITE, outline);
}

#define RELEARN_CACHE 8
static u16 sRelearnRowCache[RELEARN_CACHE][RELEARN_LIST_W * RELEARN_ROW_H] __attribute__((aligned(32)));
static u32 sRelearnRowKey[RELEARN_CACHE], sRelearnRowUsed[RELEARN_CACHE], sRelearnRowTick;

static const u16 *RelearnRow(u16 move, bool8 picked, bool8 down)
{
    u32 key = 0x80000000u | move | (u32)picked << 16 | (u32)down << 17;
    int slot = 0;

    ++sRelearnRowTick;
    for (int i = 0; i < RELEARN_CACHE; ++i)
    {
        if (sRelearnRowKey[i] == key)
        {
            sRelearnRowUsed[i] = sRelearnRowTick;
            return sRelearnRowCache[i];
        }
        if (sRelearnRowUsed[i] < sRelearnRowUsed[slot])
            slot = i;
    }
    Target(sRelearnRowCache[slot], RELEARN_LIST_W, RELEARN_ROW_H);
    FillRect(0, 0, RELEARN_LIST_W, RELEARN_ROW_H, C_RELEARN_LIST);
    DrawRelearnRow(move, picked, down, 2);
    Target(sRelearnListCanvas, RELEARN_LIST_W, RELEARN_LIST_H);
    sRelearnRowKey[slot] = key;
    sRelearnRowUsed[slot] = sRelearnRowTick;
    return sRelearnRowCache[slot];
}

static void RelearnPutRow(const u16 *row, int top)
{
    int r0 = top < 0 ? -top : 0;
    int r1 = top + RELEARN_ROW_H > RELEARN_LIST_H ? RELEARN_LIST_H - top : RELEARN_ROW_H;

    if (r0 >= r1)
        return;
    for (int c = 0; c < RELEARN_LIST_W - 8; ++c)
        memcpy(&sRelearnListCanvas[c * RELEARN_LIST_H + RELEARN_LIST_H - top - r1],
               &row[c * RELEARN_ROW_H + RELEARN_ROW_H - r1], (size_t)(r1 - r0) * sizeof(u16));
}

static void DrawRelearnList(const View *v)
{
    int first = v->relearnScroll / RELEARN_ROW_H, track = RELEARN_LIST_H - 8;

    Target(sRelearnListCanvas, RELEARN_LIST_W, RELEARN_LIST_H);
    FillRect(0, 0, RELEARN_LIST_W, RELEARN_LIST_H, C_RELEARN_LIST);
    for (int i = first; i < v->relearnCount && i * RELEARN_ROW_H - v->relearnScroll < RELEARN_LIST_H; ++i)
        RelearnPutRow(RelearnRow(v->relearnMoves[i], i == v->relearnPick, i == v->relearnDown),
                      i * RELEARN_ROW_H + 2 - v->relearnScroll);
    if (RelearnMaxScroll(v->relearnCount) > 0)
    {
        int total = v->relearnCount * RELEARN_ROW_H + 4;
        int len = track * RELEARN_LIST_H / total, pos;

        if (len < 16) len = 16;
        pos = 4 + (track - len) * v->relearnScroll / RelearnMaxScroll(v->relearnCount);
        FlatBox(RELEARN_LIST_W - 6, 4, 4, track, 2, C565(0x10, 0x14, 0x1C), 16);
        FlatBox(RELEARN_LIST_W - 6, pos, 4, len, 2, C565(0x90, 0xA8, 0xD0), 16);
    }
    Target(sCanvas, W, H);
    for (int c = 0; c < RELEARN_LIST_W; ++c)
        memcpy(&sCanvas[(RELEARN_LIST_X + c) * H + (H - (RELEARN_LIST_Y + RELEARN_LIST_H))],
               &sRelearnListCanvas[c * RELEARN_LIST_H], RELEARN_LIST_H * sizeof(u16));
}

static void DrawRelearnButton(const View *v, u8 b)
{
    u8 buf[16];

    if (v->relearnPhase == CTR_RELEARN_BUSY)
    {
        if (b == RELEARNB_CANCEL)
            LabelButtonLevel(4, RELEARN_BTN_Y, W - 8, RELEARN_BTN_H, C_CANCEL, TRUE, v->press[b],
                             Ascii("NEXT", buf, sizeof(buf)));
        return;
    }
    if (v->relearnPhase == CTR_RELEARN_ASK)
        LabelButtonLevel(RELEARN_BTN_X(b), RELEARN_BTN_Y, RELEARN_BTN_W, RELEARN_BTN_H,
                         b == RELEARNB_CANCEL ? C_FIGHT : C_POKEMON, TRUE, v->press[b],
                         Ascii(b == RELEARNB_CANCEL ? "NO" : "YES", buf, sizeof(buf)));
    else if (b == RELEARNB_CANCEL)
        LabelButtonLevel(RELEARN_BTN_X(b), RELEARN_BTN_Y, RELEARN_BTN_W, RELEARN_BTN_H, C_CANCEL, TRUE,
                         v->press[b], Ascii("CANCEL", buf, sizeof(buf)));
    else
        LabelButtonLevel(RELEARN_BTN_X(b), RELEARN_BTN_Y, RELEARN_BTN_W, RELEARN_BTN_H, C_POKEMON, TRUE,
                         v->press[b], Ascii("TEACH", buf, sizeof(buf)));
}

static void DrawRelearn(const View *v)
{
    u8 buf[48], text[48];

    SoftBox(0, 0, W, HEADER_H, 0, C565(0x50, 0x60, 0x80), C565(0x38, 0x46, 0x60), C565(0x2C, 0x38, 0x50),
            C565(0x22, 0x2C, 0x40), 16);
    FillRect(0, HEADER_H - 1, W, 1, C_HEADER_LINE);
    {
        int x = DrawStr(&sNormal, Ascii("Teach ", buf, sizeof(buf)), 8, 5, C_WHITE, C_BLACK);

        x = DrawStr(&sNormal, v->name, x, 5, C565(0xF8, 0xD8, 0x60), C_BLACK);
        DrawStr(&sNormal, Ascii(" a move", buf, sizeof(buf)), x, 5, C_WHITE, C_BLACK);
    }
    snprintf((char *)text, sizeof(text), "%u to remember", v->relearnCount);
    DrawStrRight(&sSmall, Ascii((const char *)text, buf, sizeof(buf)), W - 8, 7, C565(0xC0, 0xCC, 0xE0), C_BLACK);
    Shadow(RELEARN_LIST_X - 2, RELEARN_LIST_Y - 2, RELEARN_LIST_W + 4, RELEARN_LIST_H + 4, 6, 3, 7);
    FlatBox(RELEARN_LIST_X - 2, RELEARN_LIST_Y - 2, RELEARN_LIST_W + 4, RELEARN_LIST_H + 4, 6,
            C565(0x48, 0x58, 0x78), 16);
    DrawRelearnList(v);
    if (v->relearnPhase != CTR_RELEARN_LIST)
    {
        /* the question or the message over the list, dimmed: the
         * relearner's own text box (its window 7), the page it is on */
        const struct Window *win = &gWindows[7];

        FlatBox(RELEARN_LIST_X - 2, RELEARN_LIST_Y - 2, RELEARN_LIST_W + 4, RELEARN_LIST_H + 4, 6, C_BLACK, 9);
        if (win->tileData != NULL && win->window.height == MSG_TILES_H && win->window.width <= BATTLE_MSG_TILES_W)
            DrawPage(win, 6, RELEARN_LIST_Y + RELEARN_LIST_H - 96, W - 12, 92);
    }
    for (int b = 0; b < RELEARNB_COUNT; ++b)
        DrawRelearnButton(v, b);
}

#define RELEARNB_RECT(b) RELEARN_BTN_X(b), RELEARN_BTN_Y, RELEARN_BTN_W + 1, RELEARN_BTN_H + 3

static bool8 RedrawRelearn(const View *a, const View *b)
{
    View same = *b;

    same.relearnPick = a->relearnPick;
    same.relearnScroll = a->relearnScroll;
    same.relearnPressed = a->relearnPressed;
    same.relearnDown = a->relearnDown;
    memcpy(same.press, a->press, sizeof(same.press));
    if (memcmp(&same, a, sizeof(same)) != 0 || (b->relearnPhase == CTR_RELEARN_BUSY && a->press[0] != b->press[0]))
        return FALSE;
    if (a->relearnPick != b->relearnPick || a->relearnScroll != b->relearnScroll || a->relearnDown != b->relearnDown)
    {
        DrawRelearnList(b);
        Dirty(RELEARN_LIST_X, RELEARN_LIST_Y, RELEARN_LIST_W, RELEARN_LIST_H);
    }
    for (int i = 0; i < RELEARNB_COUNT; ++i)
        if (a->press[i] != b->press[i] && b->relearnPhase != CTR_RELEARN_BUSY)
        {
            Restore(RELEARNB_RECT(i));
            DrawRelearnButton(b, i);
        }
    return TRUE;
}

/* ── The top card: the move picked, and the four known ── */

static void DrawRelearnKnown(u16 move, u8 pp, u8 maxPP, int x, int y, int w)
{
    u8 buf[16];

    if (move == MOVE_NONE)
    {
        FlatBox(x, y, w, 20, 7, C_WHITE, 3);
        return;
    }
    {
        u16 c = LearnTypeColour(move), outline = Mix(c, C_BLACK, 1, 2);

        SoftBox(x, y, w, 20, 7, Mix(c, C_WHITE, 1, 4), c, c, Mix(c, C_BLACK, 1, 4), 16);
        DrawStr(&sSmall, gMoveNames[move], x + 8, y + 4, C_WHITE, outline);
        snprintf((char *)buf, sizeof(buf), "PP %u/%u", pp, maxPP);
        DrawStrRight(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), x + w - 8, y + 4, C_WHITE, outline);
    }
}

static void DrawRelearnCard(struct Pokemon *mon, u16 move)
{
    const int px = 166, pw = TOPCARD_W - px - 6;
    u16 tc = DrawLearnMon(mon);
    u8 buf[24];
    int full = 0;

    FlatBox(px - 4, 6, pw + 4, 228, 10, C_BLACK, 7);
    DrawLearnDetail(move, px, 12, pw - 4, "TEACH", C565(0x38, 0x98, 0x40), 4);
    FillRect(px + 4, 120, pw - 12, 1, Mix(tc, C_WHITE, 1, 2));
    for (int i = 0; i < MAX_MON_MOVES; ++i)
        if (GetMonData(mon, MON_DATA_MOVE1 + i) != MOVE_NONE)
            ++full;
    DrawStr(&sSmall, Ascii(full == MAX_MON_MOVES ? "KNOWS (full)" : "KNOWS", buf, sizeof(buf)),
            px + 8, 125, C565(0xC8, 0xD4, 0xE4), C_WHITE_SHADOW);
    for (int i = 0; i < MAX_MON_MOVES; ++i)
    {
        u16 m = GetMonData(mon, MON_DATA_MOVE1 + i);

        DrawRelearnKnown(m, GetMonData(mon, MON_DATA_PP1 + i),
                         m ? CalculatePPWithBonus(m, GetMonData(mon, MON_DATA_PP_BONUSES), i) : 0,
                         px + 2, 141 + i * 23, pw - 8);
    }
}

static bool8 RelearnCardFrame(void)
{
    struct Pokemon *mon;
    const u16 *moves;
    u8 count;
    bool8 ready;
    u32 hash;

    const u8 *text;
    u8 phase;

    if (!CtrRelearn_Get(&mon, &moves, &count, &phase, &ready, &text) || count == 0 || !sRelearnShown
     || phase != CTR_RELEARN_LIST)
        return FALSE;
    hash = 0x2E1B7C93u ^ sRelearnFor ^ (u32)sRelearnPick << 24;
    for (int i = 0; i < MAX_MON_MOVES; ++i)
        hash = (hash ^ GetMonData(mon, MON_DATA_MOVE1 + i)) * 16777619u;
    if (sCardKind != CARD_RELEARN || hash != sCardHash)
    {
        Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
        DrawRelearnCard(mon, moves[sRelearnPick < count ? sRelearnPick : 0]);
        Target(sCanvas, W, H);
        CardShow(CTR_CARD_PLAIN);
        sCardKind = CARD_RELEARN;
        sCardHash = hash;
    }
    return TRUE;
}
