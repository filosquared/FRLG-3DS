/*
 * The touch Pokédex (included by 3ds_frlg_bottom.c, which owns the canvas,
 * the fonts and the shapes used here).
 *
 * POKéDEX on the touch panel opens it in place of the game's own: a list of
 * the Pokémon (Kanto's, or the National Pokédex once it is had), each with
 * its icon, number and name and a Poké Ball for those caught, and a page per
 * Pokémon with its category, types, height, weight and entry. The top
 * screen shows the Pokédex device with the Pokémon picked in its window
 * (3ds_frlg_dex_top.c). The field waits: the game is given no buttons while
 * it is open (CtrBottom_HoldsKeys).
 *
 * The list scrolls under the finger and runs on after a flick; the D-pad
 * moves the pick (L and R a page at a time), A opens its page, B goes back.
 * On a page, left and right (or a swipe) go to the next Pokémon seen.
 */

enum { DEX_LIST, DEX_INFO };
enum { DEXB_INFO, DEXB_FILTER, DEXB_DEX, DEXB_CLOSE, DEXB_COUNT };
enum { DEXI_PREV, DEXI_NEXT, DEXI_CRY, DEXI_BACK, DEXI_COUNT };

/* The list: a panel on the left, rows of ROW_H, the buttons on the right. */
#define DEX_LIST_X 6
#define DEX_LIST_Y (HEADER_H + 6)
#define DEX_LIST_W 210
#define DEX_LIST_H 204
#define DEX_ROW_H 34
#define DEX_ROW_W (DEX_LIST_W - 12)
#define DEX_SIDE_X (DEX_LIST_X + DEX_LIST_W + 8)
#define DEX_SIDE_W (W - 4 - DEX_SIDE_X)
#define DEX_SIDE_H 44
#define DEX_SIDE_Y(b) (HEADER_H + 4 + (b) * (DEX_SIDE_H + 7))
/* The page: a card, the buttons under it. */
#define DEX_CARD_X 4
#define DEX_CARD_Y (HEADER_H + 4)
#define DEX_CARD_W (W - 8)
#define DEX_CARD_H 164
#define DEX_PAGE_BW 73
#define DEX_PAGE_BH 40
#define DEX_PAGE_BX(b) (4 + (b) * (DEX_PAGE_BW + 6))
#define DEX_PAGE_BY (DEX_CARD_Y + DEX_CARD_H + 6)
/* A drag past this is a scroll, not a tap; a swipe on a page past SWIPE. */
#define DEX_DRAG 6
#define DEX_SWIPE 40
#define DEX_PAGE_ROWS (DEX_LIST_H / DEX_ROW_H)

static bool8 sDexFresh;
static u8 sDexPage;
static bool8 sDexNational, sDexOwnedOnly;
static u16 sDexList[NATIONAL_DEX_COUNT];
static u16 sDexCount;
static bool8 sDexListMade;
static u16 sDexCursor;
/* The list's scroll in pixels, where it is heading (the pick kept in view),
 * and a flick's speed in 16ths of a pixel a frame. */
static s32 sDexScroll, sDexTarget;
static bool8 sDexAnimating;
static s32 sDexVelocity;
/* The finger: where it went down, the scroll then, whether it drags. */
static bool8 sDexTouching, sDexDragging;
static s16 sDexDownX, sDexDownY, sDexLastX, sDexLastY;
static s32 sDexScroll0;
/* After it closes, the game gets no buttons until all are let go: the B
 * that closed it doesn't reach the field. */
static u8 sDexRepeat;
/* The list panel drawn on its own, then put in the canvas. */
static u16 sDexListCanvas[DEX_LIST_W * DEX_LIST_H] __attribute__((aligned(32)));
static void DexForgetRows(void);

static u16 DexLast(void)
{
    return sDexNational ? NATIONAL_DEX_COUNT : KANTO_DEX_COUNT;
}

static bool8 DexSeen(u16 n)
{
    return n != 0 && GetSetPokedexFlag(n, FLAG_GET_SEEN);
}

static bool8 DexOwned(u16 n)
{
    return n != 0 && GetSetPokedexFlag(n, FLAG_GET_CAUGHT);
}

/* The list: every number up to the last one seen, or only those caught. */
static void DexMakeList(void)
{
    u16 last = 0;

    sDexCount = 0;
    for (u16 n = 1; n <= DexLast(); ++n)
        if (DexSeen(n))
            last = n;
    for (u16 n = 1; n <= last; ++n)
        if (!sDexOwnedOnly || DexOwned(n))
            sDexList[sDexCount++] = n;
    if (sDexCursor >= sDexCount)
        sDexCursor = sDexCount ? sDexCount - 1 : 0;
    sDexListMade = TRUE;
}

