/*
 * The jukebox: OPTION's third tab (included by 3ds_frlg_bottom.c after
 * 3ds_frlg_options.inc and the cards, whose shapes it uses; the options
 * page draws its tab and hands it keys and touches).
 *
 * The game's songs in a list you drag or flick. A tap on one (or A) plays
 * it now in place of the map's song; MAP MUSIC (or Y) goes back to the
 * map's own. KEEP (or X) keeps the song playing as you go from map to map,
 * on the bike and surfing too (overworld.c, CtrJukebox_Kept); it is kept in
 * settings.txt as jukebox=<song>, so it is still on next time. Battles,
 * fanfares and the story's own songs still play over it as they would over
 * a map's song.
 *
 * After FireRed's own come songs from other games: Ruby, Sapphire and
 * Emerald's, and the two Gold and Silver songs Emerald remade. The build
 * converts them from the pinned pokeemerald and links them in after
 * FireRed's (3ds_port/scripts/gen_extra_songs.py, include/3ds_extra_songs.h);
 * each row says which game it is from.
 */

#include "3ds_extra_songs.h"

static const struct
{
    u16 song;
    const char *title;
} sJukeSongs[] = {
    {MUS_PALLET, "Pallet Town"},
    {MUS_OAK, "Professor Oak"},
    {MUS_OAK_LAB, "Oak's Lab"},
    {MUS_ROUTE1, "Route 1"},
    {MUS_PEWTER, "Viridian and Pewter"},
    {MUS_VIRIDIAN_FOREST, "Viridian Forest"},
    {MUS_POKE_CENTER, "Pokemon Center"},
    {MUS_GYM, "Pokemon Gym"},
    {MUS_ROUTE3, "Route 3"},
    {MUS_MT_MOON, "Mt. Moon"},
    {MUS_FUCHSIA, "Cerulean and Fuchsia"},
    {MUS_ROUTE24, "Route 24"},
    {MUS_VERMILLION, "Vermilion City"},
    {MUS_SS_ANNE, "S.S. Anne"},
    {MUS_ROUTE11, "Route 11"},
    {MUS_LAVENDER, "Lavender Town"},
    {MUS_POKE_TOWER, "Pokemon Tower"},
    {MUS_CELADON, "Celadon City"},
    {MUS_GAME_CORNER, "Game Corner"},
    {MUS_ROCKET_HIDEOUT, "Rocket Hideout"},
    {MUS_CYCLING, "Cycling"},
    {MUS_SURF, "Surfing"},
    {MUS_SILPH, "Silph Co."},
    {MUS_CINNABAR, "Cinnabar Island"},
    {MUS_POKE_MANSION, "Pokemon Mansion"},
    {MUS_VICTORY_ROAD, "Victory Road"},
    {MUS_HALL_OF_FAME, "Hall of Fame"},
    {MUS_SEVII_123, "Sevii Islands 1-3"},
    {MUS_SEVII_45, "Sevii Islands 4-5"},
    {MUS_SEVII_67, "Sevii Islands 6-7"},
    {MUS_SEVII_ROUTE, "Sevii routes"},
    {MUS_SEVII_CAVE, "Sevii caves"},
    {MUS_SEVII_DUNGEON, "Sevii ruins"},
    {MUS_TRAINER_TOWER, "Trainer Tower"},
    {MUS_SCHOOL, "Trainer school"},
    {MUS_UNION_ROOM, "Union Room"},
    {MUS_NET_CENTER, "Cable Club"},
    {MUS_MYSTERY_GIFT, "Mystery Gift"},
    {MUS_POKE_JUMP, "Pokemon Jump"},
    {MUS_BERRY_PICK, "Berry Picking"},
    {MUS_TEACHY_TV_SHOW, "Teachy TV"},
    {MUS_TEACHY_TV_MENU, "Teachy TV menu"},
    {MUS_FOLLOW_ME, "Follow me"},
    {MUS_SLOW_PALLET, "Pallet Town, slow"},
    {MUS_ENCOUNTER_BOY, "Trainer: boy"},
    {MUS_ENCOUNTER_GIRL, "Trainer: girl"},
    {MUS_ENCOUNTER_ROCKET, "Trainer: Rocket"},
    {MUS_ENCOUNTER_RIVAL, "Rival appears"},
    {MUS_RIVAL_EXIT, "Rival leaves"},
    {MUS_ENCOUNTER_GYM_LEADER, "Gym Leader appears"},
    {MUS_ENCOUNTER_DEOXYS, "Deoxys appears"},
    {MUS_VS_WILD, "Battle: wild"},
    {MUS_VS_TRAINER, "Battle: trainer"},
    {MUS_VS_GYM_LEADER, "Battle: Gym Leader"},
    {MUS_VS_CHAMPION, "Battle: Champion"},
    {MUS_VS_LEGEND, "Battle: legend"},
    {MUS_VS_MEWTWO, "Battle: Mewtwo"},
    {MUS_VS_DEOXYS, "Battle: Deoxys"},
    {MUS_RS_VS_TRAINER, "Battle: Hoenn trainer"},
    {MUS_RS_VS_GYM_LEADER, "Battle: Hoenn leader"},
    {MUS_VICTORY_WILD, "Victory: wild"},
    {MUS_VICTORY_TRAINER, "Victory: trainer"},
    {MUS_VICTORY_GYM_LEADER, "Victory: Gym Leader"},
    {MUS_EVOLUTION, "Evolution"},
    {MUS_TITLE, "Title screen"},
    {MUS_NEW_GAME_INSTRUCT, "New game"},
    {MUS_CREDITS, "Credits"},
};
#define JUKE_OWN ARRAY_COUNT(sJukeSongs)
#define JUKE_COUNT (JUKE_OWN + EXTRA_SONG_COUNT)

