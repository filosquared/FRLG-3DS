/*
 * FireRed/LeafGreen bottom screen: a touch panel that stands in for the
 * START menu in the field.
 *
 *   - a header with the map's name, the play time and the money;
 *   - the party, six cards with each Pokémon's icon, name, level and HP;
 *   - the START menu's entries as buttons: POKéDEX, POKéMON, BAG, the
 *     player's card, SAVE and OPTION.
 *
 * A button only asks for its entry. The field runs it where it would have
 * opened the menu (field_control_avatar.c -> start_menu.c's
 * CtrStartMenu_Open, patch 0002), so only when the player is free to, and
 * going back from it returns to the field rather than to the menu. Buttons
 * the menu wouldn't list right now are greyed out.
 *
 * Game side: it reads the game's state directly and draws with the game's
 * own fonts and icons into a canvas laid out like the bottom framebuffer
 * (3ds_bottom.h), redrawn only when what it shows changes.
 */
#include <string.h>
#include "global.h"
#include "main.h"
#include "task.h"
#include "palette.h"
#include "overworld.h"
#include "script.h"
#include "event_data.h"
#include "pokemon.h"
#include "pokemon_icon.h"
#include "pokedex.h"
#include "region_map.h"
#include "money.h"
#include "strings.h"
#include "start_menu.h"
#include "characters.h"
#include "string_util.h"
#include "constants/battle.h"
#include "constants/quest_log.h"
#include "quest_log.h"
#include "3ds_bottom.h"
#include "3ds_input.h"

const u16 *CtrFont_LatinGlyphs(bool8 small, const u8 **widths);
bool8 CtrStartMenu_Has(u8 action);

#define W CTR_BOTTOM_WIDTH
#define H CTR_BOTTOM_HEIGHT

/* The START menu's entries, as start_menu.c numbers them. */
enum { ACT_POKEDEX, ACT_POKEMON, ACT_BAG, ACT_PLAYER, ACT_SAVE, ACT_OPTION, ACT_COUNT };
#define NO_ACTION 0xFF
/* A request the field hasn't taken in this many frames is dropped: the
 * player was busy after all (a trainer's gaze, a step script). */
#define REQUEST_FRAMES 30

/* ── Colours ───────────────────────────────────────────────────────────── */

#define C565(r, g, b) (u16)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))

#define C_BG_TOP      C565(0x30, 0x58, 0x90)
#define C_BG_BOTTOM   C565(0x18, 0x30, 0x58)
#define C_BG_STRIPE   C565(0x38, 0x64, 0xA0)
#define C_HEADER      C565(0x10, 0x20, 0x40)
#define C_HEADER_LINE C565(0x68, 0x98, 0xD8)
#define C_CARD        C565(0xF8, 0xF8, 0xF0)
#define C_CARD_EDGE   C565(0x48, 0x58, 0x70)
#define C_CARD_SHADE  C565(0xD8, 0xE0, 0xE8)
#define C_CARD_FAINT  C565(0xF0, 0xC8, 0xC0)
#define C_CARD_EMPTY  C565(0x28, 0x48, 0x78)
#define C_EMPTY_EDGE  C565(0x48, 0x70, 0xA8)
#define C_TEXT        C565(0x38, 0x38, 0x38)
#define C_TEXT_SHADOW C565(0xD0, 0xD0, 0xC8)
#define C_WHITE       C565(0xF8, 0xF8, 0xF8)
#define C_WHITE_SHADOW C565(0x30, 0x40, 0x58)
#define C_HP_BACK     C565(0x40, 0x48, 0x50)
#define C_HP_GREEN    C565(0x58, 0xD0, 0x80)
#define C_HP_YELLOW   C565(0xF8, 0xC0, 0x30)
#define C_HP_RED      C565(0xF0, 0x58, 0x38)
#define C_BUTTON      C565(0xF8, 0xF8, 0xF8)
#define C_BUTTON_EDGE C565(0x30, 0x48, 0x70)
#define C_BUTTON_LIP  C565(0xA8, 0xB8, 0xD0)
#define C_BUTTON_DOWN C565(0xA0, 0xC8, 0xF8)
#define C_BUTTON_OFF  C565(0x70, 0x80, 0x98)
#define C_TEXT_OFF    C565(0x50, 0x5C, 0x70)
#define C_BALL_RED    C565(0xE8, 0x40, 0x30)
#define C_BALL_GREEN  C565(0x48, 0xB0, 0x58)