static s32 DexMaxScroll(void)
{
    s32 max = (s32)sDexCount * DEX_ROW_H + 4 - DEX_LIST_H;

    return max > 0 ? max : 0;
}

static s32 DexClamp(s32 scroll)
{
    s32 max = DexMaxScroll();

    return scroll < 0 ? 0 : scroll > max ? max : scroll;
}

/* The pick brought into view, sliding there. */
static void DexShowCursor(void)
{
    s32 top = (s32)sDexCursor * DEX_ROW_H, target = sDexScroll;

    if (top < target + 2)
        target = top - 2;
    else if (top + DEX_ROW_H > target + DEX_LIST_H - 2)
        target = top + DEX_ROW_H - DEX_LIST_H + 2;
    sDexTarget = DexClamp(target);
    sDexAnimating = sDexTarget != sDexScroll;
    sDexVelocity = 0;
}

static u16 DexPicked(void)
{
    return sDexCount ? sDexList[sDexCursor] : 0;
}

static void OpenDex(void)
{
    sShowBag = FALSE;
    sShowDex = TRUE;
    sDexFresh = TRUE;
    sShowMap = FALSE;
    sShowOptions = FALSE;
}

static void CloseDex(void)
{
    sShowDex = FALSE;
    sDexHoldKeys = TRUE;
    sDexTouching = sDexDragging = FALSE;
}

static void DexOpenPage(void)
{
    u16 n = DexPicked();

    if (!DexSeen(n))
        return;
    sDexPage = DEX_INFO;
    PlayCry_Normal(NationalPokedexNumToSpecies(n), 0);
}

/* On a page: the next or the previous Pokémon seen in the list. */
static void DexStep(int dir)
{
    for (int i = (int)sDexCursor + dir; i >= 0 && i < sDexCount; i += dir)
        if (DexSeen(sDexList[i]))
        {
            sDexCursor = i;
            DexShowCursor();
            if (sDexPage == DEX_INFO)
                PlayCry_Normal(NationalPokedexNumToSpecies(sDexList[i]), 0);
            return;
        }
}

static void DexMove(int by)
{
    int c = (int)sDexCursor + by;

    if (!sDexCount)
        return;
    if (c < 0) c = 0;
    if (c >= sDexCount) c = sDexCount - 1;
    sDexCursor = c;
    DexShowCursor();
}

static void DexToggleFilter(void)
{
    u16 n = DexPicked();

    sDexOwnedOnly = !sDexOwnedOnly;
    DexMakeList();
    /* stays on the same Pokémon if it is still listed */
    sDexCursor = 0;
    for (u16 i = 0; i < sDexCount; ++i)
        if (sDexList[i] >= n)
        {
            sDexCursor = i;
            break;
        }
    sDexScroll = sDexTarget = DexClamp((s32)sDexCursor * DEX_ROW_H - DEX_LIST_H / 2);
    DexShowCursor();
}

static void DexToggleNational(void)
{
    sDexNational = !sDexNational;
    DexMakeList();
    DexShowCursor();
}

/* ── Reading ── */

/* The buttons: D-pad (held: repeated), L/R a page, A, B, START. */
static void DexKeys(const CtrInput *input)
{
    u16 down = input->down, held = input->held;
    int dir = 0;

    if (down & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT))
        sDexRepeat = 18;
    else if ((held & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT)) && --sDexRepeat == 0)
    {
        sDexRepeat = 4;
        down |= held & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT);
    }
    if (sDexPage == DEX_INFO)
    {
        if (down & (DPAD_LEFT | DPAD_UP)) dir = -1;
        if (down & (DPAD_RIGHT | DPAD_DOWN)) dir = 1;
        if (dir)
            DexStep(dir);
        if (down & A_BUTTON)
            PlayCry_Normal(NationalPokedexNumToSpecies(DexPicked()), 0);
        if (down & B_BUTTON)
            sDexPage = DEX_LIST;
        if (down & START_BUTTON)
            CloseDex();
        return;
    }
    if (down & DPAD_UP) DexMove(-1);
    if (down & DPAD_DOWN) DexMove(1);
    if (down & (DPAD_LEFT | L_BUTTON)) DexMove(-DEX_PAGE_ROWS);
    if (down & (DPAD_RIGHT | R_BUTTON)) DexMove(DEX_PAGE_ROWS);
    if (down & A_BUTTON)
        DexOpenPage();
    if (down & (B_BUTTON | START_BUTTON))
        CloseDex();
}