static u16 JukeSong(unsigned i)
{
    return i < JUKE_OWN ? sJukeSongs[i].song : sExtraSongs[i - JUKE_OWN].song;
}

static const char *JukeTitle(unsigned i)
{
    return i < JUKE_OWN ? sJukeSongs[i].title : sExtraSongs[i - JUKE_OWN].title;
}

static u8 JukeGame(unsigned i)
{
    return i < JUKE_OWN ? EXTRA_GAME_FRLG : sExtraSongs[i - JUKE_OWN].game;
}

static const char *const sJukeGameTags[] = {"FR/LG", "R/S/E", "G/S/C"};
static const char *const sJukeGameNames[] = {"FIRERED", "RUBY/SAPPHIRE/EMERALD", "GOLD/SILVER REMIX"};

/* The layout: the now-playing card, then the list. */
#define JUKE_CARD_X 6
#define JUKE_CARD_Y (HEADER_H + 6)
#define JUKE_CARD_W (W - 12)
#define JUKE_CARD_H 44
#define JUKE_BTN_W 62
#define JUKE_BTN_H 32
#define JUKE_KEEP_X (JUKE_CARD_X + JUKE_CARD_W - 2 * JUKE_BTN_W - 10)
#define JUKE_MAP_X (JUKE_CARD_X + JUKE_CARD_W - JUKE_BTN_W - 4)
#define JUKE_BTN_Y (JUKE_CARD_Y + (JUKE_CARD_H - JUKE_BTN_H) / 2)
#define JUKE_LIST_X 6
#define JUKE_LIST_Y (JUKE_CARD_Y + JUKE_CARD_H + 6)
#define JUKE_LIST_W (W - 12)
#define JUKE_LIST_H (H - JUKE_LIST_Y - 4)
#define JUKE_ROW_H 26
#define JUKE_DRAG 6

enum { JUKEB_KEEP = 0xE0, JUKEB_MAP };

static u16 sJukeListCanvas[JUKE_LIST_W * JUKE_LIST_H] __attribute__((aligned(32)));
static s32 sJukeScroll, sJukeScroll0, sJukeVelocity;
static u16 sJukeCursor;
static bool8 sJukeTouching, sJukeDragging;
static s16 sJukeDownX, sJukeDownY, sJukeLastX, sJukeLastY;