/* ── Canvas ────────────────────────────────────────────────────────────── */

static u16 sCanvas[W * H] __attribute__((aligned(32)));
static u16 sBackdrop[W * H] __attribute__((aligned(32)));
static bool8 sBackdropReady;

static inline void Put(int x, int y, u16 c)
{
    if ((unsigned)x < W && (unsigned)y < H)
        sCanvas[x * H + (H - 1 - y)] = c;
}

static void FillRect(int x, int y, int w, int h, u16 c)
{
    int x1 = x + w, y1 = y + h;

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    for (int cx = x; cx < x1; ++cx)
    {
        u16 *p = sCanvas + cx * H + (H - y1);
        for (int n = y1 - y; n > 0; --n)
            *p++ = c;
    }
}

/* A box with its corners cut, an edge and a fill. */
static void Panel(int x, int y, int w, int h, u16 edge, u16 fill)
{
    FillRect(x + 2, y, w - 4, h, edge);
    FillRect(x + 1, y + 1, w - 2, h - 2, edge);
    FillRect(x, y + 2, w, h - 4, edge);
    FillRect(x + 2, y + 1, w - 4, h - 2, fill);
    FillRect(x + 1, y + 2, w - 2, h - 4, fill);
}

static u16 Rgb565(u16 bgr)
{
    u16 r = bgr & 31, g = (bgr >> 5) & 31, b = (bgr >> 10) & 31;
    return (r << 11) | (((g << 1) | (g >> 4)) << 5) | b;
}

static u16 Mix(u16 a, u16 b, int t, int n)
{
    int r = ((a >> 11) * (n - t) + (b >> 11) * t) / n;
    int g = (((a >> 5) & 63) * (n - t) + ((b >> 5) & 63) * t) / n;
    int bl = ((a & 31) * (n - t) + (b & 31) * t) / n;
    return (u16)((r << 11) | (g << 5) | bl);
}

/* The panel's backdrop: a vertical gradient with faint diagonal stripes, as
 * the game's menus have. Made once. */
static void BuildBackdrop(void)
{
    for (int x = 0; x < W; ++x)
    {
        for (int y = 0; y < H; ++y)
        {
            u16 c = Mix(C_BG_TOP, C_BG_BOTTOM, y, H);

            if (((x + y) & 15) < 3)
                c = Mix(c, C_BG_STRIPE, 1, 2);
            sBackdrop[x * H + (H - 1 - y)] = c;
        }
    }
    sBackdropReady = TRUE;
}

/* ── Text: the game's own glyphs ───────────────────────────────────────── */

typedef struct
{
    const u16 *glyphs;
    const u8 *widths;
    u8 height;
    bool8 small;
} Font;

static Font sSmall, sNormal;

static void LoadFonts(void)
{
    sSmall.glyphs = CtrFont_LatinGlyphs(TRUE, &sSmall.widths);
    sSmall.height = 13;
    sSmall.small = TRUE;
    sNormal.glyphs = CtrFont_LatinGlyphs(FALSE, &sNormal.widths);
    sNormal.height = 14;
    sNormal.small = FALSE;
}

/* One 8-pixel half of a glyph row, 2bpp: a small glyph is two tiles (top,
 * bottom), a normal one four (top-left, top-right, bottom-left,
 * bottom-right), as text.c's DecompressGlyph_* read them. */
static u16 GlyphBits(const Font *font, u16 glyph, int row, int half)
{
    if (font->small)
        return half ? 0 : font->glyphs[glyph * 0x10 + (row >= 8 ? 8 : 0) + (row & 7)];
    return font->glyphs[glyph * 0x20 + (row >= 8 ? 0x10 : 0) + half * 8 + (row & 7)];
}

