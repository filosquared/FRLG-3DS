/*
 * The game's summary screen on the touch screen (included by
 * 3ds_frlg_bottom.c, after the game's party menu).
 *
 * The top screen stays the game's own summary; the bottom one works it:
 *
 *  - INFO, SKILLS and MOVES as tabs, to go straight to a page;
 *  - on INFO and SKILLS the party as small cards, to go straight to a
 *    Pokémon (from the PC boxes, PREV and NEXT);
 *  - on MOVES the four moves as rows in their types' colours: a tap opens
 *    the move's details there; on the details a tap moves the cursor, SWAP
 *    picks the move up and a tap on another puts it there;
 *  - PREV, NEXT and CLOSE (BACK on the details).
 *
 * Everything is done by pressing the game's own keys one at a time while the
 * screen takes them (CtrSummary_Get in pokemon_summary_screen.c reports the
 * page, the Pokémon and the cursor), so the game's buttons keep working too.
 */

#define SUM_TAB_Y (HEADER_H + 4)
#define SUM_TAB_H 28
#define SUM_TAB_W ((W - 8 - 2 * 4) / 3)
#define SUM_TAB_X(i) (4 + (i) * (SUM_TAB_W + 4))
#define SUM_MID_Y (SUM_TAB_Y + SUM_TAB_H + 6)
#define SUM_CELL_W SUM_TAB_W
#define SUM_CELL_H 50
#define SUM_CELL_X(i) (4 + ((i) % 3) * (SUM_CELL_W + 4))
#define SUM_CELL_Y(i) (SUM_MID_Y + ((i) / 3) * (SUM_CELL_H + 4))
#define SUM_ROW_H 25
#define SUM_ROW_Y(i) (SUM_MID_Y + (i) * (SUM_ROW_H + 3))
#define SUM_BTN_Y (SUM_MID_Y + 2 * (SUM_CELL_H + 4) + 2)
#define SUM_BTN_H (H - 4 - SUM_BTN_Y)

/* press slots: the bottom buttons 0-2, the tabs 3-5 */
enum { SUMB_0, SUMB_1, SUMB_2, SUMB_TAB };

/* what a point is on */
#define SUM_AT_BTN 0x10  /* | button */
#define SUM_AT_TAB 0x20  /* | page */
#define SUM_AT_MON 0x40  /* | party slot */
#define SUM_AT_MOVE 0x80 /* | move */

#define SUM_NONE 0xFF
#define SUM_STEPS_MAX 20

static bool8 sSumShown;
static u8 sSumGoPage = SUM_NONE, sSumGoMon = SUM_NONE, sSumGoMove = SUM_NONE;
static bool8 sSumGoA;     /* A once the cursor is where it should be (a swap) */
static bool8 sSumPressed; /* a key went last frame: let it go first */
static u8 sSumSteps;
static u8 sSumDown = SUM_NONE, sSumTouchAt = SUM_NONE;
static bool8 sSumTouching;

static bool8 SumOnMoves(u8 page)
{
    return page == PSS_PAGE_MOVES || page == PSS_PAGE_MOVES_INFO;
}

static u8 SumTabOf(u8 page)
{
    return page == PSS_PAGE_MOVES_INFO ? PSS_PAGE_MOVES : page;
}

static void SumStop(void)
{
    sSumGoPage = sSumGoMon = sSumGoMove = SUM_NONE;
    sSumGoA = FALSE;
    sSumSteps = 0;
}

static u8 SumAt(const View *v, int x, int y)
{
    for (int i = 0; i < 3; ++i)
        if (!v->sumEgg && Inside(x, y, SUM_TAB_X(i), SUM_TAB_Y, SUM_TAB_W, SUM_TAB_H))
            return SUM_AT_TAB | i;
    if (SumOnMoves(v->sumPage))
    {
        for (int i = 0; i < MAX_MON_MOVES; ++i)
            if (v->moves[i] != MOVE_NONE && Inside(x, y, 4, SUM_ROW_Y(i), W - 8, SUM_ROW_H))
                return SUM_AT_MOVE | i;
    }
    else if (v->sumParty)
    {
        for (int i = 0; i < v->sumCount && i < PARTY_SIZE; ++i)
            if (Inside(x, y, SUM_CELL_X(i), SUM_CELL_Y(i), SUM_CELL_W, SUM_CELL_H))
                return SUM_AT_MON | i;
    }
    {
        int n = v->sumPage == PSS_PAGE_MOVES_INFO && v->sumSwapping ? 1 : v->sumPage == PSS_PAGE_MOVES_INFO ? 2 : 3;
        int w = (W - 8 - (n - 1) * 4) / n;

        for (int i = 0; i < n; ++i)
            if (Inside(x, y, 4 + i * (w + 4), SUM_BTN_Y, w, SUM_BTN_H))
                return SUM_AT_BTN | i;
    }
    return SUM_NONE;
}