/* The scroll's motion: a flick running down, or the slide to the pick. */
static void DexMotion(void)
{
    if (sDexTouching)
        return;
    if (sDexVelocity)
    {
        sDexScroll += sDexVelocity / 16;
        sDexVelocity = sDexVelocity * 15 / 16;
        if (sDexScroll <= 0 || sDexScroll >= DexMaxScroll() || (sDexVelocity < 16 && sDexVelocity > -16))
            sDexVelocity = 0;
        sDexScroll = DexClamp(sDexScroll);
    }
    else if (sDexAnimating)
    {
        s32 d = sDexTarget - sDexScroll;

        sDexScroll += d > 3 || d < -3 ? d / 3 : d;
        sDexAnimating = sDexScroll != sDexTarget;
    }
}

static void ReadDex(View *v)
{
    if (sDexFresh)
    {
        sDexFresh = FALSE;
        sDexPage = DEX_LIST;
        if (!IsNationalPokedexEnabled())
            sDexNational = FALSE;
        DexMakeList();
        DexForgetRows();
        sDexScroll = sDexTarget = DexClamp((s32)sDexCursor * DEX_ROW_H - DEX_LIST_H / 2);
        sDexAnimating = FALSE;
        sDexVelocity = 0;
        sDexRepeat = 0;
    }
    DexKeys(CtrInput_Get());
    DexMotion();
    v->screen = SCREEN_DEX;
    v->dexPage = sDexPage;
    v->dexNational = sDexNational;
    v->dexNationalOn = IsNationalPokedexEnabled();
    v->dexOwnedOnly = sDexOwnedOnly;
    v->dexCount = sDexCount;
    v->dexCursor = sDexCursor;
    v->dexScroll = sDexScroll;
    v->dexSeen = sDexNational ? GetNationalPokedexCount(FLAG_GET_SEEN) : GetKantoPokedexCount(FLAG_GET_SEEN);
    v->dexOwned = sDexNational ? GetNationalPokedexCount(FLAG_GET_CAUGHT) : GetKantoPokedexCount(FLAG_GET_CAUGHT);
    v->dexPressed = NO_ACTION;
    v->dexRowDown = -1;
    v->iconFrame = 0;
    v->enabled = 0;
    v->partyOn = FALSE;
}

/* ── Drawing ── */

/* "No.025", in the game's digits. */
static const u8 *DexNumber(u16 n, u8 *buf)
{
    Ascii("No.", buf, 4);
    buf[3] = CHAR_0 + n / 100;
    buf[4] = CHAR_0 + n / 10 % 10;
    buf[5] = CHAR_0 + n % 10;
    buf[6] = EOS;
    return buf;
}

/* "POKéMON" after the category, as the game writes it. */
static const u8 *DexCategory(u16 n, u8 *buf, int size)
{
    const u8 *cat = gPokedexEntries[n].categoryName;
    int i = 0;

    while (*cat != EOS && i < size - 10)
        buf[i++] = *cat++;
    buf[i++] = CHAR_SPACE;
    Ascii("POK", buf + i, 4);
    i += 3;
    buf[i++] = CHAR_e_ACUTE;
    Ascii("MON", buf + i, 4);
    return buf;
}

/* A small Poké Ball: caught. */
static void DexBall(int x, int y)
{
    FlatBox(x, y, 13, 13, 6, C565(0x20, 0x20, 0x28), 16);
    SoftBox(x + 1, y + 1, 11, 11, 5, C565(0xF8, 0x70, 0x60), C_BALL_RED, C_WHITE, C565(0xD0, 0xD0, 0xD8), 16);
    FillRect(x + 1, y + 6, 11, 1, C565(0x20, 0x20, 0x28));
    FlatBox(x + 4, y + 4, 5, 5, 2, C565(0x20, 0x20, 0x28), 16);
    FlatBox(x + 5, y + 5, 3, 3, 1, C_WHITE, 16);
}