static int DrawGlyph(const Font *font, u16 glyph, int x, int y, u16 fg, u16 shadow)
{
    int width = font->widths[glyph];
    int draw = width > 16 ? 16 : width;

    for (int row = 0; row < font->height; ++row)
    {
        for (int half = 0; half < 2 && half * 8 < draw; ++half)
        {
            u16 bits = GlyphBits(font, glyph, row, half);

            if (!bits)
                continue;
            for (int k = 0; k < 8 && half * 8 + k < draw; ++k)
            {
                u8 byte = k < 4 ? bits >> 8 : bits & 0xFF;
                u8 v = (byte >> (6 - 2 * (k & 3))) & 3;

                if (v == 1)
                    Put(x + half * 8 + k, y + row, fg);
                else if (v == 2)
                    Put(x + half * 8 + k, y + row, shadow);
            }
        }
    }
    return width;
}

/* The printable glyphs of a game string; control codes are skipped. */
static u16 NextGlyph(const u8 **str)
{
    for (;;)
    {
        u8 c = *(*str)++;

        switch (c)
        {
        case EOS:
            --*str;
            return 0xFFFF;
        case CHAR_NEWLINE:
        case CHAR_PROMPT_SCROLL:
        case CHAR_PROMPT_CLEAR:
            return 0xFFFF;
        case EXT_CTRL_CODE_BEGIN:
            if (**str == EOS)
                return 0xFFFF;
            *str += GetExtCtrlCodeLength(**str);
            break;
        case PLACEHOLDER_BEGIN:
        case CHAR_DYNAMIC:
        case CHAR_KEYPAD_ICON:
        case CHAR_EXTRA_SYMBOL:
            if (**str != EOS)
                ++*str;
            break;
        default:
            return c;
        }
    }
}

static int StrWidth(const Font *font, const u8 *str)
{
    int width = 0;

    for (u16 g; (g = NextGlyph(&str)) != 0xFFFF;)
        width += font->widths[g];
    return width;
}

static int DrawStr(const Font *font, const u8 *str, int x, int y, u16 fg, u16 shadow)
{
    for (u16 g; (g = NextGlyph(&str)) != 0xFFFF;)
        x += DrawGlyph(font, g, x, y, fg, shadow);
    return x;
}

static void DrawStrRight(const Font *font, const u8 *str, int right, int y, u16 fg, u16 shadow)
{
    DrawStr(font, str, right - StrWidth(font, str), y, fg, shadow);
}

static void DrawStrCentred(const Font *font, const u8 *str, int cx, int y, u16 fg, u16 shadow)
{
    DrawStr(font, str, cx - StrWidth(font, str) / 2, y, fg, shadow);
}

/* ASCII (letters, digits and a little punctuation) in the game's charset,
 * for the few labels that aren't the game's own strings. */
static const u8 *Ascii(const char *s, u8 *buf, int size)
{
    int n = 0;

    for (; *s && n < size - 1; ++s)
    {
        char c = *s;
        u8 g;

        if (c >= 'A' && c <= 'Z') g = 0xBB + (c - 'A');
        else if (c >= 'a' && c <= 'z') g = 0xD5 + (c - 'a');
        else if (c >= '0' && c <= '9') g = 0xA1 + (c - '0');
        else if (c == '/') g = 0xBA;
        else if (c == ':') g = 0xF0;
        else if (c == '.') g = 0xAD;
        else if (c == '-') g = 0xAE;
        else if (c == '$') g = CHAR_CURRENCY;
        else g = 0x00; /* space */
        buf[n++] = g;
    }
    buf[n] = EOS;
    return buf;
}

/* ── What the screen shows ─────────────────────────────────────────────── */

typedef struct
{
    u16 species; /* 0: an empty slot */
    u16 hp, maxHP;
    u32 personality;
    u32 status;
    u8 level;
    bool8 isEgg;
    u8 name[POKEMON_NAME_LENGTH + 1];
} MonView;

