/*
 * The touch OPTIONS page (included by 3ds_frlg_bottom.c, which owns the
 * canvas, the fonts and the shapes used here).
 *
 * OPTION on the touch panel opens it in place of the game's own menu. Two
 * tabs: GAME, the game's own options (text speed, battle scene, battle
 * style, sound, buttons), kept in the save as the game's menu keeps them;
 * and EXTRAS, the port's own, kept in settings.txt on the SD card:
 *
 *   EXP SHARE     every Pokémon that fought gets the whole EXP, the rest of
 *                 the party half (battle_script_commands.c, Cmd_getexp)
 *   AUTO-RUN      running without B, B held to walk (field_player_avatar.c)
 *   FAST BATTLES  the HP and EXP bars three times as fast and the battle
 *                 script's pauses half as long (battle_interface.c,
 *                 battle_script_commands.c)
 *   WIDE FIELD    the field across the whole top screen, or the GBA's view
 *                 magnified (3ds_frlg_game.c, WideField)
 *   VS SCREENS    a trainer's VS screen, a legendary's reveal, as a battle
 *                 starts (3ds_frlg_entrance.inc)
 *
 * ASSIST, helps that are the port's own too (settings.txt):
 *
 *   INSTANT TEXT  each page of text printed at once (text_printer.c)
 *   MOVE HINTS    the battle's move buttons say how well a move would do
 *                 against a foe the Pokédex has seen (3ds_frlg_bottom.c)
 *   HIDDEN ITEMS  a sparkle now and then on hidden items (itemfinder.c)
 *   TRADE EVOS    trade evolutions at Lv. 40, holding the item where one is
 *                 needed (pokemon.c, evolution_scene.c)
 *   FAST-FORWARD  the game at 1x, 2x or 3x (3ds_platform.c's fast-forward,
 *                 which ZR and ZL step too on a New 3DS)
 *   SUSPEND       saves as the START menu's SAVE does and quits; the next
 *                 start skips the intro and the title and continues
 *                 (start_menu.c, intro.c, main_menu.c)
 *
 * JUKEBOX, the game's songs to play in place of the map's
 * (3ds_frlg_jukebox.inc).
 *
 * Each row is a label and its choices side by side: a tap on a choice
 * picks it. The D-pad moves the pick (up, down) and changes it (left,
 * right); L and R switch the tab; B or START close it. The game gets no
 * buttons while it is open (CtrBottom_HoldsKeys).
 */

enum { OPT_TAB_GAME, OPT_TAB_EXTRAS, OPT_TAB_ASSIST, OPT_TAB_JUKEBOX, OPT_TABS };
enum
{
    OPT_TEXT_SPEED, OPT_BATTLE_SCENE, OPT_BATTLE_STYLE, OPT_SOUND, OPT_BUTTONS,
    OPT_EXP_SHARE, OPT_AUTO_RUN, OPT_FAST_BATTLES, OPT_WIDE_FIELD, OPT_VS_SCREENS,
    OPT_INSTANT_TEXT, OPT_MOVE_HINTS, OPT_HIDDEN_ITEMS, OPT_TRADE_EVOS, OPT_FAST_FORWARD, OPT_SUSPEND,
    OPT_COUNT
};
/* The taps that are not a choice: the tabs and CLOSE. */
enum { OPTB_GAME = 0xF0, OPTB_EXTRAS, OPTB_ASSIST, OPTB_JUKEBOX, OPTB_CLOSE };

/* The jukebox's tab (3ds_frlg_jukebox.inc). */
static void JukeOpen(void);
static void JukeKeys(const CtrInput *input);
static void JukeMotion(void);
static void ReadJukebox(View *v);
static void DrawJukebox(const View *v);
static bool8 JukeTouch(View *v, const CtrInput *input);

/* m4a_internal.h */
void SetPokemonCryStereo(u32 val);

#define OPT_MAX_CHOICES 3