static void DrawDexHeader(const View *v)
{
    u8 buf[16];
    int x;

    SoftBox(0, 0, W, HEADER_H, 0, C565(0xE8, 0x58, 0x48), C565(0xD0, 0x38, 0x30), C565(0xB8, 0x28, 0x24),
            C565(0x98, 0x1C, 0x1C), 16);
    FillRect(0, HEADER_H - 1, W, 1, C565(0xF8, 0x98, 0x88));
    FlatBox(0, HEADER_H, W, 2, 0, C_BLACK, 6);
    x = DrawStr(&sNormal, gText_MenuPokedex, 8, 5, C_WHITE, C565(0x60, 0x10, 0x10));
    if (v->dexNationalOn)
        DrawStr(&sSmall, Ascii(v->dexNational ? "NATIONAL" : "KANTO", buf, sizeof(buf)), x + 8, 6,
                C565(0xF8, 0xD0, 0xC8), C565(0x60, 0x10, 0x10));
    DrawNumber(&sNormal, v->dexOwned, W - 8, 5, C_WHITE, C565(0x60, 0x10, 0x10));
    x = W - 8 - NumberWidth(&sNormal, v->dexOwned) - 4;
    DrawStrRight(&sSmall, Ascii("OWN", buf, sizeof(buf)), x, 6, C565(0xF8, 0xD0, 0xC8), C565(0x60, 0x10, 0x10));
    x -= StrWidth(&sSmall, buf) + 12;
    DrawNumber(&sNormal, v->dexSeen, x, 5, C_WHITE, C565(0x60, 0x10, 0x10));
    x -= NumberWidth(&sNormal, v->dexSeen) + 4;
    DrawStrRight(&sSmall, Ascii("SEEN", buf, sizeof(buf)), x, 6, C565(0xF8, 0xD0, 0xC8), C565(0x60, 0x10, 0x10));
}

/* The list's backdrop, behind the rows. */
#define C_DEX_LIST C565(0x22, 0x2A, 0x38)

/* One row, drawn at y (its card; the pick's ring two pixels round it). */
static void DrawDexRow(u16 n, bool8 picked, bool8 down, int y)
{
    bool8 seen = DexSeen(n);
    int x = 4, w = DEX_ROW_W, h = DEX_ROW_H - 4;
    u8 buf[16];

    if (picked)
    {
        FlatBox(x - 2, y - 2, w + 4, h + 4, 9, C_RING_GLOW, 16);
        FlatBox(x - 1, y - 1, w + 2, h + 2, 8, C_WHITE, 16);
    }
    if (seen)
        CardFace(x, y, w, h, down ? C_BUTTON_DOWN : picked ? C565(0xF0, 0xF8, 0xFF) : C_CARD,
                 picked ? C565(0xB8, 0xD8, 0xF8) : C_CARD_SHADE);
    else
        CardFace(x, y, w, h, Mix(C_CARD_EMPTY, C_WHITE, 1, 8), C_CARD_EMPTY);
    DrawStr(&sSmall, DexNumber(n, buf), x + 40, y + 2, seen ? C_TEXT_OFF : C565(0x98, 0xB0, 0xD0),
            seen ? C_TEXT_SHADOW : C565(0x18, 0x30, 0x58));
    if (!seen)
    {
        DrawStr(&sNormal, Ascii("- - - - -", buf, sizeof(buf)), x + 40, y + 14, C565(0x98, 0xB0, 0xD0),
                C565(0x18, 0x30, 0x58));
        return;
    }
    {
        MonView m = {0};

        m.species = NationalPokedexNumToSpecies(n);
        DrawIcon(&m, x + 4, y - 3, 0);
        DrawStr(&sNormal, gSpeciesNames[m.species], x + 40, y + 13, C_TEXT, C_TEXT_SHADOW);
    }
    if (DexOwned(n))
        DexBall(x + w - 20, y + (h - 13) / 2);
}

/*
 * Rows drawn once and kept: as the list scrolls each frame only copies
 * them, column by column, into place. A row is DEX_ROW_H tall, its card
 * two pixels in, on the list's flat backdrop; the few last used are kept.
 */
#define DEX_CACHE 12
static u16 sDexRowCache[DEX_CACHE][DEX_LIST_W * DEX_ROW_H] __attribute__((aligned(32)));
static u32 sDexRowKey[DEX_CACHE], sDexRowUsed[DEX_CACHE], sDexTick;

static void DexForgetRows(void)
{
    memset(sDexRowKey, 0, sizeof(sDexRowKey));
}

static const u16 *DexRow(u16 n, bool8 picked, bool8 down)
{
    u32 key = 0x80000000u | n | (picked ? 0x10000u : 0) | (down ? 0x20000u : 0);
    int slot = 0;

    ++sDexTick;
    for (int i = 0; i < DEX_CACHE; ++i)
    {
        if (sDexRowKey[i] == key)
        {
            sDexRowUsed[i] = sDexTick;
            return sDexRowCache[i];
        }
        if (sDexRowUsed[i] < sDexRowUsed[slot])
            slot = i;
    }
    Target(sDexRowCache[slot], DEX_LIST_W, DEX_ROW_H);
    FillRect(0, 0, DEX_LIST_W, DEX_ROW_H, C_DEX_LIST);
    DrawDexRow(n, picked, down, 2);
    Target(sDexListCanvas, DEX_LIST_W, DEX_LIST_H);
    sDexRowKey[slot] = key;
    sDexRowUsed[slot] = sDexTick;
    return sDexRowCache[slot];
}

