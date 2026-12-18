/*
 * Motion on the bottom screen (included by 3ds_frlg_bottom.c): transitions
 * eased as CSS's are, rather than steps from one look to the next.
 *
 * - Screens: going to another screen (the Pokédex, the bag, the map, a
 *   message, the moves in battle...) the new one fades in over the old as it
 *   slides the last few pixels into place, from the right going in and from
 *   the left coming back (14 frames, ease-out). The two are mixed here, each
 *   frame, from a copy of what was shown and the panel as now drawn, so the
 *   new screen keeps changing (text printing, a list scrolling) as it comes.
 * - Buttons: a press sinks, shrinks and darkens the button over a few
 *   frames, and it eases back up when let go (View.press, 0..16).
 * - Party cards: a highlight (picked, pressed, the card a dragged one would
 *   swap with) fades in and out; a dragged card follows the finger, and in a
 *   swap the two glide to their new places.
 * - Numbers: the cards' HP bars and numbers and the money count to their
 *   new values instead of jumping.
 */

#define TRANS_FRAMES 14
#define TRANS_SHIFT 20

static u16 sPrevCanvas[W * H] __attribute__((aligned(32)));
static u16 sOutCanvas[W * H] __attribute__((aligned(32)));
static u8 sTransT = TRANS_FRAMES;
static s8 sTransDir;
static int sTransRows = H; /* canvas rows mixed: the buttons only, field <-> party */
static u8 sPressLevel[PRESS_SLOTS];
static u8 sPressKind = 0xFF;
static u8 sCardLookNow[PARTY_SIZE], sCardLevelNow[PARTY_SIZE];
static u8 sGlideT = GLIDE_FRAMES;
static u32 sMonKey[PARTY_SIZE];
static s32 sHpShown[PARTY_SIZE];
static u16 sMaxShown[PARTY_SIZE];
static u32 sMoneyShown;
static bool8 sMoneyReady;

/* Cubic ease-out, 0..256 at t of n: fast at first, settling softly. */
static int EaseOut(int t, int n)
{
    int u = 256 - t * 256 / n;

    if (u < 0) u = 0;
    if (u > 256) u = 256;
    return 256 - (((u * u) >> 8) * u >> 8);
}

/* Two RGB565 colours mixed, b at w/32. */
static inline u16 Blend32(u16 a, u16 b, u32 w)
{
    u32 x = (a | (u32)a << 16) & 0x07E0F81Fu, y = (b | (u32)b << 16) & 0x07E0F81Fu;
    u32 r = ((x * (32 - w) + y * w) >> 5) & 0x07E0F81Fu;

    return (u16)(r | r >> 16);
}

/* ── Screens ── */

enum { KIND_IDLE = 0x80, KIND_TALK, KIND_PARTY, KIND_DEX_PAGE };

static u8 ViewKind(const View *v)
{
    if (v->talking && v->screen == SCREEN_FIELD)
        return KIND_TALK;
    if (!v->inGame && v->screen != SCREEN_KEYBOARD)
        return KIND_IDLE;
    if (v->screen == SCREEN_FIELD && v->partyPick >= 0)
        return KIND_PARTY;
    if (v->screen == SCREEN_DEX && v->dexPage == DEX_INFO)
        return KIND_DEX_PAGE;
    return v->screen;
}

/* How deep a screen is, in its group (the field's screens, the battle's):
 * deeper slides in from the right, back out from the left. */
static int KindDepth(u8 kind, int *group)
{
    switch (kind)
    {
    case SCREEN_FIELD: case KIND_PARTY: *group = 1; return 0;
    case SCREEN_MAP: case SCREEN_DEX: case SCREEN_BAG: case SCREEN_BOX: case SCREEN_OPTIONS: *group = 1; return 1;
    case KIND_DEX_PAGE: *group = 1; return 2;
    case SCREEN_ACTIONS: *group = 2; return 0;
    case SCREEN_MOVES: *group = 2; return 1;
    }
    *group = 0;
    return 0;
}

static bool8 Transitioning(void)
{
    return sTransT < TRANS_FRAMES;
}