static const struct
{
    const char *label;
    const char *choices[OPT_MAX_CHOICES];
    u8 count;
    const char *help;
} sOptions[OPT_COUNT] = {
    [OPT_TEXT_SPEED]   = {"TEXT SPEED", {"SLOW", "MID", "FAST"}, 3, "How fast the text prints."},
    [OPT_BATTLE_SCENE] = {"BATTLE SCENE", {"ON", "OFF"}, 2, "The moves' animations in battle."},
    [OPT_BATTLE_STYLE] = {"BATTLE STYLE", {"SHIFT", "SET"}, 2, "SHIFT offers a switch when a foe faints."},
    [OPT_SOUND]        = {"SOUND", {"MONO", "STEREO"}, 2, "The cries and the sound, in stereo or not."},
    [OPT_BUTTONS]      = {"BUTTONS", {"HELP", "LR", "L=A"}, 3, "What L and R do."},
    [OPT_EXP_SHARE]    = {"EXP SHARE", {"OFF", "ON"}, 2, "Fought: all the EXP. The rest: half."},
    [OPT_AUTO_RUN]     = {"AUTO-RUN", {"OFF", "ON"}, 2, "Run without B. Hold B to walk."},
    [OPT_FAST_BATTLES] = {"FAST BATTLES", {"OFF", "FAST", "MAX"}, 3, "Quicker HP and EXP bars and pauses."},
    [OPT_WIDE_FIELD]   = {"WIDE FIELD", {"OFF", "ON"}, 2, "The field across the whole top screen."},
    [OPT_VS_SCREENS]   = {"VS SCREENS", {"OFF", "ON"}, 2, "Trainers and legends make an entrance."},
    [OPT_INSTANT_TEXT] = {"INSTANT TEXT", {"OFF", "ON"}, 2, "Each page of text shows at once."},
    [OPT_MOVE_HINTS]   = {"MOVE HINTS", {"OFF", "ON"}, 2, "Moves say if they're super effective."},
    [OPT_HIDDEN_ITEMS] = {"HIDDEN ITEMS", {"OFF", "ON"}, 2, "Hidden items sparkle now and then."},
    [OPT_TRADE_EVOS]   = {"TRADE EVOS", {"OFF", "ON"}, 2, "Trade evolutions at Lv. 40, no trade."},
    [OPT_FAST_FORWARD] = {"FAST-FORWARD", {"1x", "2x", "3x"}, 3, "The game's speed. ZR and ZL change it too."},
    [OPT_SUSPEND]      = {"SUSPEND", {"SAVE AND QUIT"}, 1, "Saves and quits. The next start comes back here."},
};

static const u8 sOptFirst[OPT_TABS] = {OPT_TEXT_SPEED, OPT_EXP_SHARE, OPT_INSTANT_TEXT, OPT_TEXT_SPEED};
static const u8 sOptLast[OPT_TABS] = {OPT_BUTTONS, OPT_VS_SCREENS, OPT_SUSPEND, OPT_TEXT_SPEED};

/* The layout: tabs in the header, a row per option, the help line, CLOSE. */
#define OPT_TAB_W 56
#define OPT_TAB_X(t) (4 + (t) * (OPT_TAB_W + 3))
static const char *const sOptTabNames[OPT_TABS] = {"GAME", "EXTRAS", "ASSIST", "JUKEBOX"};
#define OPT_CLOSE_W 68
#define OPT_CLOSE_X (W - 4 - OPT_CLOSE_W)
#define OPT_ROW_X 6
#define OPT_ROW_W (W - 12)
#define OPT_ROW_H 27
#define OPT_ROW_GAP 3
#define OPT_ROW_Y(i) (HEADER_H + 8 + (i) * (OPT_ROW_H + OPT_ROW_GAP))
#define OPT_CHOICE_X (OPT_ROW_X + 118)
#define OPT_CHOICE_W (OPT_ROW_X + OPT_ROW_W - 4 - OPT_CHOICE_X)
#define OPT_HELP_Y (H - 26)

static bool8 sOptFresh;
static u8 sOptTab, sOptCursor;
static u8 sOptRepeat;
static bool8 sOptTouching;
static s16 sOptDownX, sOptDownY, sOptLastX, sOptLastY;

/* ── The options themselves ── */

bool8 CtrOption_ExpShare(void)
{
    return CtrSettings_GetInt("exp_share", 0) != 0;
}

bool8 CtrOption_RunAlways(void)
{
    return CtrSettings_RunAlways();
}

/* 0 off, 1 fast, 2 max (the bars and the pauses: battle_interface.c,
 * battle_script_commands.c) */
bool8 CtrOption_FastBattles(void)
{
    int level = CtrSettings_GetInt("fast_battle", 0);

    return level < 0 ? 0 : level > 2 ? 2 : level;
}

bool8 CtrOption_InstantText(void)
{
    return CtrSettings_GetInt("instant_text", 0) != 0;
}