typedef struct
{
    bool8 inGame;
    u8 mapSec;
    u16 hours;
    u8 minutes;
    u32 money;
    u8 playerName[PLAYER_NAME_LENGTH + 1];
    MonView party[PARTY_SIZE];
    u8 enabled;  /* a bit per ACT_*: the menu would list it now */
    u8 pressed;  /* ACT_* under the finger, a pending request, or NO_ACTION */
    bool8 cardsPressed;
    u8 iconFrame;
} View;

static View sShown, sView;
static bool8 sDirty = TRUE;
static bool8 sInGame;
static u8 sRequest = NO_ACTION;
static u8 sRequestFrames;
static u32 sFrame;

/* Touch: where it went down, and where it is. */
static bool8 sTouching;
static s16 sTouchX, sTouchY;

/* The field takes input: what the START button needs. */
static bool8 FieldIsFree(void)
{
    return gMain.callback1 == CB1_Overworld && !ArePlayerFieldControlsLocked() && !ScriptContext_IsEnabled()
        && !gPaletteFade.active && !QL_IS_PLAYBACK_STATE;
}

static void ReadParty(View *v)
{
    for (int i = 0; i < PARTY_SIZE; ++i)
    {
        struct Pokemon *mon = &gPlayerParty[i];
        MonView *m = &v->party[i];
        u16 species = i < gPlayerPartyCount ? GetMonData(mon, MON_DATA_SPECIES) : SPECIES_NONE;

        if (species == SPECIES_NONE || species > NUM_SPECIES)
            continue;
        m->species = species;
        m->isEgg = GetMonData(mon, MON_DATA_IS_EGG);
        m->personality = GetMonData(mon, MON_DATA_PERSONALITY);
        m->level = GetMonData(mon, MON_DATA_LEVEL);
        m->hp = GetMonData(mon, MON_DATA_HP);
        m->maxHP = GetMonData(mon, MON_DATA_MAX_HP);
        m->status = GetMonData(mon, MON_DATA_STATUS);
        GetMonData(mon, MON_DATA_NICKNAME, m->name);
        m->name[POKEMON_NAME_LENGTH] = EOS;
    }
}

static void ReadView(View *v)
{
    memset(v, 0, sizeof(*v));
    v->pressed = NO_ACTION;
    if (gMain.callback1 == CB1_Overworld) /* the field has run: a game is under way */
        sInGame = TRUE;
    v->inGame = sInGame;
    if (!sInGame)
        return;
    v->mapSec = gMapHeader.regionMapSectionId;
    v->hours = gSaveBlock2Ptr->playTimeHours;
    v->minutes = gSaveBlock2Ptr->playTimeMinutes;
    v->money = GetMoney(&gSaveBlock1Ptr->money);
    memcpy(v->playerName, gSaveBlock2Ptr->playerName, PLAYER_NAME_LENGTH);
    v->playerName[PLAYER_NAME_LENGTH] = EOS;
    ReadParty(v);
    if (FieldIsFree())
    {
        for (int a = 0; a < ACT_COUNT; ++a)
            if (CtrStartMenu_Has(a))
                v->enabled |= 1 << a;
    }
    v->iconFrame = (sFrame / 16) & 1;
}

/* ── Layout ────────────────────────────────────────────────────────────── */

#define HEADER_H 24
#define CARD_W 154
#define CARD_H 38
#define CARD_X(i) (4 + ((i) & 1) * (CARD_W + 4))
#define CARD_Y(i) (HEADER_H + 4 + ((i) >> 1) * (CARD_H + 3))
#define CARDS_BOTTOM (CARD_Y(4) + CARD_H)
#define BUTTON_W 100
#define BUTTON_H 38
#define BUTTON_X(a) (4 + ((a) % 3) * (BUTTON_W + 6))
#define BUTTON_Y(a) (CARDS_BOTTOM + 5 + ((a) / 3) * (BUTTON_H + 4))

static u8 ButtonAt(int x, int y)
{
    for (int a = 0; a < ACT_COUNT; ++a)
        if (x >= BUTTON_X(a) && x < BUTTON_X(a) + BUTTON_W && y >= BUTTON_Y(a) && y < BUTTON_Y(a) + BUTTON_H)
            return a;
    return NO_ACTION;
}