static void SumChoose(const View *v, u8 at)
{
    u8 what = at & 0xF0, i = at & 0x0F;

    if (at == SUM_NONE)
        return;
    SumStop();
    if (at & SUM_AT_MOVE)
    {
        sSumGoPage = PSS_PAGE_MOVES_INFO;
        sSumGoMove = at & 0x7F;
        if (v->sumPage == PSS_PAGE_MOVES_INFO && v->sumSwapping)
            sSumGoA = TRUE; /* put the move picked up here */
        return;
    }
    switch (what)
    {
    case SUM_AT_TAB:
        sSumGoPage = i;
        break;
    case SUM_AT_MON:
        sSumGoMon = i;
        break;
    case SUM_AT_BTN:
        if (v->sumPage == PSS_PAGE_MOVES_INFO)
        {
            if (v->sumSwapping || i == 1)
                sPressKeys |= B_BUTTON; /* CANCEL the swap, or BACK */
            else
                sPressKeys |= A_BUTTON; /* SWAP: pick the move up */
            sSumPressed = TRUE;
        }
        else
        {
            sPressKeys |= i == 0 ? DPAD_UP : i == 1 ? DPAD_DOWN : B_BUTTON;
            sSumPressed = TRUE;
        }
        break;
    }
}

/* One of the game's keys toward where the touch screen asked to go. */
static u16 SumStep(const View *v)
{
    u8 page = v->sumPage;

    if (sSumGoPage != SUM_NONE && page != sSumGoPage)
    {
        if (page == PSS_PAGE_MOVES_INFO)
            return B_BUTTON;
        if (sSumGoPage == PSS_PAGE_MOVES_INFO)
            return page == PSS_PAGE_MOVES ? A_BUTTON : DPAD_RIGHT;
        return sSumGoPage > page ? DPAD_RIGHT : DPAD_LEFT;
    }
    sSumGoPage = SUM_NONE;
    if (sSumGoMon != SUM_NONE && v->sumIndex != sSumGoMon)
        return sSumGoMon > v->sumIndex ? DPAD_DOWN : DPAD_UP;
    sSumGoMon = SUM_NONE;
    if (sSumGoMove != SUM_NONE && page == PSS_PAGE_MOVES_INFO && v->sumCursor != sSumGoMove)
        return sSumGoMove > v->sumCursor ? DPAD_DOWN : DPAD_UP;
    sSumGoMove = SUM_NONE;
    if (sSumGoA && page == PSS_PAGE_MOVES_INFO)
    {
        sSumGoA = FALSE;
        return A_BUTTON;
    }
    SumStop();
    return 0;
}

static void SumTouch(View *v)
{
    const CtrInput *input = CtrInput_Get();

    if (input->touchActive)
    {
        u8 at = SumAt(v, input->touchX, input->touchY);

        if (!sSumTouching)
            sSumTouchAt = at;
        sSumTouching = TRUE;
        sSumDown = at == sSumTouchAt ? at : SUM_NONE;
        return;
    }
    if (!sSumTouching)
        return;
    sSumTouching = FALSE;
    if (sSumDown != SUM_NONE)
    {
        PlaySE(SE_SELECT);
        SumChoose(v, sSumDown);
    }
    sSumDown = SUM_NONE;
}