bool8 CtrOption_MoveHints(void)
{
    return CtrSettings_GetInt("move_hints", 1) != 0;
}

bool8 CtrOption_HiddenItems(void)
{
    return CtrSettings_GetInt("hidden_items", 0) != 0;
}

bool8 CtrOption_TradeEvos(void)
{
    return CtrSettings_GetInt("trade_evos", 0) != 0;
}

/* 0, 1, 2: 1x, 2x, 3x (the speed in halves, 3ds_settings.c: 2, 4, 6) */
static u8 CtrOption_FastForward(void)
{
    int halves = CtrSettings_SpeedHalves();

    return halves < 4 ? 0 : halves < 6 ? 1 : 2;
}

static void SetFastForward(u8 value)
{
    static const int halves[] = {2, 4, 6};

    /* the speed steps through 1x, 1.5x, 2x, 3x, 4x (ZR and ZL) */
    while (CtrSettings_SpeedHalves() < halves[value])
        CtrSettings_StepSpeed(1, false);
    while (CtrSettings_SpeedHalves() > halves[value])
        CtrSettings_StepSpeed(-1, false);
}

bool8 CtrOption_WideField(void)
{
    /* Kept as zoom_field=1 for off: a key settings.txt doesn't have yet
     * reads 0, so the wide field is what a new card has. */
    return CtrSettings_GetInt("zoom_field", 0) == 0;
}

bool8 CtrOption_Entrances(void)
{
    return CtrSettings_GetInt("vs_screens", 1) != 0;
}

static u8 OptGet(u8 o)
{
    switch (o)
    {
    case OPT_TEXT_SPEED: return gSaveBlock2Ptr->optionsTextSpeed;
    case OPT_BATTLE_SCENE: return gSaveBlock2Ptr->optionsBattleSceneOff;
    case OPT_BATTLE_STYLE: return gSaveBlock2Ptr->optionsBattleStyle;
    case OPT_SOUND: return gSaveBlock2Ptr->optionsSound;
    case OPT_BUTTONS: return gSaveBlock2Ptr->optionsButtonMode;
    case OPT_EXP_SHARE: return CtrOption_ExpShare();
    case OPT_AUTO_RUN: return CtrOption_RunAlways();
    case OPT_FAST_BATTLES: return CtrOption_FastBattles();
    case OPT_WIDE_FIELD: return CtrOption_WideField();
    case OPT_VS_SCREENS: return CtrOption_Entrances();
    case OPT_INSTANT_TEXT: return CtrOption_InstantText();
    case OPT_MOVE_HINTS: return CtrOption_MoveHints();
    case OPT_HIDDEN_ITEMS: return CtrOption_HiddenItems();
    case OPT_TRADE_EVOS: return CtrOption_TradeEvos();
    case OPT_FAST_FORWARD: return CtrOption_FastForward();
    }
    return 0;
}

static void CloseOptions(void);

/* SUSPEND: the field saves and quits (start_menu.c, CtrStartMenu_Open). */
#define REQUEST_SUSPEND 0x70

void CtrSuspend_Quit(void)
{
    CtrSettings_SetInt("resume", 1);
    CtrFs_WaitWrites();
    CtrPlatform_RequestExit();
}

/* At boot, once: whether the last session was suspended. */
bool8 CtrResume_Take(void)
{
    if (!CtrSettings_GetInt("resume", 0))
        return FALSE;
    CtrSettings_SetInt("resume", 0);
    return TRUE;
}

static void OptSet(u8 o, u8 value)
{
    if (o == OPT_SUSPEND)
    {
        CloseOptions();
        Request(REQUEST_SUSPEND);
        return;
    }
    if (value >= sOptions[o].count || value == OptGet(o))
        return;
    switch (o)
    {
    case OPT_TEXT_SPEED: gSaveBlock2Ptr->optionsTextSpeed = value; break;
    case OPT_BATTLE_SCENE: gSaveBlock2Ptr->optionsBattleSceneOff = value; break;
    case OPT_BATTLE_STYLE: gSaveBlock2Ptr->optionsBattleStyle = value; break;
    case OPT_SOUND:
        gSaveBlock2Ptr->optionsSound = value;
        SetPokemonCryStereo(value);
        break;
    case OPT_BUTTONS: gSaveBlock2Ptr->optionsButtonMode = value; break;
    case OPT_EXP_SHARE: CtrSettings_SetInt("exp_share", value); break;
    case OPT_AUTO_RUN: CtrSettings_SetRunAlways(value != 0); break;
    case OPT_FAST_BATTLES: CtrSettings_SetInt("fast_battle", value); break;
    case OPT_WIDE_FIELD: CtrSettings_SetInt("zoom_field", !value); break;
    case OPT_VS_SCREENS: CtrSettings_SetInt("vs_screens", value); break;
    case OPT_INSTANT_TEXT: CtrSettings_SetInt("instant_text", value); break;
    case OPT_MOVE_HINTS: CtrSettings_SetInt("move_hints", value); break;
    case OPT_HIDDEN_ITEMS: CtrSettings_SetInt("hidden_items", value); break;
    case OPT_TRADE_EVOS: CtrSettings_SetInt("trade_evos", value); break;
    case OPT_FAST_FORWARD: SetFastForward(value); break;
    }
    PlaySE(SE_SELECT);
}