/* Before a full redraw: if it shows another screen, the one on screen now is
 * kept to mix the new one in over it. */
static void TransitionStart(const View *from, const View *to)
{
    u8 a = ViewKind(from), b = ViewKind(to);
    int ga, gb, da, db;

    if (a == b)
        return;
    da = KindDepth(a, &ga);
    db = KindDepth(b, &gb);
    memcpy(sPrevCanvas, Transitioning() ? sOutCanvas : sCanvas, sizeof(sPrevCanvas));
    sTransDir = ga != gb || ga == 0 || da == db ? 0 : db > da ? 1 : -1;
    /* picking a card only changes the buttons: the cards stay sharp */
    sTransRows = (a == SCREEN_FIELD && b == KIND_PARTY) || (a == KIND_PARTY && b == SCREEN_FIELD)
                 ? H - CARDS_BOTTOM : H;
    sTransT = 0;
}

/* Each frame of a transition: the two screens mixed and sent. */
static void TransitionFrame(void)
{
    int e, w, newOff, oldOff;

    if (!Transitioning())
        return;
    ++sTransT;
    if (!Transitioning())
    {
        Present(sCanvas, 0, 0, W, H);
        return;
    }
    e = EaseOut(sTransT, TRANS_FRAMES);
    w = (e * 32 + 128) >> 8;
    newOff = sTransDir * TRANS_SHIFT * (256 - e) / 256;
    oldOff = -sTransDir * (TRANS_SHIFT / 2) * e / 256;
    for (int x = 0; x < W; ++x)
    {
        int nx = x - newOff, px = x - oldOff;
        const u16 *n, *p;
        u16 *o = &sOutCanvas[x * H];

        if (nx < 0) nx = 0;
        if (nx >= W) nx = W - 1;
        if (px < 0) px = 0;
        if (px >= W) px = W - 1;
        n = &sCanvas[nx * H];
        p = &sPrevCanvas[px * H];
        for (int y = 0; y < sTransRows; ++y)
            o[y] = Blend32(p[y], n[y], w);
        if (sTransRows < H)
            memcpy(&o[sTransRows], &sCanvas[x * H + sTransRows], (H - sTransRows) * sizeof(u16));
    }
    Present(sOutCanvas, 0, 0, W, H);
}

/* ── Buttons, cards, the glide ── */

static u8 PressedSlot(const View *v)
{
    switch (v->screen)
    {
    case SCREEN_FIELD:
        if (v->talking)
            return NO_ACTION;
        if (v->partyPick >= 0)
            return v->partyPressed;
        return v->pressed < ACT_COUNT && ((v->enabled >> v->pressed) & 1) ? v->pressed : NO_ACTION;
    case SCREEN_MAP: return v->mapPressed;
    case SCREEN_DEX: return v->dexPressed;
    case SCREEN_BAG: return v->bagPressed;
    case SCREEN_BOX: return v->boxPressed;
    case SCREEN_LEARN: return v->learnPressed;
    case SCREEN_RELEARN: return v->relearnPressed;
    case SCREEN_GAMEBAG: return v->bagPressed;
    case SCREEN_GAMEPARTY: return v->gpPressed;
    case SCREEN_SUMMARY: return v->sumPressed;
    case SCREEN_ITEMLIST: return v->bagPressed;
    case SCREEN_ACTIONS: return v->battleWaiting ? v->battlePressed : NO_ACTION;
    case SCREEN_MOVES: return v->battlePressed;
    }
    return NO_ACTION;
}

/* A level eased towards 16 (quickly: a press) or back to 0 (softly). */
static u8 EaseLevel(u8 cur, bool8 on, int in)
{
    if (on)
        return cur + in >= 16 ? 16 : cur + in;
    return cur - (cur + 2) / 3;
}