static bool8 CardsAt(int x, int y)
{
    return x >= CARD_X(0) && x < CARD_X(1) + CARD_W && y >= CARD_Y(0) && y < CARDS_BOTTOM;
}

/* Digits of n in the game's charset after prefix (or none), into buf. */
static const u8 *Number(u32 n, u8 prefix, u8 *buf)
{
    u8 digits[11];
    int count = 0, i = 0;

    do
    {
        digits[count++] = 0xA1 + n % 10;
        n /= 10;
    } while (n);
    if (prefix != EOS)
        buf[i++] = prefix;
    while (count)
        buf[i++] = digits[--count];
    buf[i] = EOS;
    return buf;
}

/* ── Drawing ───────────────────────────────────────────────────────────── */

static void DrawIcon(const MonView *m, int x, int y, u8 frame)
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

                if (index)
                    Put(tx + col, ty + row, colours[index]);
            }
    }
}

static u32 NumberWidth(const Font *font, u32 n)
{
    u8 buf[12];

    return StrWidth(font, Number(n, EOS, buf));
}

static void DrawNumber(const Font *font, u32 n, int right, int y, u16 fg, u16 shadow)
{
    u8 buf[12];

    DrawStrRight(font, Number(n, EOS, buf), right, y, fg, shadow);
}

static const char *StatusTag(const MonView *m, u16 *colour)
{
    if (m->hp == 0) { *colour = C565(0x88, 0x58, 0x58); return "FNT"; }
    if (m->status & STATUS1_SLEEP) { *colour = C565(0x90, 0x90, 0x88); return "SLP"; }
    if (m->status & (STATUS1_POISON | STATUS1_TOXIC_POISON)) { *colour = C565(0xB0, 0x58, 0xC0); return "PSN"; }
    if (m->status & STATUS1_BURN) { *colour = C565(0xE8, 0x70, 0x40); return "BRN"; }
    if (m->status & STATUS1_FREEZE) { *colour = C565(0x60, 0xB8, 0xE8); return "FRZ"; }
    if (m->status & STATUS1_PARALYSIS) { *colour = C565(0xD0, 0xB0, 0x20); return "PAR"; }
    return NULL;
}

static void DrawCard(int i, const MonView *m, u8 frame, bool8 pressed)
{
    int x = CARD_X(i), y = CARD_Y(i);
    u8 buf[16];

    if (m->species == SPECIES_NONE)
    {
        Panel(x, y, CARD_W, CARD_H, C_EMPTY_EDGE, C_CARD_EMPTY);
        return;
    }
    Panel(x, y, CARD_W, CARD_H, C_CARD_EDGE,
          pressed ? C_BUTTON_DOWN : (!m->isEgg && m->hp == 0) ? C_CARD_FAINT : C_CARD);
    FillRect(x + 2, y + CARD_H - 4, CARD_W - 4, 2, C_CARD_SHADE);
    DrawIcon(m, x + 1, y + 2, m->isEgg || m->hp == 0 ? 0 : frame);
    DrawStr(&sNormal, m->name, x + 35, y + 3, C_TEXT, C_TEXT_SHADOW);
    if (m->isEgg)
        return;
    /* Level, right of the name. */
    {
        int right = x + CARD_W - 6 - NumberWidth(&sSmall, m->level);

        DrawNumber(&sSmall, m->level, x + CARD_W - 6, y + 4, C_TEXT, C_TEXT_SHADOW);
        DrawStrRight(&sSmall, Ascii("Lv", buf, sizeof(buf)), right, y + 4, C_TEXT, C_TEXT_SHADOW);
    }
    /* HP: the bar, with the status tag before it, and the numbers after. */
    {
        int barX = x + 36, barW = 70, barY = y + 25;
        u16 tagColour;
        const char *tag = StatusTag(m, &tagColour);

        if (tag)
        {
            Panel(barX - 1, barY - 4, 24, 12, tagColour, tagColour);
            DrawStr(&sSmall, Ascii(tag, buf, sizeof(buf)), barX + 2, barY - 4, C_WHITE, Mix(tagColour, 0, 1, 2));
            barX += 26;
            barW -= 26;
        }
        FillRect(barX, barY, barW, 5, C_HP_BACK);
        if (m->maxHP && m->hp)
        {
            int fill = (barW - 2) * m->hp / m->maxHP;
            u16 colour = m->hp * 2 > m->maxHP ? C_HP_GREEN : m->hp * 5 > m->maxHP ? C_HP_YELLOW : C_HP_RED;

            if (fill < 1) fill = 1;
            FillRect(barX + 1, barY + 1, fill, 3, colour);
        }
        {
            int right = x + CARD_W - 6 - NumberWidth(&sSmall, m->maxHP);

            DrawNumber(&sSmall, m->maxHP, x + CARD_W - 6, y + 21, C_TEXT, C_TEXT_SHADOW);
            DrawStrRight(&sSmall, Ascii("/", buf, sizeof(buf)), right, y + 21, C_TEXT, C_TEXT_SHADOW);
            right -= StrWidth(&sSmall, buf);
            DrawNumber(&sSmall, m->hp, right, y + 21, C_TEXT, C_TEXT_SHADOW);
        }
    }
}