/* A kept row into the list panel, its top at `top`, cut to the panel. */
static void DexPutRow(const u16 *row, int top)
{
    int r0 = top < 0 ? -top : 0, r1 = top + DEX_ROW_H > DEX_LIST_H ? DEX_LIST_H - top : DEX_ROW_H;

    if (r0 >= r1)
        return;
    for (int c = 0; c < DEX_LIST_W - 8; ++c)
        memcpy(&sDexListCanvas[c * DEX_LIST_H + DEX_LIST_H - top - r1], &row[c * DEX_ROW_H + DEX_ROW_H - r1],
               (size_t)(r1 - r0) * sizeof(u16));
}

/* The list panel, drawn into its own canvas and put in place. */
static void DrawDexList(const View *v)
{
    int first = v->dexScroll / DEX_ROW_H, track = DEX_LIST_H - 8;

    Target(sDexListCanvas, DEX_LIST_W, DEX_LIST_H);
    FillRect(0, 0, DEX_LIST_W, DEX_LIST_H, C_DEX_LIST);
    if (v->dexCount == 0)
    {
        u8 buf[32];

        DrawLabel(&sNormal, Ascii(v->dexOwnedOnly ? "None caught yet" : "None seen yet", buf, sizeof(buf)),
                  DEX_LIST_W / 2, DEX_LIST_H / 2 - 7, 1, C565(0x98, 0xA8, 0xC0), C_DEX_LIST);
    }
    for (int i = first; i < v->dexCount && i * DEX_ROW_H - v->dexScroll < DEX_LIST_H; ++i)
        DexPutRow(DexRow(sDexList[i], i == v->dexCursor, i == v->dexRowDown), i * DEX_ROW_H + 2 - v->dexScroll);
    /* the scroll bar */
    if (DexMaxScroll() > 0)
    {
        int total = v->dexCount * DEX_ROW_H + 4;
        int len = track * DEX_LIST_H / total, pos;

        if (len < 16) len = 16;
        pos = 4 + (track - len) * v->dexScroll / DexMaxScroll();
        FlatBox(DEX_LIST_W - 6, 4, 4, track, 2, C565(0x10, 0x14, 0x1C), 16);
        FlatBox(DEX_LIST_W - 6, pos, 4, len, 2, C565(0x90, 0xB0, 0xD0), 16);
    }
    Target(sCanvas, W, H);
    for (int c = 0; c < DEX_LIST_W; ++c)
        memcpy(&sCanvas[(DEX_LIST_X + c) * H + (H - (DEX_LIST_Y + DEX_LIST_H))], &sDexListCanvas[c * DEX_LIST_H],
               DEX_LIST_H * sizeof(u16));
}

static bool8 DexButtonOn(const View *v, u8 b)
{
    switch (b)
    {
    case DEXB_INFO: return v->dexCount && DexSeen(sDexList[v->dexCursor]);
    case DEXB_DEX: return v->dexNationalOn;
    default: return TRUE;
    }
}

static void DrawDexButton(const View *v, u8 b)
{
    static const u16 colours[DEXB_COUNT] = { C_FIGHT, C_RUN, C_POKEMON, C_CANCEL };
    const char *label = b == DEXB_INFO ? "INFO" : b == DEXB_FILTER ? (v->dexOwnedOnly ? "OWNED" : "ALL")
                      : b == DEXB_DEX ? (v->dexNational ? "NATIONAL" : "KANTO") : "CLOSE";
    u8 buf[16];
    bool8 on = DexButtonOn(v, b);

    LabelButtonLevel(DEX_SIDE_X, DEX_SIDE_Y(b), DEX_SIDE_W, DEX_SIDE_H, colours[b], on, on ? v->press[b] : 0,
                Ascii(label, buf, sizeof(buf)));
}

/* Lines of a game string, at most `max`, each lineH below the last. */
static void DrawDexLines(const u8 *s, int x, int y, int lineH, int max, u16 fg, u16 shadow)
{
    for (int line = 0; line < max && *s != EOS; ++line, y += lineH)
    {
        u8 buf[64];
        int n = 0;

        while (*s != EOS && *s != CHAR_NEWLINE && *s != CHAR_PROMPT_SCROLL && *s != CHAR_PROMPT_CLEAR && n < 63)
            buf[n++] = *s++;
        buf[n] = EOS;
        if (*s != EOS)
            ++s;
        DrawStr(&sNormal, buf, x, y, fg, shadow);
    }
}