/* ── Opening and closing ── */

static void OpenOptions(void)
{
    sShowOptions = TRUE;
    sOptFresh = TRUE;
    sShowMap = FALSE;
    sShowDex = FALSE;
    sShowBag = FALSE;
}

static void CloseOptions(void)
{
    sShowOptions = FALSE;
    sDexHoldKeys = TRUE; /* the buttons held until let go, as the Pokédex's */
    sOptTouching = FALSE;
}

static void OptKeys(const CtrInput *input)
{
    u16 down = input->down, held = input->held;
    u8 first = sOptFirst[sOptTab], last = sOptLast[sOptTab];

    if (sOptTab == OPT_TAB_JUKEBOX)
    {
        JukeKeys(input);
        down &= ~(DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT | A_BUTTON);
    }
    else
    {
    if (down & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT))
        sOptRepeat = 18;
    else if ((held & (DPAD_UP | DPAD_DOWN)) && --sOptRepeat == 0)
    {
        sOptRepeat = 5;
        down |= held & (DPAD_UP | DPAD_DOWN);
    }
    if (down & DPAD_UP)
        sOptCursor = sOptCursor > first ? sOptCursor - 1 : last;
    if (down & DPAD_DOWN)
        sOptCursor = sOptCursor < last ? sOptCursor + 1 : first;
    if ((down & (DPAD_LEFT | DPAD_RIGHT)) && sOptions[sOptCursor].count > 1)
    {
        u8 count = sOptions[sOptCursor].count, value = OptGet(sOptCursor);

        value = (down & DPAD_LEFT) ? (value + count - 1) % count : (value + 1) % count;
        OptSet(sOptCursor, value);
    }
    if (down & A_BUTTON)
        OptSet(sOptCursor, (OptGet(sOptCursor) + 1) % sOptions[sOptCursor].count);
    }
    if (down & (L_BUTTON | R_BUTTON))
    {
        sOptTab = (down & L_BUTTON) ? (sOptTab + OPT_TABS - 1) % OPT_TABS : (sOptTab + 1) % OPT_TABS;
        sOptCursor = sOptFirst[sOptTab];
        if (sOptTab == OPT_TAB_JUKEBOX)
            JukeOpen();
        PlaySE(SE_SELECT);
    }
    if (down & (B_BUTTON | START_BUTTON))
        CloseOptions();
}

static void ReadOptions(View *v)
{
    if (sOptFresh)
    {
        sOptFresh = FALSE;
        sOptTab = OPT_TAB_GAME;
        sOptCursor = sOptFirst[sOptTab];
        sOptRepeat = 0;
    }
    OptKeys(CtrInput_Get());
    v->screen = SCREEN_OPTIONS;
    v->optTab = sOptTab;
    v->optCursor = sOptCursor;
    v->optPressed = NO_ACTION;
    for (int o = 0; o < OPT_COUNT; ++o)
        v->optValues[o] = OptGet(o);
    if (sOptTab == OPT_TAB_JUKEBOX)
    {
        JukeMotion();
        ReadJukebox(v);
    }
    v->iconFrame = 0;
    v->enabled = 0;
    v->partyOn = FALSE;
}

/* ── Drawing ── */

#define C_OPT_HEADER_TOP C565(0x30, 0x48, 0x78)
#define C_OPT_HEADER_BOT C565(0x18, 0x28, 0x48)
#define C_OPT_ROW        C565(0xF4, 0xF6, 0xFA)
#define C_OPT_ROW_BOT    C565(0xDC, 0xE4, 0xEE)
#define C_OPT_PICK       C565(0x48, 0x90, 0xE8)
#define C_OPT_CHOICE     C565(0xC8, 0xD2, 0xDE)
#define C_OPT_ON         C565(0x30, 0x88, 0xE0)
#define C_OPT_ON_EXTRA   C565(0x38, 0xB0, 0x60)