/* ReadView, after the game's party menu: TRUE while the summary is up. */
static bool8 ReadSummary(View *v)
{
    struct Pokemon *mon;
    u8 page, index, count, cursor;
    bool8 party, swapping, ready;

    if (!CtrSummary_Get(&mon, &page, &index, &count, &party, &cursor, &swapping, &ready))
    {
        if (sSumShown)
            SumStop();
        sSumShown = FALSE;
        return FALSE;
    }
    if (!sSumShown)
    {
        sSumShown = TRUE;
        SumStop();
        sSumTouching = FALSE;
        sSumDown = SUM_NONE;
    }
    v->screen = SCREEN_SUMMARY;
    v->inGame = TRUE;
    v->sumPage = page;
    v->sumIndex = index;
    v->sumCount = count;
    v->sumParty = party;
    v->sumCursor = cursor;
    v->sumSwapping = swapping;
    v->sumEgg = GetMonData(mon, MON_DATA_IS_EGG);
    v->sumLevel = GetMonData(mon, MON_DATA_LEVEL);
    GetMonData(mon, MON_DATA_NICKNAME, v->sumName);
    StringGet_Nickname(v->sumName);
    for (int i = 0; i < MAX_MON_MOVES; ++i)
    {
        v->moves[i] = v->sumEgg ? MOVE_NONE : GetMonData(mon, MON_DATA_MOVE1 + i);
        v->pp[i] = GetMonData(mon, MON_DATA_PP1 + i);
        v->maxPP[i] = v->moves[i] ? CalculatePPWithBonus(v->moves[i], GetMonData(mon, MON_DATA_PP_BONUSES), i) : 0;
    }
    if (party)
        ReadParty(v);
    v->iconFrame = (sFrame / 16) & 1;
    if (ready && !sSumPressed && (sSumGoPage != SUM_NONE || sSumGoMon != SUM_NONE || sSumGoMove != SUM_NONE || sSumGoA))
    {
        u16 key = ++sSumSteps > SUM_STEPS_MAX ? 0 : SumStep(v);

        if (key)
        {
            sPressKeys |= key;
            sSumPressed = TRUE;
        }
        else
            SumStop();
    }
    else
        sSumPressed = FALSE;
    SumTouch(v);
    v->sumDown = sSumDown;
    v->sumPressed = sSumDown == SUM_NONE ? NO_ACTION
                  : (sSumDown & 0xF0) == SUM_AT_BTN ? (sSumDown & 0x0F)
                  : (sSumDown & 0xF0) == SUM_AT_TAB ? SUMB_TAB + (sSumDown & 0x0F) : NO_ACTION;
    return TRUE;
}

/* ── Drawing ── */

static void DrawSumMove(const View *v, int i)
{
    int y = SUM_ROW_Y(i), x = 4, w = W - 8, h = SUM_ROW_H;
    u16 move = v->moves[i];
    bool8 cursor = v->sumPage == PSS_PAGE_MOVES_INFO && v->sumCursor == i;
    bool8 down = v->sumDown == (SUM_AT_MOVE | i);
    u8 buf[24];

    if (move == MOVE_NONE)
    {
        FlatBox(x, y, w, h, 8, C_WHITE, 3);
        return;
    }
    {
        u16 c = LearnTypeColour(move), outline = Mix(c, C_BLACK, 1, 2);

        if (down)
            c = Mix(c, C_BLACK, 1, 4);
        if (cursor)
            FlatBox(x - 2, y - 2, w + 4, h + 4, 9, v->sumSwapping ? C565(0x60, 0xC0, 0xF8) : C565(0xF8, 0xD8, 0x60), 16);
        SoftBox(x, y, w, h, 8, Mix(c, C_WHITE, 1, 4), c, c, Mix(c, C_BLACK, 1, 3), 16);
        DrawStr(&sNormal, gMoveNames[move], x + 10, y + 5, C_WHITE, outline);
        DrawTypeTag(x + 150, y + 6, gBattleMoves[move].type);
        snprintf((char *)buf, sizeof(buf), "PP %u/%u", v->pp[i], v->maxPP[i]);
        DrawStrRight(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), x + w - 10, y + 6, C_WHITE, outline);
    }
}

static void DrawSumCell(const View *v, int i)
{
    int x = SUM_CELL_X(i), y = SUM_CELL_Y(i);
    const MonView *m = &v->party[i];
    bool8 shown = i == v->sumIndex, down = v->sumDown == (SUM_AT_MON | i);
    u8 buf[16];

    if (m->species == SPECIES_NONE)
        return;
    if (shown)
        FlatBox(x - 2, y - 2, SUM_CELL_W + 4, SUM_CELL_H + 4, 10, C565(0xF8, 0xD8, 0x60), 16);
    SoftBox(x, y, SUM_CELL_W, SUM_CELL_H, 8, down ? C565(0x58, 0x68, 0x88) : C565(0x70, 0x84, 0xA8),
            C565(0x50, 0x60, 0x80), C565(0x44, 0x52, 0x70), C565(0x38, 0x44, 0x5C), 16);
    DrawIcon(m, x + 2, y + 9, m->isEgg || m->hp == 0 ? 0 : v->iconFrame);
    DrawStr(&sSmall, m->name, x + 36, y + 8, C_WHITE, C_BLACK);
    if (!m->isEgg)
    {
        snprintf((char *)buf, sizeof(buf), "Lv%u", (unsigned)m->level);
        DrawStr(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), x + 36, y + 26, C565(0xC0, 0xCC, 0xE0), C_BLACK);
    }
}