/* The song kept in place of the maps', checked against the list. */
u16 CtrJukebox_Kept(void)
{
    int song = CtrSettings_GetInt("jukebox", 0);

    for (unsigned i = 0; song != 0 && i < JUKE_COUNT; ++i)
        if (JukeSong(i) == song)
            return (u16)song;
    return 0;
}

static int JukeIndexOf(u16 song)
{
    for (unsigned i = 0; i < JUKE_COUNT; ++i)
        if (JukeSong(i) == song)
            return i;
    return -1;
}

static s32 JukeMaxScroll(void)
{
    s32 max = (s32)JUKE_COUNT * JUKE_ROW_H + 4 - JUKE_LIST_H;

    return max > 0 ? max : 0;
}

static s32 JukeClamp(s32 scroll)
{
    s32 max = JukeMaxScroll();

    return scroll < 0 ? 0 : scroll > max ? max : scroll;
}

/* The cursor's row in sight. */
static void JukeShowCursor(void)
{
    s32 top = (s32)sJukeCursor * JUKE_ROW_H;

    if (top < sJukeScroll + 2)
        sJukeScroll = JukeClamp(top - 2);
    else if (top + JUKE_ROW_H + 2 > sJukeScroll + JUKE_LIST_H)
        sJukeScroll = JukeClamp(top + JUKE_ROW_H + 2 - JUKE_LIST_H);
}

/* Opened on the song playing. */
static void JukeOpen(void)
{
    int i = JukeIndexOf(GetCurrentMapMusic());

    sJukeCursor = i >= 0 ? i : 0;
    sJukeScroll = JukeClamp((s32)sJukeCursor * JUKE_ROW_H - JUKE_LIST_H / 2 + JUKE_ROW_H / 2);
    sJukeVelocity = 0;
    sJukeTouching = sJukeDragging = FALSE;
}

static void JukePlay(u16 index)
{
    u16 song = JukeSong(index);

    sJukeCursor = index;
    if (CtrJukebox_Kept())
        CtrSettings_SetInt("jukebox", song);
    if (song != GetCurrentMapMusic())
        PlayNewMapMusic(song);
}

static void JukeToggleKeep(void)
{
    u16 song = GetCurrentMapMusic();

    if (CtrJukebox_Kept())
        CtrSettings_SetInt("jukebox", 0);
    else if (JukeIndexOf(song) >= 0)
        CtrSettings_SetInt("jukebox", song);
    else
        CtrSettings_SetInt("jukebox", JukeSong(sJukeCursor));
    if (CtrJukebox_Kept() && CtrJukebox_Kept() != song)
        PlayNewMapMusic(CtrJukebox_Kept());
    PlaySE(SE_SELECT);
}

/* Back to the map's own song (its bike or surf music, as the game picks). */
static void JukeMapMusic(void)
{
    CtrSettings_SetInt("jukebox", 0);
    Overworld_PlaySpecialMapMusic();
    PlaySE(SE_SELECT);
}

/* ── Each frame: keys, the list's glide ── */

static void JukeKeys(const CtrInput *input)
{
    u16 down = input->down, held = input->held;

    if (down & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT))
        sOptRepeat = 18;
    else if ((held & (DPAD_UP | DPAD_DOWN)) && --sOptRepeat == 0)
    {
        sOptRepeat = 4;
        down |= held & (DPAD_UP | DPAD_DOWN);
    }
    if (down & DPAD_UP)
        sJukeCursor = sJukeCursor > 0 ? sJukeCursor - 1 : JUKE_COUNT - 1;
    if (down & DPAD_DOWN)
        sJukeCursor = sJukeCursor + 1 < JUKE_COUNT ? sJukeCursor + 1 : 0;
    if (down & DPAD_LEFT)
        sJukeCursor = sJukeCursor >= 5 ? sJukeCursor - 5 : 0;
    if (down & DPAD_RIGHT)
        sJukeCursor = sJukeCursor + 5 < JUKE_COUNT ? sJukeCursor + 5 : JUKE_COUNT - 1;
    if (down & (DPAD_UP | DPAD_DOWN | DPAD_LEFT | DPAD_RIGHT))
    {
        sJukeVelocity = 0;
        JukeShowCursor();
    }
    if (down & A_BUTTON)
        JukePlay(sJukeCursor);
    if (down & CTR_KEY_X)
        JukeToggleKeep();
    if (down & CTR_KEY_Y)
        JukeMapMusic();
}