static const u8 *ButtonLabel(u8 action, const View *v)
{
    switch (action)
    {
    case ACT_POKEDEX: return gText_MenuPokedex;
    case ACT_POKEMON: return gText_MenuPokemon;
    case ACT_BAG: return gText_MenuBag;
    case ACT_PLAYER: return v->playerName;
    case ACT_SAVE: return gText_MenuSave;
    default: return gText_MenuOption;
    }
}

static void DrawButton(u8 action, const View *v)
{
    int x = BUTTON_X(action), y = BUTTON_Y(action);
    bool8 on = (v->enabled >> action) & 1;
    bool8 down = on && v->pressed == action;
    u16 fill = !on ? C_BUTTON_OFF : down ? C_BUTTON_DOWN : C_BUTTON;
    int lip = down ? 0 : 3;

    Panel(x, y, BUTTON_W, BUTTON_H, C_BUTTON_EDGE, fill);
    if (lip)
        FillRect(x + 2, y + BUTTON_H - 2 - lip, BUTTON_W - 4, lip, on ? C_BUTTON_LIP : Mix(C_BUTTON_OFF, 0, 1, 4));
    DrawStrCentred(&sNormal, ButtonLabel(action, v), x + BUTTON_W / 2, y + (BUTTON_H - 14) / 2 - (down ? 0 : 1),
                   on ? C_TEXT : C_TEXT_OFF, on ? C_TEXT_SHADOW : Mix(C_BUTTON_OFF, C_TEXT_OFF, 1, 3));
}

static void DrawHeader(const View *v)
{
    u8 name[32], buf[16];
    int x;

    FillRect(0, 0, W, HEADER_H, C_HEADER);
    FillRect(0, HEADER_H, W, 1, C_HEADER_LINE);
    GetMapName(name, v->mapSec, 0);
    DrawStr(&sNormal, name, 8, 5, C_WHITE, C_WHITE_SHADOW);
    /* Money, then the play time left of it. */
    Number(v->money, CHAR_CURRENCY, buf);
    DrawStrRight(&sNormal, buf, W - 8, 5, C_WHITE, C_WHITE_SHADOW);
    x = W - 8 - StrWidth(&sNormal, buf) - 14;
    {
        u8 time[12];
        int n = 0;

        Number(v->hours, EOS, time);
        while (time[n] != EOS)
            ++n;
        time[n++] = 0xF0; /* ':' */
        time[n++] = 0xA1 + v->minutes / 10;
        time[n++] = 0xA1 + v->minutes % 10;
        time[n] = EOS;
        DrawStrRight(&sSmall, time, x, 6, C_HEADER_LINE, C_WHITE_SHADOW);
    }
}