static void DrawSumButtons(const View *v)
{
    static const char *const pageLabels[3] = { "INFO", "SKILLS", "MOVES" };
    u8 buf[16];
    int n;
    const char *labels[3];
    u16 colours[3];

    for (int i = 0; i < 3; ++i)
    {
        bool8 on = SumTabOf(v->sumPage) == i;
        int x = SUM_TAB_X(i);

        if (on)
            FlatBox(x - 2, SUM_TAB_Y - 2, SUM_TAB_W + 4, SUM_TAB_H + 4, 9, C565(0xF8, 0xD8, 0x60), 16);
        LabelButtonLevel(x, SUM_TAB_Y, SUM_TAB_W, SUM_TAB_H, on ? C_RUN : C_CANCEL, !v->sumEgg,
                         v->press[SUMB_TAB + i], Ascii(pageLabels[i], buf, sizeof(buf)));
    }
    if (v->sumPage == PSS_PAGE_MOVES_INFO && v->sumSwapping)
    {
        n = 1;
        labels[0] = "CANCEL";
        colours[0] = C_CANCEL;
    }
    else if (v->sumPage == PSS_PAGE_MOVES_INFO)
    {
        n = 2;
        labels[0] = "SWAP";
        colours[0] = C_BAG;
        labels[1] = "BACK";
        colours[1] = C_CANCEL;
    }
    else
    {
        n = 3;
        labels[0] = "PREV";
        labels[1] = "NEXT";
        labels[2] = "CLOSE";
        colours[0] = colours[1] = C_RUN;
        colours[2] = C_CANCEL;
    }
    {
        int w = (W - 8 - (n - 1) * 4) / n;

        for (int i = 0; i < n; ++i)
            LabelButtonLevel(4 + i * (w + 4), SUM_BTN_Y, w, SUM_BTN_H, colours[i],
                             v->sumCount > 1 || n != 3 || i == 2, v->press[i], Ascii(labels[i], buf, sizeof(buf)));
    }
}

static void DrawSummary(const View *v)
{
    u8 buf[48];

    SoftBox(0, 0, W, HEADER_H, 0, C565(0x50, 0x60, 0x80), C565(0x38, 0x46, 0x60), C565(0x2C, 0x38, 0x50),
            C565(0x22, 0x2C, 0x40), 16);
    FillRect(0, HEADER_H - 1, W, 1, C_HEADER_LINE);
    {
        int x = DrawStr(&sNormal, v->sumName, 8, 5, C565(0xF8, 0xD8, 0x60), C_BLACK);

        if (!v->sumEgg)
        {
            snprintf((char *)buf, sizeof(buf), "  Lv%u", (unsigned)v->sumLevel);
            DrawStr(&sNormal, Ascii((const char *)buf, buf, sizeof(buf)), x, 5, C_WHITE, C_BLACK);
        }
        if (v->sumPage == PSS_PAGE_MOVES_INFO && v->sumSwapping)
            DrawStrRight(&sSmall, Ascii("Tap where it goes.", buf, sizeof(buf)), W - 8, 6, C565(0x90, 0xD8, 0xF8), C_BLACK);
        else if (v->sumCount > 1)
        {
            snprintf((char *)buf, sizeof(buf), "%u/%u", (unsigned)v->sumIndex + 1, (unsigned)v->sumCount);
            DrawStrRight(&sSmall, Ascii((const char *)buf, buf, sizeof(buf)), W - 8, 6, C565(0xC0, 0xCC, 0xE0), C_BLACK);
        }
    }
    if (SumOnMoves(v->sumPage))
    {
        for (int i = 0; i < MAX_MON_MOVES; ++i)
            DrawSumMove(v, i);
    }
    else if (v->sumParty)
    {
        for (int i = 0; i < v->sumCount && i < PARTY_SIZE; ++i)
            DrawSumCell(v, i);
    }
    else
        DrawLabel(&sSmall, Ascii("PREV and NEXT go through the box.", buf, sizeof(buf)), W / 2,
                  SUM_MID_Y + SUM_CELL_H, 1, C565(0xC0, 0xCC, 0xE0), C_BLACK);
    DrawSumButtons(v);
}

static bool8 RedrawSummary(const View *a, const View *b)
{
    View same = *b;

    memcpy(same.press, a->press, sizeof(same.press));
    same.sumPressed = a->sumPressed;
    if (memcmp(&same, a, sizeof(same)) != 0)
        return FALSE;
    if (memcmp(a->press, b->press, sizeof(a->press)) != 0)
    {
        Restore(0, SUM_TAB_Y - 3, W, SUM_TAB_H + 6);
        Restore(0, SUM_BTN_Y - 3, W, H - SUM_BTN_Y + 3);
        DrawSumButtons(b);
    }
    return TRUE;
}