static void DrawOptTab(const View *v, u8 t)
{
    u8 buf[16];
    bool8 on = v->optTab == t, down = v->optPressed == OPTB_GAME + t;
    int y = 3 + (down ? 1 : 0);

    if (on)
        FlatBox(OPT_TAB_X(t), y, OPT_TAB_W, HEADER_H - 3, 6, C_WHITE, 16);
    else
        FlatBox(OPT_TAB_X(t), y, OPT_TAB_W, HEADER_H - 3, 6, Mix(C_OPT_HEADER_TOP, C_WHITE, 1, 4), 16);
    DrawStrCentred(&sNormal, Ascii(sOptTabNames[t], buf, sizeof(buf)),
                   OPT_TAB_X(t) + OPT_TAB_W / 2, y + 4, on ? C_OPT_HEADER_BOT : C_WHITE,
                   on ? C_TEXT_SHADOW : C_OPT_HEADER_BOT);
}

static void DrawOptHeader(const View *v)
{
    u8 buf[16];

    SoftBox(0, 0, W, HEADER_H, 0, C_OPT_HEADER_TOP, Mix(C_OPT_HEADER_TOP, C_OPT_HEADER_BOT, 1, 3),
            Mix(C_OPT_HEADER_TOP, C_OPT_HEADER_BOT, 2, 3), C_OPT_HEADER_BOT, 16);
    FillRect(0, HEADER_H - 1, W, 1, C_HEADER_LINE);
    FlatBox(0, HEADER_H, W, 2, 0, C_BLACK, 6);
    for (u8 t = 0; t < OPT_TABS; ++t)
        DrawOptTab(v, t);
    LabelButton(OPT_CLOSE_X, 2, OPT_CLOSE_W, HEADER_H - 4, C_CANCEL, TRUE, v->optPressed == OPTB_CLOSE,
                Ascii("CLOSE", buf, sizeof(buf)));
}

static void DrawOptRow(const View *v, u8 o, int y)
{
    u8 buf[24];
    u8 count = sOptions[o].count, value = v->optValues[o];
    bool8 picked = v->optCursor == o;
    int cw = OPT_CHOICE_W / count;
    u16 onColour = o >= OPT_EXP_SHARE ? C_OPT_ON_EXTRA : C_OPT_ON;

    if (picked)
        FlatBox(OPT_ROW_X - 2, y - 2, OPT_ROW_W + 4, OPT_ROW_H + 4, 9, C_OPT_PICK, 16);
    CardFace(OPT_ROW_X, y, OPT_ROW_W, OPT_ROW_H, C_OPT_ROW, C_OPT_ROW_BOT);
    DrawStr(&sNormal, Ascii(sOptions[o].label, buf, sizeof(buf)), OPT_ROW_X + 10, y + (OPT_ROW_H - 14) / 2,
            C_TEXT, C_TEXT_SHADOW);
    for (u8 c = 0; c < count; ++c)
    {
        int x = OPT_CHOICE_X + c * cw;
        bool8 on = c == value, down = v->optPressed == o * 4 + c;
        int dy = down ? 1 : 0;

        if (on)
        {
            FlatBox(x + 1, y + 4 + dy, cw - 2, OPT_ROW_H - 8, 6, Mix(onColour, C_BLACK, 2, 5), 16);
            SoftBox(x + 2, y + 5 + dy, cw - 4, OPT_ROW_H - 10, 5, Mix(onColour, C_WHITE, 2, 5), onColour,
                    onColour, Mix(onColour, C_BLACK, 1, 5), 16);
            DrawStrCentred(&sSmall, Ascii(sOptions[o].choices[c], buf, sizeof(buf)), x + cw / 2,
                           y + (OPT_ROW_H - 13) / 2 + dy, C_WHITE, Mix(onColour, C_BLACK, 1, 2));
        }
        else
        {
            FlatBox(x + 2, y + 5 + dy, cw - 4, OPT_ROW_H - 10, 5, down ? C_BUTTON_DOWN : C_OPT_CHOICE, 10);
            DrawStrCentred(&sSmall, Ascii(sOptions[o].choices[c], buf, sizeof(buf)), x + cw / 2,
                           y + (OPT_ROW_H - 13) / 2 + dy, C_TEXT_OFF, C_OPT_ROW);
        }
    }
}

