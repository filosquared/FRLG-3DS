/*
 * The game's own party menu on the touch screen (included by
 * 3ds_frlg_bottom.c, after the game's bag: it draws the field's party
 * cards and the party's top card).
 *
 * Wherever the game opens its party menu (PARTY, using or giving an item,
 * a move tutor, switching in battle, choosing Pokémon for a link battle or
 * a minigame) the bottom screen shows the party as the field's cards with
 * the game's question over them; the top screen shows the Pokémon picked
 * at large. party_menu.c (CtrPartyMenu_Get, CtrPartyMenu_Send) takes each
 * choice as if made by hand, so what follows is the game's own:
 *
 *  - choosing a Pokémon: a tap picks a card and a second tap chooses it;
 *    CANCEL (and CONFIRM when choosing several);
 *  - "Do what with this Pokémon?": its entries (SUMMARY, SWITCH, ITEM,
 *    the field moves...) as buttons;
 *  - anything else (a message, YES/NO, a move to restore): UP, DOWN, OK and
 *    BACK, which press the game's keys.
 *
 * While a Pokémon or an entry is being chosen the game's buttons are held:
 * the +Control Pad moves the pick, A chooses, B cancels and START goes to
 * CONFIRM.
 */

#define GP_BTN_Y (CARD_Y(4) + CARD_H + 8)
#define GP_BTN_H (H - 4 - GP_BTN_Y)
/* the menu's entries: one row of up to four, else two rows */
#define GP_MENU_COLS(n) ((n) <= 1 ? 1 : (n) <= 4 ? (n) : ((n) + 1) / 2)
#define GP_MENU_ROWS(n) ((n) <= 4 ? 1 : 2)
#define GP_MENU_W(n) ((W - 8 - (GP_MENU_COLS(n) - 1) * 4) / GP_MENU_COLS(n))
#define GP_MENU_H(n) ((GP_BTN_H - (GP_MENU_ROWS(n) - 1) * 4) / GP_MENU_ROWS(n))
#define GP_MENU_X(i, n) (4 + ((i) % GP_MENU_COLS(n)) * (GP_MENU_W(n) + 4))
#define GP_MENU_Y(i, n) (GP_BTN_Y + ((i) / GP_MENU_COLS(n)) * (GP_MENU_H(n) + 4))
#define GP_MENU_MAX 8
#define GP_PAD 4
#define GP_PAD_W ((W - 8 - (GP_PAD - 1) * 4) / GP_PAD)
#define GP_PAD_X(i) (4 + (i) * (GP_PAD_W + 4))
#define GP_LIST_W ((W - 12) / 2)
#define GP_LIST_X(i) (4 + (i) * (GP_LIST_W + 4))

/* press slots in each phase: the list's CANCEL and CONFIRM; the menu's
 * entries; the pad's keys */
enum { GPB_CANCEL, GPB_CONFIRM };

static bool8 sGpShown;
static u8 sGpPhase, sGpPick, sGpMenuPick;
static u8 sGpDown = NO_ACTION, sGpTouchAt = NO_ACTION;
static bool8 sGpTouching;

static const u16 sGpPadKeys[GP_PAD] = { DPAD_UP, DPAD_DOWN, A_BUTTON, B_BUTTON };
static const char *const sGpPadLabels[GP_PAD] = { "UP", "DOWN", "OK", "BACK" };

/* What a point is on: a card (0-5), or a button (0x10 | its slot). */
#define GP_BUTTON 0x10
static u8 GpAt(const View *v, int x, int y)
{
    switch (v->gpPhase)
    {
    case CTR_PMENU_LIST:
        {
            s8 card = CardIndexAt(x, y);

            if (card >= 0 && v->party[card].species != SPECIES_NONE)
                return card;
        }
        if (Inside(x, y, GP_LIST_X(0), GP_BTN_Y, GP_LIST_W, GP_BTN_H))
            return GP_BUTTON | GPB_CANCEL;
        if ((v->gpFlags & CTR_PMENU_MULTI) && Inside(x, y, GP_LIST_X(1), GP_BTN_Y, GP_LIST_W, GP_BTN_H))
            return GP_BUTTON | GPB_CONFIRM;
        break;
    case CTR_PMENU_MENU:
        for (int i = 0; i < v->gpMenuCount; ++i)
            if (Inside(x, y, GP_MENU_X(i, v->gpMenuCount), GP_MENU_Y(i, v->gpMenuCount), GP_MENU_W(v->gpMenuCount), GP_MENU_H(v->gpMenuCount)))
                return GP_BUTTON | i;
        break;
    default:
        for (int i = 0; i < GP_PAD; ++i)
            if (Inside(x, y, GP_PAD_X(i), GP_BTN_Y, GP_PAD_W, GP_BTN_H))
                return GP_BUTTON | i;
        break;
    }
    return NO_ACTION;
}