static void JukeMotion(void)
{
    if (sJukeTouching || !sJukeVelocity)
        return;
    sJukeScroll += sJukeVelocity / 16;
    sJukeVelocity = sJukeVelocity * 15 / 16;
    if (sJukeScroll <= 0 || sJukeScroll >= JukeMaxScroll() || (sJukeVelocity < 16 && sJukeVelocity > -16))
        sJukeVelocity = 0;
    sJukeScroll = JukeClamp(sJukeScroll);
}

static void ReadJukebox(View *v)
{
    v->jukeScroll = sJukeScroll;
    v->jukeCursor = sJukeCursor;
    v->jukePlaying = GetCurrentMapMusic();
    v->jukeKept = CtrJukebox_Kept();
    v->jukeRowDown = -1;
}

/* ── Drawing ── */

#define C_JUKE_LIST    C565(0x1C, 0x26, 0x3A)
#define C_JUKE_ROW     C565(0xF2, 0xF4, 0xF8)
#define C_JUKE_ROW_BOT C565(0xD8, 0xE0, 0xEC)
#define C_JUKE_PLAY    C565(0x38, 0xB0, 0x60)
#define C_JUKE_PICK    C565(0x48, 0x90, 0xE8)

/* A note: a head and a stem with its flag. */
static void JukeNote(int x, int y, u16 c)
{
    CardDisc(x + 4, y + 12, 4, 3, c, 16);
    FillRect(x + 7, y + 1, 2, 11, c);
    FillRect(x + 8, y + 1, 4, 2, c);
    FillRect(x + 10, y + 3, 2, 3, c);
}

static void DrawJukeRow(const View *v, int i, int y)
{
    u8 buf[32];
    bool8 playing = JukeSong(i) == v->jukePlaying, picked = i == v->jukeCursor;
    bool8 down = i == v->jukeRowDown;
    u16 face = playing ? C_JUKE_PLAY : down ? C_BUTTON_DOWN : C_JUKE_ROW;
    u16 text = playing ? C_WHITE : C_TEXT, shadow = playing ? Mix(C_JUKE_PLAY, C_BLACK, 1, 2) : C_TEXT_SHADOW;
    int n = i + 1, k = 0;

    if (picked)
        FlatBox(2, y - 1, JUKE_LIST_W - 14, JUKE_ROW_H, 8, C_JUKE_PICK, 16);
    CardFace(4, y + 1, JUKE_LIST_W - 18, JUKE_ROW_H - 4, face, playing ? Mix(C_JUKE_PLAY, C_BLACK, 1, 4)
                                                                         : down ? C_BUTTON_DOWN : C_JUKE_ROW_BOT);
    if (n >= 100)
        buf[k++] = CHAR_0 + n / 100;
    if (n >= 10)
        buf[k++] = CHAR_0 + n / 10 % 10;
    buf[k++] = CHAR_0 + n % 10;
    buf[k] = EOS;
    DrawStr(&sSmall, buf, 12, y + (JUKE_ROW_H - 13) / 2, playing ? C_WHITE : C_TEXT_OFF, shadow);
    DrawStr(&sNormal, Ascii(JukeTitle(i), buf, sizeof(buf)), 36, y + (JUKE_ROW_H - 14) / 2 - 1, text, shadow);
    if (playing)
        JukeNote(JUKE_LIST_W - 38, y + 4, C_WHITE);
    else if (JukeGame(i) != EXTRA_GAME_FRLG)
    {
        /* which game it is from */
        static const u16 tags[] = {0, C565(0x40, 0x98, 0x70), C565(0xB8, 0x88, 0x30)};
        const u8 *tag = Ascii(sJukeGameTags[JukeGame(i)], buf, sizeof(buf));
        int w = StrWidth(&sSmall, tag) + 8;

        FlatBox(JUKE_LIST_W - 22 - w, y + 6, w, JUKE_ROW_H - 12, 6, tags[JukeGame(i)], 16);
        DrawStr(&sSmall, tag, JUKE_LIST_W - 18 - w, y + (JUKE_ROW_H - 13) / 2, C_WHITE,
                Mix(tags[JukeGame(i)], C_BLACK, 1, 2));
    }
    if (playing && JukeSong(i) == v->jukeKept)
        DrawStr(&sSmall, Ascii("KEPT", buf, sizeof(buf)), JUKE_LIST_W - 80, y + (JUKE_ROW_H - 13) / 2, C_WHITE,
                shadow);
}