/* Before a game is under way (intro, title, the professor): a Poké Ball. */
static void DrawIdle(void)
{
    const int cx = W / 2, cy = H / 2, r = 44;
#if GAME_VERSION == VERSION_LEAF_GREEN
    const u16 top = C_BALL_GREEN;
#else
    const u16 top = C_BALL_RED;
#endif

    for (int y = -r - 3; y <= r + 3; ++y)
        for (int x = -r - 3; x <= r + 3; ++x)
        {
            int d = x * x + y * y;

            if (d > (r + 3) * (r + 3))
                continue;
            if (d > r * r || (y >= -3 && y <= 3) || d <= 15 * 15)
                Put(cx + x, cy + y, C565(0x20, 0x20, 0x28));
            if (d <= r * r && (y < -3 || y > 3) && d > 15 * 15)
                Put(cx + x, cy + y, y < 0 ? top : C_WHITE);
            if (d <= 10 * 10)
                Put(cx + x, cy + y, C_WHITE);
        }
}

static void Draw(const View *v)
{
    if (!sBackdropReady)
        BuildBackdrop();
    memcpy(sCanvas, sBackdrop, sizeof(sCanvas));
    if (!v->inGame)
    {
        DrawIdle();
        return;
    }
    DrawHeader(v);
    for (int i = 0; i < PARTY_SIZE; ++i)
        DrawCard(i, &v->party[i], v->iconFrame, v->cardsPressed && v->party[i].species != SPECIES_NONE);
    for (int a = 0; a < ACT_COUNT; ++a)
        DrawButton(a, v);
}

/* ── Touch ─────────────────────────────────────────────────────────────── */

static void Request(u8 action)
{
    sRequest = action;
    sRequestFrames = REQUEST_FRAMES;
}

static void HandleTouch(View *v)
{
    const CtrInput *input = CtrInput_Get();

    if (input->touchActive)
    {
        sTouching = TRUE;
        sTouchX = input->touchX;
        sTouchY = input->touchY;
    }
    else if (sTouching)
    {
        u8 action = ButtonAt(sTouchX, sTouchY);

        sTouching = FALSE;
        if (action != NO_ACTION && ((v->enabled >> action) & 1))
            Request(action);
        else if (CardsAt(sTouchX, sTouchY) && ((v->enabled >> ACT_POKEMON) & 1) && gPlayerPartyCount)
            Request(ACT_POKEMON);
    }
    if (sTouching)
    {
        v->pressed = ButtonAt(sTouchX, sTouchY);
        v->cardsPressed = CardsAt(sTouchX, sTouchY) && ((v->enabled >> ACT_POKEMON) & 1);
    }
    if (sRequest != NO_ACTION)
    {
        v->pressed = sRequest;
        /* Hold it lit until the field takes it. */
        v->enabled |= 1 << sRequest;
    }
}

/* ── Entry points ──────────────────────────────────────────────────────── */

unsigned char CtrBottom_TakeStartMenuRequest(void)
{
    u8 action = sRequest;

    sRequest = NO_ACTION;
    return action;
}

void CtrBottom_Init(void)
{
    LoadFonts();
    sDirty = TRUE;
}

void CtrBottom_Frame(void)
{
    ++sFrame;
    if (sRequest != NO_ACTION && --sRequestFrames == 0)
        sRequest = NO_ACTION;
    ReadView(&sView);
    HandleTouch(&sView);
    if (!sDirty && memcmp(&sView, &sShown, sizeof(sView)) == 0)
        return;
    sShown = sView;
    sDirty = FALSE;
    Draw(&sView);
    CtrBottom_Blit(sCanvas, 0, W);
}

void CtrBottom_SoftReset(void)
{
    sInGame = FALSE;
    sRequest = NO_ACTION;
    sTouching = FALSE;
    sDirty = TRUE;
}

void CtrBottom_OnResume(void)
{
    sTouching = FALSE;
    sDirty = TRUE;
}

uint16_t CtrBottom_InjectedKeys(void)
{
    return 0;
}

uint16_t CtrBottom_FilterKeys(uint16_t held)
{
    return held;
}