static void GpChoose(const View *v, u8 at)
{
    switch (v->gpPhase)
    {
    case CTR_PMENU_LIST:
        if (at == (GP_BUTTON | GPB_CANCEL))
            CtrPartyMenu_Send(CTR_PMENU_LIST, CTR_PMENU_CANCEL);
        else if (at == (GP_BUTTON | GPB_CONFIRM))
            CtrPartyMenu_Send(CTR_PMENU_LIST, CTR_PMENU_CONFIRM);
        else if (at < PARTY_SIZE && at == sGpPick)
            CtrPartyMenu_Send(CTR_PMENU_LIST, at); /* a second tap chooses it */
        else if (at < PARTY_SIZE)
        {
            sGpPick = at;
            PlaySE(SE_SELECT);
        }
        break;
    case CTR_PMENU_MENU:
        if (at & GP_BUTTON)
            CtrPartyMenu_Send(CTR_PMENU_MENU, at & ~GP_BUTTON);
        break;
    default:
        if (at & GP_BUTTON)
        {
            PlaySE(SE_SELECT);
            sPressKeys |= sGpPadKeys[at & ~GP_BUTTON];
        }
        break;
    }
}

static void GpKeys(const View *v)
{
    u16 down = CtrInput_Get()->down;

    if (v->gpPhase == CTR_PMENU_MENU)
    {
        int n = v->gpMenuCount, p = sGpMenuPick;

        if (n == 0)
            return;
        if (down & DPAD_UP) p -= GP_MENU_COLS(n);
        if (down & DPAD_DOWN) p += GP_MENU_COLS(n);
        if (down & DPAD_LEFT) p -= 1;
        if (down & DPAD_RIGHT) p += 1;
        p = (p % n + n) % n;
        if (p != sGpMenuPick)
        {
            sGpMenuPick = p;
            PlaySE(SE_SELECT);
        }
        if (down & A_BUTTON)
            CtrPartyMenu_Send(CTR_PMENU_MENU, sGpMenuPick);
        else if (down & B_BUTTON)
            CtrPartyMenu_Send(CTR_PMENU_MENU, n - 1); /* the last is CANCEL */
        return;
    }
    {
        int p = sGpPick < PARTY_SIZE ? sGpPick : 0, q = p;

        if (down & (DPAD_LEFT | DPAD_RIGHT)) q = p ^ 1;
        if (down & DPAD_UP) q = p - 2;
        if (down & DPAD_DOWN) q = p + 2;
        if (q != p && q >= 0 && q < PARTY_SIZE && v->party[q].species != SPECIES_NONE)
        {
            sGpPick = q;
            PlaySE(SE_SELECT);
        }
        if ((down & A_BUTTON) && sGpPick < PARTY_SIZE)
            CtrPartyMenu_Send(CTR_PMENU_LIST, sGpPick);
        else if (down & B_BUTTON)
            CtrPartyMenu_Send(CTR_PMENU_LIST, CTR_PMENU_CANCEL);
        else if ((down & START_BUTTON) && (v->gpFlags & CTR_PMENU_MULTI))
            CtrPartyMenu_Send(CTR_PMENU_LIST, CTR_PMENU_CONFIRM);
    }
}

static void GpTouch(View *v)
{
    const CtrInput *input = CtrInput_Get();

    if (input->touchActive)
    {
        u8 at = GpAt(v, input->touchX, input->touchY);

        if (!sGpTouching)
            sGpTouchAt = at;
        sGpTouching = TRUE;
        sGpDown = at == sGpTouchAt ? at : NO_ACTION;
        return;
    }
    if (!sGpTouching)
        return;
    sGpTouching = FALSE;
    if (sGpDown != NO_ACTION)
        GpChoose(v, sGpDown);
    sGpDown = NO_ACTION;
}