static void DrawJukeList(const View *v)
{
    int first = v->jukeScroll / JUKE_ROW_H, track = JUKE_LIST_H - 8, total = JUKE_COUNT * JUKE_ROW_H + 4;
    int len = track * JUKE_LIST_H / total, pos;

    Target(sJukeListCanvas, JUKE_LIST_W, JUKE_LIST_H);
    FillRect(0, 0, JUKE_LIST_W, JUKE_LIST_H, C_JUKE_LIST);
    for (int i = first; i < (int)JUKE_COUNT && i * JUKE_ROW_H - v->jukeScroll < JUKE_LIST_H; ++i)
        DrawJukeRow(v, i, i * JUKE_ROW_H + 3 - v->jukeScroll);
    if (len < 16)
        len = 16;
    pos = 4 + (track - len) * v->jukeScroll / (JukeMaxScroll() ? JukeMaxScroll() : 1);
    FlatBox(JUKE_LIST_W - 8, 4, 4, track, 2, C_BLACK, 10);
    FlatBox(JUKE_LIST_W - 8, pos, 4, len, 2, C565(0x90, 0xB0, 0xD8), 16);
    Target(sCanvas, W, H);
    for (int c = 0; c < JUKE_LIST_W; ++c)
        memcpy(&sCanvas[(JUKE_LIST_X + c) * H + (H - (JUKE_LIST_Y + JUKE_LIST_H))], &sJukeListCanvas[c * JUKE_LIST_H],
               JUKE_LIST_H * sizeof(u16));
}

static void DrawJukebox(const View *v)
{
    u8 buf[40];
    int i = JukeIndexOf(v->jukePlaying);
    bool8 kept = v->jukeKept != 0;

    /* now playing */
    CardFace(JUKE_CARD_X, JUKE_CARD_Y, JUKE_CARD_W, JUKE_CARD_H, C565(0x30, 0x50, 0x88), C565(0x18, 0x28, 0x50));
    CardDisc(JUKE_CARD_X + 22, JUKE_CARD_Y + JUKE_CARD_H / 2, 15, 15, C_BLACK, 12);
    CardDisc(JUKE_CARD_X + 22, JUKE_CARD_Y + JUKE_CARD_H / 2, 5, 5, kept ? C_JUKE_PLAY : C565(0xE0, 0x50, 0x40), 16);
    DrawStr(&sSmall, Ascii(kept ? "KEPT EVERYWHERE" : i >= 0 && JukeGame(i) != EXTRA_GAME_FRLG
                                  ? sJukeGameNames[JukeGame(i)] : "NOW PLAYING", buf, sizeof(buf)), JUKE_CARD_X + 44,
            JUKE_CARD_Y + 5, C565(0xB0, 0xC8, 0xF0), C565(0x10, 0x18, 0x30));
    DrawStr(&sNormal,
            Ascii(i >= 0 ? JukeTitle(i) : v->jukePlaying == 0 || v->jukePlaying == MUS_NONE ? "Silence" : "A story song",
                  buf, sizeof(buf)),
            JUKE_CARD_X + 44, JUKE_CARD_Y + 22, C_WHITE, C565(0x10, 0x18, 0x30));
    LabelButton(JUKE_KEEP_X, JUKE_BTN_Y, JUKE_BTN_W, JUKE_BTN_H, kept ? C_JUKE_PLAY : C_CANCEL, TRUE,
                v->optPressed == JUKEB_KEEP, Ascii(kept ? "KEEP ON" : "KEEP", buf, sizeof(buf)));
    LabelButton(JUKE_MAP_X, JUKE_BTN_Y, JUKE_BTN_W, JUKE_BTN_H, C_POKEMON, TRUE, v->optPressed == JUKEB_MAP,
                Ascii("MAP", buf, sizeof(buf)));
    /* the songs */
    FlatBox(JUKE_LIST_X - 2, JUKE_LIST_Y - 2, JUKE_LIST_W + 4, JUKE_LIST_H + 4, 6, C_BLACK, 10);
    DrawJukeList(v);
}