static void DrawOptions(const View *v)
{
    u8 buf[48];
    u8 first = sOptFirst[v->optTab], last = sOptLast[v->optTab];

    DrawOptHeader(v);
    if (v->optTab == OPT_TAB_JUKEBOX)
    {
        DrawJukebox(v);
        return;
    }
    for (u8 o = first; o <= last; ++o)
        DrawOptRow(v, o, OPT_ROW_Y(o - first));
    FlatBox(6, OPT_HELP_Y, W - 12, 20, 6, C_BLACK, 7);
    DrawStrCentred(&sSmall, Ascii(sOptions[v->optCursor].help, buf, sizeof(buf)), W / 2, OPT_HELP_Y + 4, C_WHITE,
                   C_WHITE_SHADOW);
}

/* ── Touch ── */

/* A choice (option * 4 + choice), a tab, CLOSE, or NO_ACTION. */
static u8 OptAt(const View *v, int x, int y)
{
    u8 first = sOptFirst[v->optTab], last = sOptLast[v->optTab];

    if (y < HEADER_H)
    {
        for (u8 t = 0; t < OPT_TABS; ++t)
            if (Inside(x, y, OPT_TAB_X(t), 0, OPT_TAB_W, HEADER_H))
                return OPTB_GAME + t;
        if (Inside(x, y, OPT_CLOSE_X, 0, OPT_CLOSE_W, HEADER_H))
            return OPTB_CLOSE;
        return NO_ACTION;
    }
    if (v->optTab == OPT_TAB_JUKEBOX)
        return NO_ACTION;
    for (u8 o = first; o <= last; ++o)
    {
        int ry = OPT_ROW_Y(o - first), cw = OPT_CHOICE_W / sOptions[o].count;

        if (!Inside(x, y, OPT_ROW_X, ry, OPT_ROW_W, OPT_ROW_H))
            continue;
        if (x < OPT_CHOICE_X)
            return o * 4 + 3; /* the label: the row alone */
        return o * 4 + (x - OPT_CHOICE_X) / cw >= o * 4 + sOptions[o].count ? o * 4 + sOptions[o].count - 1
                                                                                : o * 4 + (x - OPT_CHOICE_X) / cw;
    }
    return NO_ACTION;
}

static void OptTapped(const View *v, int x, int y)
{
    u8 hit = OptAt(v, x, y);

    if (hit == NO_ACTION)
        return;
    if (hit == OPTB_CLOSE)
    {
        CloseOptions();
        PlaySE(SE_SELECT);
        return;
    }
    if (hit >= OPTB_GAME && hit < OPTB_GAME + OPT_TABS)
    {
        if (sOptTab != hit - OPTB_GAME)
        {
            sOptTab = hit - OPTB_GAME;
            sOptCursor = sOptFirst[sOptTab];
            if (sOptTab == OPT_TAB_JUKEBOX)
                JukeOpen();
            PlaySE(SE_SELECT);
        }
        return;
    }
    sOptCursor = hit / 4;
    if ((hit & 3) == 3)
        OptSet(sOptCursor, (OptGet(sOptCursor) + 1) % sOptions[sOptCursor].count);
    else
        OptSet(sOptCursor, hit & 3);
}

static void OptTouch(View *v, const CtrInput *input)
{
    if (sOptTab == OPT_TAB_JUKEBOX && !sOptTouching && JukeTouch(v, input))
        return;
    if (input->touchActive)
    {
        if (!sOptTouching)
        {
            sOptTouching = TRUE;
            sOptDownX = input->touchX;
            sOptDownY = input->touchY;
        }
        sOptLastX = input->touchX;
        sOptLastY = input->touchY;
        /* pressed while the finger stays on what it went down on */
        if (OptAt(v, sOptLastX, sOptLastY) == OptAt(v, sOptDownX, sOptDownY))
            v->optPressed = OptAt(v, sOptDownX, sOptDownY);
        return;
    }
    if (!sOptTouching)
        return;
    sOptTouching = FALSE;
    if (OptAt(v, sOptLastX, sOptLastY) == OptAt(v, sOptDownX, sOptDownY))
        OptTapped(v, sOptDownX, sOptDownY);
}

bool8 CtrOptions_IsOpen(void)
{
    return sShowOptions;
}