/* Height and weight as the English game gives them: 2'04" and 15.2 lbs. */
static const u8 *DexHeight(u16 dm, u8 *buf)
{
    u32 inches = 10000 * (u32)dm / 254;
    int i = 0;
    u8 num[8];

    if (inches % 10 >= 5)
        inches += 10;
    inches /= 10;
    Number(inches / 12, EOS, num);
    for (int k = 0; num[k] != EOS; ++k)
        buf[i++] = num[k];
    buf[i++] = CHAR_SGL_QUOTE_RIGHT;
    buf[i++] = CHAR_0 + inches % 12 / 10;
    buf[i++] = CHAR_0 + inches % 12 % 10;
    buf[i++] = CHAR_DBL_QUOTE_RIGHT;
    buf[i] = EOS;
    return buf;
}

static const u8 *DexWeight(u16 hg, u8 *buf)
{
    u32 tenths = 100000 * (u32)hg / 4536;
    int i = 0;
    u8 num[12];

    if (tenths % 10 >= 5)
        tenths += 10;
    tenths /= 10;
    Number(tenths / 10, EOS, num);
    for (int k = 0; num[k] != EOS; ++k)
        buf[i++] = num[k];
    buf[i++] = CHAR_PERIOD;
    buf[i++] = CHAR_0 + tenths % 10;
    Ascii(" lbs.", buf + i, 6);
    return buf;
}

static void DrawDexPageButton(const View *v, u8 b)
{
    static const u16 colours[DEXI_COUNT] = { C_RUN, C_RUN, C_POKEMON, C_CANCEL };
    static const char *const labels[DEXI_COUNT] = { "PREV", "NEXT", "CRY", "BACK" };
    u8 buf[8];

    LabelButtonLevel(DEX_PAGE_BX(b), DEX_PAGE_BY, DEX_PAGE_BW, DEX_PAGE_BH, colours[b], TRUE, v->press[b],
                Ascii(labels[b], buf, sizeof(buf)));
}

static void DrawDexPage(const View *v)
{
    u16 n = sDexList[v->dexCursor], species = NationalPokedexNumToSpecies(n);
    bool8 owned = DexOwned(n);
    int x = DEX_CARD_X, y = DEX_CARD_Y, tx = x + 52;
    u16 dim = C565(0x98, 0xA8, 0xC0), shade = C565(0x10, 0x18, 0x28);
    u8 buf[48];

    Shadow(x, y, DEX_CARD_W, DEX_CARD_H, 10, 3, 7);
    FlatBox(x, y, DEX_CARD_W, DEX_CARD_H, 10, C_CARD_RIM, 16);
    SoftBox(x + 1, y + 1, DEX_CARD_W - 2, DEX_CARD_H - 2, 9, C565(0x4C, 0x5A, 0x72), C565(0x3A, 0x46, 0x5A),
            C565(0x2C, 0x36, 0x46), C565(0x22, 0x2A, 0x36), 16);
    /* the icon in a round frame, the number and the name, large */
    FlatBox(x + 8, y + 8, 40, 40, 20, C565(0x1A, 0x20, 0x2A), 16);
    FlatBox(x + 10, y + 10, 36, 36, 18, C565(0xD8, 0xE4, 0xF0), 16);
    {
        MonView m = {0};

        m.species = species;
        DrawIcon(&m, x + 12, y + 8, (sFrame / 16) & 1);
    }
    DrawStr(&sSmall, DexNumber(n, buf), tx, y + 6, dim, shade);
    DrawLabel(&sSmall, gSpeciesNames[species], tx + StrWidth(&sSmall, gSpeciesNames[species]), y + 20, 2, C_WHITE, shade);
    if (owned)
        DexBall(x + DEX_CARD_W - 24, y + 10);
    /* what it is */
    y += 54;
    if (!owned)
    {
        DrawStr(&sNormal, Ascii("Seen, not caught yet.", buf, sizeof(buf)), x + 14, y + 6, C_WHITE, shade);
        DrawStr(&sNormal, Ascii("Catch it to fill in its entry.", buf, sizeof(buf)), x + 14, y + 24, dim, shade);
        DrawStr(&sSmall, Ascii("HT", buf, sizeof(buf)), x + 14, y + 60, dim, shade);
        DrawStr(&sNormal, Ascii("???", buf, sizeof(buf)), x + 34, y + 59, C_WHITE, shade);
        DrawStr(&sSmall, Ascii("WT", buf, sizeof(buf)), x + 110, y + 60, dim, shade);
        DrawStr(&sNormal, Ascii("???", buf, sizeof(buf)), x + 130, y + 59, C_WHITE, shade);
        return;
    }
    DrawStr(&sNormal, DexCategory(n, buf, sizeof(buf)), x + 14, y, C565(0xB0, 0xD8, 0xF8), shade);
    {
        int px = x + DEX_CARD_W - 14;

        for (int t = 1; t >= 0; --t)
        {
            u8 type = gSpeciesInfo[species].types[t];

            if (t == 1 && type == gSpeciesInfo[species].types[0])
                continue;
            px -= TypeTagWidth(type);
            DrawTypeTag(px, y + 1, type);
            px -= 4;
        }
    }
    DrawStr(&sSmall, Ascii("HT", buf, sizeof(buf)), x + 14, y + 19, dim, shade);
    DrawStr(&sNormal, DexHeight(gPokedexEntries[n].height, buf), x + 34, y + 18, C_WHITE, shade);
    DrawStr(&sSmall, Ascii("WT", buf, sizeof(buf)), x + 110, y + 19, dim, shade);
    DrawStr(&sNormal, DexWeight(gPokedexEntries[n].weight, buf), x + 130, y + 18, C_WHITE, shade);
    FillRect(x + 12, y + 36, DEX_CARD_W - 24, 1, C565(0x58, 0x68, 0x80));
    DrawDexLines(gPokedexEntries[n].description, x + 14, y + 41, 15, 4, C_WHITE, shade);
}