/* ── Touch ── */

static int JukeRowAt(const View *v, int x, int y)
{
    int row;

    if (!Inside(x, y, JUKE_LIST_X, JUKE_LIST_Y, JUKE_LIST_W - 12, JUKE_LIST_H))
        return -1;
    row = (y - JUKE_LIST_Y - 3 + v->jukeScroll) / JUKE_ROW_H;
    return row >= 0 && row < (int)JUKE_COUNT ? row : -1;
}

static u8 JukeButtonAt(int x, int y)
{
    if (Inside(x, y, JUKE_KEEP_X, JUKE_BTN_Y, JUKE_BTN_W, JUKE_BTN_H))
        return JUKEB_KEEP;
    if (Inside(x, y, JUKE_MAP_X, JUKE_BTN_Y, JUKE_BTN_W, JUKE_BTN_H))
        return JUKEB_MAP;
    return NO_ACTION;
}

/* A touch on the jukebox's page below the header: TRUE when it is the
 * jukebox's (the header's tabs and CLOSE are the options page's). */
static bool8 JukeTouch(View *v, const CtrInput *input)
{
    if (input->touchActive)
    {
        int x = input->touchX, y = input->touchY;

        if (!sJukeTouching)
        {
            if (y < HEADER_H)
                return FALSE;
            sJukeTouching = TRUE;
            sJukeDragging = FALSE;
            sJukeDownX = x;
            sJukeDownY = y;
            sJukeScroll0 = sJukeScroll;
            sJukeVelocity = 0;
        }
        if (!sJukeDragging && JukeRowAt(v, sJukeDownX, sJukeDownY) >= 0
            && (y - sJukeDownY > JUKE_DRAG || sJukeDownY - y > JUKE_DRAG))
            sJukeDragging = TRUE;
        if (sJukeDragging)
        {
            s32 was = sJukeScroll;

            sJukeScroll = JukeClamp(sJukeScroll0 - (y - sJukeDownY));
            sJukeVelocity = (sJukeVelocity + (sJukeScroll - was) * 16) / 2;
            v->jukeScroll = sJukeScroll;
        }
        else
        {
            u8 b = JukeButtonAt(sJukeDownX, sJukeDownY);

            if (b != NO_ACTION && b == JukeButtonAt(x, y))
                v->optPressed = b;
            if (JukeRowAt(v, x, y) == JukeRowAt(v, sJukeDownX, sJukeDownY))
                v->jukeRowDown = JukeRowAt(v, x, y);
        }
        sJukeLastX = x;
        sJukeLastY = y;
        return TRUE;
    }
    if (!sJukeTouching)
        return FALSE;
    sJukeTouching = FALSE;
    if (sJukeDragging)
    {
        sJukeDragging = FALSE;
        return TRUE;
    }
    sJukeVelocity = 0;
    {
        u8 b = JukeButtonAt(sJukeDownX, sJukeDownY);
        int row = JukeRowAt(v, sJukeDownX, sJukeDownY);

        if (b != NO_ACTION && b == JukeButtonAt(sJukeLastX, sJukeLastY))
        {
            if (b == JUKEB_KEEP)
                JukeToggleKeep();
            else
                JukeMapMusic();
        }
        else if (row >= 0 && row == JukeRowAt(v, sJukeLastX, sJukeLastY))
            JukePlay(row);
    }
    return TRUE;
}