static int GlideOffset(int i, int *dx, int *dy)
{
    *dx = *dy = 0;
    if (sGlideT < GLIDE_FRAMES)
    {
        int left = 256 - EaseOut(sGlideT, GLIDE_FRAMES);

        *dx = sGlideFrom[i][0] * left / 256;
        *dy = sGlideFrom[i][1] * left / 256;
    }
    if (i == sCardDragged)
    {
        *dx += sCardDragDX;
        *dy += sCardDragDY;
    }
    return *dx != 0 || *dy != 0 || i == sCardDragged;
}

/* A swap: the Pokémon now in `to` comes from where `fromX, fromY` was drawn,
 * the one now in `from` from `to`'s place. */
static void GlideStart(int from, int to, int dragDX, int dragDY)
{
    memset(sGlideFrom, 0, sizeof(sGlideFrom));
    sGlideFrom[to][0] = CARD_X(from) + dragDX - CARD_X(to);
    sGlideFrom[to][1] = CARD_Y(from) + dragDY - CARD_Y(to);
    if (from != to)
    {
        sGlideFrom[from][0] = CARD_X(to) - CARD_X(from);
        sGlideFrom[from][1] = CARD_Y(to) - CARD_Y(from);
    }
    sGlideT = 0;
}

static void Animate(View *v)
{
    u8 kind = ViewKind(v), slot = PressedSlot(v);

    if (kind != sPressKind)
    {
        memset(sPressLevel, 0, sizeof(sPressLevel));
        sPressKind = kind;
    }
    for (int i = 0; i < PRESS_SLOTS; ++i)
        v->press[i] = sPressLevel[i] = EaseLevel(sPressLevel[i], i == slot, 6);
    if (v->screen != SCREEN_FIELD || v->talking || !v->inGame)
    {
        sCardDragged = -1;
        memset(sCardLevelNow, 0, sizeof(sCardLevelNow));
        sGlideT = GLIDE_FRAMES;
        v->glideT = 0;
        return;
    }
    for (int i = 0; i < PARTY_SIZE; ++i)
    {
        u8 look = CardLook(v, i);

        if (look != CARD_LOOK_NORMAL)
            sCardLookNow[i] = look;
        sCardLevelNow[i] = EaseLevel(sCardLevelNow[i], look != CARD_LOOK_NORMAL, 4);
        if (sCardLevelNow[i] == 0)
            sCardLookNow[i] = CARD_LOOK_NORMAL;
        v->cardLook[i] = sCardLookNow[i];
        v->cardLevel[i] = sCardLevelNow[i];
    }
    sCardDragged = v->dragFrom;
    sCardDragDX = v->dragDX;
    sCardDragDY = v->dragDY;
    if (sGlideT < GLIDE_FRAMES)
        ++sGlideT;
    v->glideT = sGlideT;
}

/* ── Numbers ── */

/* ReadView, after the party is read: each card's HP counts to its new
 * value (a Pokémon in another slot, or a new maximum, shows at once). */
static void EaseParty(View *v)
{
    for (int i = 0; i < PARTY_SIZE; ++i)
    {
        MonView *m = &v->party[i];
        u32 key = m->species ? (m->personality ^ (u32)m->species << 16) | 1 : 0;
        s32 target = (s32)m->hp << 4, d;

        if (key != sMonKey[i] || m->maxHP != sMaxShown[i])
        {
            sMonKey[i] = key;
            sMaxShown[i] = m->maxHP;
            sHpShown[i] = target;
        }
        d = target - sHpShown[i];
        if (d)
        {
            s32 step = d / 5;

            if (step > -8 && step < 8)
                step = d > 0 ? (d < 8 ? d : 8) : (d > -8 ? d : -8);
            sHpShown[i] += step;
        }
        m->hp = (u16)((sHpShown[i] + 8) >> 4);
        if (m->hp == 0 && target > 0)
            m->hp = 1;
    }
}

static u32 EaseMoney(u32 money)
{
    if (!sMoneyReady)
    {
        sMoneyReady = TRUE;
        sMoneyShown = money;
    }
    if (sMoneyShown != money)
    {
        s32 d = (s32)money - (s32)sMoneyShown, step = d / 6;

        if (step == 0)
            step = d > 0 ? 1 : -1;
        sMoneyShown += step;
    }
    return sMoneyShown;
}