static void DrawDex(const View *v)
{
    DrawDexHeader(v);
    if (v->dexPage == DEX_INFO && v->dexCount)
    {
        DrawDexPage(v);
        for (int b = 0; b < DEXI_COUNT; ++b)
            DrawDexPageButton(v, b);
        return;
    }
    Shadow(DEX_LIST_X - 2, DEX_LIST_Y - 2, DEX_LIST_W + 4, DEX_LIST_H + 4, 6, 3, 7);
    FlatBox(DEX_LIST_X - 2, DEX_LIST_Y - 2, DEX_LIST_W + 4, DEX_LIST_H + 4, 6, C_CARD_RIM, 16);
    DrawDexList(v);
    for (int b = 0; b < DEXB_COUNT; ++b)
        DrawDexButton(v, b);
}

/* ── Touch ── */

static u8 DexButtonAt(const View *v, int x, int y)
{
    if (v->dexPage == DEX_INFO)
    {
        for (int b = 0; b < DEXI_COUNT; ++b)
            if (Inside(x, y, DEX_PAGE_BX(b), DEX_PAGE_BY, DEX_PAGE_BW, DEX_PAGE_BH))
                return b;
        return NO_ACTION;
    }
    for (int b = 0; b < DEXB_COUNT; ++b)
        if (Inside(x, y, DEX_SIDE_X, DEX_SIDE_Y(b), DEX_SIDE_W, DEX_SIDE_H))
            return b;
    return NO_ACTION;
}

static int DexRowAt(const View *v, int x, int y)
{
    int row;

    if (!Inside(x, y, DEX_LIST_X, DEX_LIST_Y, DEX_LIST_W - 8, DEX_LIST_H))
        return -1;
    row = (y - DEX_LIST_Y - 4 + v->dexScroll) / DEX_ROW_H;
    return row >= 0 && row < v->dexCount ? row : -1;
}

static void DexTapped(const View *v, int x, int y)
{
    u8 b = DexButtonAt(v, x, y);
    int row;

    if (HeaderAt(x, y))
    {
        CloseDex();
        return;
    }
    if (v->dexPage == DEX_INFO)
    {
        if (b == DEXI_PREV) DexStep(-1);
        else if (b == DEXI_NEXT) DexStep(1);
        else if (b == DEXI_CRY) PlayCry_Normal(NationalPokedexNumToSpecies(DexPicked()), 0);
        else if (b == DEXI_BACK) sDexPage = DEX_LIST;
        return;
    }
    if (b != NO_ACTION)
    {
        if (!DexButtonOn(v, b))
            return;
        if (b == DEXB_INFO) DexOpenPage();
        else if (b == DEXB_FILTER) DexToggleFilter();
        else if (b == DEXB_DEX) DexToggleNational();
        else CloseDex();
        return;
    }
    row = DexRowAt(v, x, y);
    if (row < 0)
        return;
    if (row == sDexCursor)
        DexOpenPage();
    else
    {
        sDexCursor = row;
        DexShowCursor();
    }
}