/* ReadView, after the game's bag: TRUE while the game's party menu is up. */
static bool8 ReadGameParty(View *v)
{
    u8 phase, cursor, flags;
    bool8 ready, hold;
    const u8 *prompt;

    if (!CtrPartyMenu_Get(&phase, &ready, &cursor, &flags, &prompt))
    {
        if (sGpHold)
            sDexHoldKeys = TRUE; /* the buttons held until let go */
        sGpShown = sGpHold = FALSE;
        return FALSE;
    }
    if (!sGpShown || phase != sGpPhase)
    {
        sGpShown = TRUE;
        sGpPhase = phase;
        sGpPick = cursor < PARTY_SIZE ? cursor : sGpPick < PARTY_SIZE ? sGpPick : 0;
        sGpMenuPick = 0;
        sGpTouching = FALSE;
        sGpDown = NO_ACTION;
    }
    hold = phase != CTR_PMENU_BUSY;
    if (sGpHold && !hold)
        sDexHoldKeys = TRUE;
    sGpHold = hold;
    ReadParty(v);
    if (sGpPick >= PARTY_SIZE || v->party[sGpPick].species == SPECIES_NONE)
        sGpPick = 0;
    v->screen = SCREEN_GAMEPARTY;
    v->inGame = TRUE;
    v->gpPhase = phase;
    v->gpFlags = flags;
    v->gpPrompt = phase == CTR_PMENU_BUSY ? NULL : prompt;
    v->gpMenuCount = phase == CTR_PMENU_MENU ? CtrPartyMenu_Actions(v->gpMenu, GP_MENU_MAX) : 0;
    if (ready)
    {
        GpKeys(v);
        GpTouch(v);
    }
    else if (phase == CTR_PMENU_BUSY)
        GpTouch(v);
    else
        sGpTouching = FALSE, sGpDown = NO_ACTION;
    v->gpPick = phase == CTR_PMENU_MENU && cursor < PARTY_SIZE ? cursor : sGpPick;
    v->gpMenuPick = sGpMenuPick;
    v->gpDown = sGpDown;
    v->gpPressed = sGpDown != NO_ACTION && (sGpDown & GP_BUTTON) ? sGpDown & ~GP_BUTTON : NO_ACTION;
    v->iconFrame = (sFrame / 16) & 1;
    for (int i = 0; i < PARTY_SIZE; ++i)
    {
        v->cardLook[i] = i == v->gpPick ? (flags & CTR_PMENU_SWITCHING ? CARD_LOOK_SWAP : CARD_LOOK_PICKED)
                       : i == sGpDown ? CARD_LOOK_PRESSED : CARD_LOOK_NORMAL;
        v->cardLevel[i] = v->cardLook[i] != CARD_LOOK_NORMAL ? 16 : 0;
    }
    return TRUE;
}

/* ── Drawing ── */

/* Writes POKéMON at dst; returns the end. */
static u8 *GpPokemonWord(u8 *dst)
{
    u8 buf[8];

    Ascii("POKeMON", buf, sizeof(buf));
    buf[3] = CHAR_e_ACUTE;
    return StringCopy(dst, buf);
}

static void DrawGamePartyButtons(const View *v)
{
    u8 buf[32];

    switch (v->gpPhase)
    {
    case CTR_PMENU_LIST:
        LabelButtonLevel(GP_LIST_X(0), GP_BTN_Y, GP_LIST_W, GP_BTN_H, C_CANCEL, TRUE, v->press[GPB_CANCEL],
                         Ascii("CANCEL", buf, sizeof(buf)));
        if (v->gpFlags & CTR_PMENU_MULTI)
            LabelButtonLevel(GP_LIST_X(1), GP_BTN_Y, GP_LIST_W, GP_BTN_H, C_POKEMON, TRUE, v->press[GPB_CONFIRM],
                             Ascii("CONFIRM", buf, sizeof(buf)));
        else
        {
            const char *hint = "Tap it again to choose.";

            DrawLabel(&sSmall, Ascii(hint, buf, sizeof(buf)), GP_LIST_X(1) + GP_LIST_W / 2,
                      GP_BTN_Y + GP_BTN_H / 2 - 6, 1, C565(0xC0, 0xCC, 0xE0), C_BLACK);
        }
        break;
    case CTR_PMENU_MENU:
        for (int i = 0; i < v->gpMenuCount; ++i)
        {
            bool8 last = i == v->gpMenuCount - 1;
            u16 c = last ? C_CANCEL : i == 0 ? C_FIGHT : i == 1 ? C_BAG : i == 2 ? C_POKEMON : C_RUN;
            int n = v->gpMenuCount, x = GP_MENU_X(i, n), y = GP_MENU_Y(i, n), w = GP_MENU_W(n), h = GP_MENU_H(n);

            if (i == v->gpMenuPick)
                FlatBox(x - 2, y - 2, w + 4, h + 4, 9, C565(0xF8, 0xD8, 0x60), 16);
            LabelButtonLevel(x, y, w, h, c, TRUE, i < PRESS_SLOTS ? v->press[i] : 0, v->gpMenu[i]);
        }
        break;
    default:
        for (int i = 0; i < GP_PAD; ++i)
            LabelButtonLevel(GP_PAD_X(i), GP_BTN_Y, GP_PAD_W, GP_BTN_H,
                             i == 2 ? C_POKEMON : i == 3 ? C_CANCEL : C_BAG, TRUE, v->press[i],
                             Ascii(sGpPadLabels[i], buf, sizeof(buf)));
        break;
    }
}