static void DexTouch(View *v, const CtrInput *input)
{
    if (input->touchActive)
    {
        int x = input->touchX, y = input->touchY;

        if (!sDexTouching)
        {
            sDexTouching = TRUE;
            sDexDragging = FALSE;
            sDexDownX = x;
            sDexDownY = sDexLastY = y;
            sDexScroll0 = sDexScroll;
            sDexVelocity = 0;
            sDexAnimating = FALSE;
        }
        if (!sDexDragging && v->dexPage == DEX_LIST && DexRowAt(v, sDexDownX, sDexDownY) >= 0
            && (y - sDexDownY > DEX_DRAG || sDexDownY - y > DEX_DRAG))
            sDexDragging = TRUE;
        if (sDexDragging)
        {
            s32 was = sDexScroll;

            sDexScroll = DexClamp(sDexScroll0 - (y - sDexDownY));
            /* the finger's speed, smoothed: a flick's when it lets go */
            sDexVelocity = (sDexVelocity + (sDexScroll - was) * 16) / 2;
            v->dexScroll = sDexScroll;
        }
        else
        {
            v->dexPressed = DexButtonAt(v, x, y);
            if (v->dexPage == DEX_LIST)
                v->dexRowDown = DexRowAt(v, x, y);
        }
        sDexLastX = x;
        sDexLastY = y;
        return;
    }
    if (!sDexTouching)
        return;
    sDexTouching = FALSE;
    if (sDexDragging)
    {
        sDexDragging = FALSE;
        return;
    }
    sDexVelocity = 0;
    /* a swipe across a page: the next or previous Pokémon */
    if (v->dexPage == DEX_INFO && Inside(sDexDownX, sDexDownY, DEX_CARD_X, DEX_CARD_Y, DEX_CARD_W, DEX_CARD_H))
    {
        int dx = sDexLastX - sDexDownX;

        if (dx > DEX_SWIPE || dx < -DEX_SWIPE)
        {
            DexStep(dx < 0 ? 1 : -1);
            return;
        }
    }
    DexTapped(v, sDexLastX, sDexLastY);
}

/* ── Partial redraws: the list alone as it scrolls, a button alone ── */

#define DEXB_RECT(b) DEX_SIDE_X, DEX_SIDE_Y(b), DEX_SIDE_W + 1, DEX_SIDE_H + 3
#define DEXI_RECT(b) DEX_PAGE_BX(b), DEX_PAGE_BY, DEX_PAGE_BW + 1, DEX_PAGE_BH + 3

static bool8 RedrawDex(const View *a, const View *b)
{
    View same = *b;

    same.dexCursor = a->dexCursor;
    same.dexScroll = a->dexScroll;
    same.dexPressed = a->dexPressed;
    same.dexRowDown = a->dexRowDown;
    memcpy(same.press, a->press, sizeof(same.press));
    if (memcmp(&same, a, sizeof(same)) != 0)
        return FALSE;
    if (b->dexPage == DEX_INFO)
    {
        if (a->dexCursor != b->dexCursor)
            return FALSE;
        for (int i = 0; i < DEXI_COUNT; ++i)
            if (a->press[i] != b->press[i])
            {
                Restore(DEXI_RECT(i));
                DrawDexPageButton(b, i);
            }
        return TRUE;
    }
    if (a->dexCursor != b->dexCursor || a->dexScroll != b->dexScroll || a->dexRowDown != b->dexRowDown)
    {
        DrawDexList(b);
        Dirty(DEX_LIST_X, DEX_LIST_Y, DEX_LIST_W, DEX_LIST_H);
    }
    for (int i = 0; i < DEXB_COUNT; ++i)
        if (a->press[i] != b->press[i]
            || (i == DEXB_INFO && DexButtonOn(a, i) != DexButtonOn(b, i)))
        {
            Restore(DEXB_RECT(i));
            DrawDexButton(b, i);
        }
    return TRUE;
}

/* ── For the top screen (3ds_frlg_dex_top.c) and the buttons ── */

bool8 CtrDex_IsOpen(void)
{
    return sShowDex && sShown.screen == SCREEN_DEX;
}

u16 CtrDex_Shown(void)
{
    u16 n = DexPicked();

    return DexSeen(n) ? n : 0;
}

bool8 CtrDex_Scrolling(void)
{
    return sDexDragging || sDexVelocity != 0 || sDexAnimating;
}

/* The game gets no buttons while the Pokédex has them. */
bool8 CtrBottom_HoldsKeys(void)
{
    if (sDexHoldKeys && !(CtrInput_Get()->held & CTR_KEY_GAME))
        sDexHoldKeys = FALSE;
    return sShowDex || sShowOptions || sShowBag || sShowBox || sLearnShown || sRelearnHold || sGbHold || sGpHold || sPartyShown || sDexHoldKeys;
}