static void DrawGameParty(const View *v)
{
    u8 text[160];

    SoftBox(0, 0, W, HEADER_H, 0, C565(0x50, 0x60, 0x80), C565(0x38, 0x46, 0x60), C565(0x2C, 0x38, 0x50),
            C565(0x22, 0x2C, 0x40), 16);
    FillRect(0, HEADER_H - 1, W, 1, C_HEADER_LINE);
    if (v->gpPrompt != NULL)
    {
        u8 out[160];
        int n = 0;

        StringExpandPlaceholders(text, v->gpPrompt);
        /* the font here has no PK MN glyphs: POKéMON spelt out */
        for (int i = 0; text[i] != EOS && n < (int)sizeof(out) - 8; ++i)
        {
            if (text[i] == CHAR_PK && text[i + 1] == CHAR_MN)
            {
                n += GpPokemonWord(out + n) - (out + n);
                ++i;
            }
            else
                out[n++] = text[i] == CHAR_NEWLINE ? CHAR_SPACE : text[i];
        }
        out[n] = EOS;
        DrawLabel(&sNormal, out, W / 2, 5, 1, C_WHITE, C_BLACK);
    }
    else
    {
        u8 buf[16];

        *GpPokemonWord(buf) = EOS;
        DrawLabel(&sNormal, buf, W / 2, 5, 1, C_WHITE, C_BLACK);
    }
    for (int i = 0; i < PARTY_SIZE; ++i)
        DrawCard(i, &v->party[i], v->iconFrame, v->cardLook[i], v->cardLevel[i]);
    if (v->gpPhase == CTR_PMENU_BUSY)
        FlatBox(0, HEADER_H, W, GP_BTN_Y - HEADER_H - 4, 0, C_BLACK, 8);
    DrawGamePartyButtons(v);
}

/* ── The top card: the Pokémon picked ── */

static bool8 GamePartyCardFrame(void)
{
    int slot;
    u32 hash;

    if (!sGpShown || sView.screen != SCREEN_GAMEPARTY || sView.gpPhase == CTR_PMENU_BUSY)
        return FALSE;
    slot = sView.gpPick;
    if (slot >= PARTY_SIZE || sView.party[slot].species == SPECIES_NONE)
        return FALSE;
    hash = PartyCardHash(slot) ^ 0x7A3C1E55u;
    if (sCardKind != CARD_GAMEPARTY || hash != sCardHash)
    {
        Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
        DrawPartyCard(slot);
        Target(sCanvas, W, H);
        CardShow(CTR_CARD_PLAIN);
        sCardKind = CARD_GAMEPARTY;
        sCardHash = hash;
    }
    return TRUE;
}

static bool8 RedrawGameParty(const View *a, const View *b)
{
    View same = *b;

    memcpy(same.press, a->press, sizeof(same.press));
    memcpy(same.cardLook, a->cardLook, sizeof(same.cardLook));
    memcpy(same.cardLevel, a->cardLevel, sizeof(same.cardLevel));
    same.iconFrame = a->iconFrame;
    same.gpPick = a->gpPick;
    same.gpMenuPick = a->gpMenuPick;
    same.gpDown = a->gpDown;
    same.gpPressed = a->gpPressed;
    if (memcmp(&same, a, sizeof(same)) != 0)
        return FALSE;
    if (b->gpPhase == CTR_PMENU_BUSY && (a->iconFrame != b->iconFrame
                                         || memcmp(a->cardLook, b->cardLook, sizeof(a->cardLook)) != 0))
        return FALSE; /* the dimmed cards: all again */
    for (int i = 0; i < PARTY_SIZE; ++i)
        if (a->cardLook[i] != b->cardLook[i] || a->cardLevel[i] != b->cardLevel[i]
            || (a->iconFrame != b->iconFrame && b->party[i].species != SPECIES_NONE))
        {
            Restore(CARD_X(i), CARD_Y(i), CARD_W + 1, CARD_H + 2);
            DrawCard(i, &b->party[i], b->iconFrame, b->cardLook[i], b->cardLevel[i]);
        }
    if (memcmp(a->press, b->press, sizeof(a->press)) != 0 || a->gpMenuPick != b->gpMenuPick)
    {
        Restore(0, GP_BTN_Y - 4, W, H - GP_BTN_Y + 4);
        DrawGamePartyButtons(b);
    }
    return TRUE;
}
