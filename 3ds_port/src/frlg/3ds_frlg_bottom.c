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
#include "wild_encounter.h"
#include "pokedex.h"
#include "region_map.h"
#include "money.h"
#include "strings.h"
#include "start_menu.h"
#include "characters.h"
#include "string_util.h"
#include "battle.h"
#include "battle_controllers.h"
#include "battle_main.h"
#include "battle_interface.h"
#include "battle_anim.h"
#include "data.h"
#include "constants/battle.h"
#include "constants/moves.h"
#include "constants/quest_log.h"
#include "quest_log.h"
#include "window.h"
#include "bg.h"
#include "menu.h"
#include "new_menu_helpers.h"
#include "text.h"
#include "naming_screen.h"
#include "3ds_bottom.h"
#include "3ds_frlg_cable.h"
#include "3ds_input.h"
#include "3ds_platform.h"
#include "3ds_log.h"
#include "constants/region_map_sections.h"
#include "sound.h"
#include "pokedex_screen.h"
#include "platform.h"
#include "3ds_dex_top.h"
#include "constants/trainers.h"
#include "constants/opponents.h"
#include "constants/songs.h"
#include "item.h"
#include "constants/items.h"
#include "constants/item_menu.h"
#include "item_menu_icons.h"
#include "decompress.h"
#include "pokemon_summary_screen.h"
#include "field_player_avatar.h"
#include "pokemon_storage_system.h"
#include "mail_data.h"
#include "party_menu.h"
#include <stdio.h>

const u16 *CtrFont_LatinGlyphs(bool8 small, const u8 **widths);
bool8 CtrStartMenu_Has(u8 action);
u8 CtrBattle_Menu(void);
u8 CtrBattle_ActionCursor(void);
void CtrVideo_SetStageBottom(int rows);
bool8 CtrOption_MoveHints(void);
static u8 MoveHint(u16 move);
void CtrVideo_SetStageBands(const u16 *canvas, int width, int bandH);
const struct ChooseMoveStruct *CtrBattle_Moves(u8 *cursor, u8 *count);
u8 CtrRegionMap_Locate(s16 *x, s16 *y);
void CtrRegionMap_Art(u8 region, const u32 **tiles, const u32 **tilemap, const u16 **pal, u16 *colours,
                      const u32 **icon, const u16 **iconPal);
u8 CtrRegionMap_Regions(void);
void CtrRegionMap_Cells(u8 region, u8 *map, u8 *dungeon, u8 *mapType, u8 *dungeonType);

#define W CTR_BOTTOM_WIDTH
#define H CTR_BOTTOM_HEIGHT

/* The START menu's entries, as start_menu.c numbers them. */
enum { ACT_POKEDEX, ACT_POKEMON, ACT_BAG, ACT_PLAYER, ACT_SAVE, ACT_OPTION, ACT_COUNT };
#define NO_ACTION 0xFF
/* A request the field hasn't taken in this many frames is dropped: the
 * player was busy after all (a trainer's gaze, a step script). */
#define REQUEST_FRAMES 30

/* What fills the screen under the header. */
enum
{
    SCREEN_FIELD,   /* the party and the START menu's buttons */
    SCREEN_MAP,     /* the region map, with the player on it */
    SCREEN_ACTIONS, /* in battle: the party and FIGHT/BAG/POKéMON/RUN */
    SCREEN_MOVES,   /* in battle: the four moves and BACK */
    SCREEN_KEYBOARD, /* the naming screen: a keyboard to type with */
    SCREEN_DEX,     /* the touch Pokédex (3ds_frlg_dex.inc) */
    SCREEN_OPTIONS, /* the touch OPTIONS page (3ds_frlg_options.inc) */
    SCREEN_BAG,     /* the touch bag (3ds_frlg_bag.inc) */
    SCREEN_BOX,     /* the touch PC boxes (3ds_frlg_box.inc) */
    SCREEN_LEARN,   /* a move to forget (3ds_frlg_learn.inc) */
    SCREEN_RELEARN, /* the move relearner's list (3ds_frlg_relearn.inc) */
    SCREEN_GAMEBAG, /* the game's own bag (3ds_frlg_gamebag.inc) */
    SCREEN_GAMEPARTY, /* the game's own party menu (3ds_frlg_gameparty.inc) */
    SCREEN_SUMMARY, /* the game's summary screen (3ds_frlg_summary.inc) */
    SCREEN_ITEMLIST, /* the shop, TM Case and Berry Pouch (3ds_frlg_itemlist.inc) */
};
/* The battle menus' taps (battle_controller_player.c). */
#define BATTLE_BACK 4

/* ── Colours ───────────────────────────────────────────────────────────── */

#define C565(r, g, b) (u16)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))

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
/* The battle's touch screen (Black 2 and White 2's): dark, its own buttons. */
#define C_BATTLE_TOP   C565(0x34, 0x3C, 0x4C)
#define C_BATTLE_BOTTOM C565(0x14, 0x18, 0x22)
#define C_BATTLE_LINE  C565(0x00, 0x00, 0x00)
#define C_BATTLE_EDGE  C565(0x08, 0x0C, 0x10)
#define C_BATTLE_EMPTY C565(0x28, 0x30, 0x38)
#define C_FIGHT        C565(0xE0, 0x40, 0x38)
#define C_BAG          C565(0xE8, 0xA0, 0x20)
#define C_POKEMON      C565(0x40, 0xA8, 0x48)
#define C_RUN          C565(0x38, 0x70, 0xD8)
#define C_CANCEL       C565(0x78, 0x84, 0x94)
#define C_BATTLE_BALL  C565(0x68, 0x78, 0x8C)
#define C_RING_GLOW    C565(0x90, 0xD8, 0xF8)
#define C_BLACK        C565(0x00, 0x00, 0x00)
#define C_CARD_RIM     C565(0x1C, 0x24, 0x30)
#define C_SAVE         C565(0x28, 0xA0, 0x98)
#define C_KEY          C565(0x58, 0x68, 0x80)
#define C_KEY_FN       C565(0x38, 0x48, 0x60)

/* ── Canvas ────────────────────────────────────────────────────────────── */

static u16 sCanvas[W * H] __attribute__((aligned(32)));

/* Where drawing goes: the panel's canvas, or the top screen's battle bands
 * (DrawBands). Columns from the left, each from the bottom up. */
static u16 *sDst = sCanvas;
static int sDstW = W, sDstH = H;

static void Target(u16 *canvas, int w, int h)
{
    sDst = canvas;
    sDstW = w;
    sDstH = h;
}

static inline void Put(int x, int y, u16 c)
{
    if ((unsigned)x < (unsigned)sDstW && (unsigned)y < (unsigned)sDstH)
        sDst[x * sDstH + (sDstH - 1 - y)] = c;
}

static void FillRect(int x, int y, int w, int h, u16 c)
{
    int x1 = x + w, y1 = y + h;

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > sDstW) x1 = sDstW;
    if (y1 > sDstH) y1 = sDstH;
    for (int cx = x; cx < x1; ++cx)
    {
        u16 *p = sDst + cx * sDstH + (sDstH - y1);
        for (int n = y1 - y; n > 0; --n)
            *p++ = c;
    }
}

static u16 Rgb565(u16 bgr)
{
    u16 r = bgr & 31, g = (bgr >> 5) & 31, b = (bgr >> 10) & 31;
    return (r << 11) | (((g << 1) | (g >> 4)) << 5) | b;
}

/* a and b mixed, t of n towards b: one division at most (none for 16ths),
 * as the 3DS's CPU has no divide instruction and this runs per pixel. */
static inline u16 Mix(u16 a, u16 b, int t, int n)
{
    int w = n == 16 ? t << 4 : n == 2 ? t << 7 : (t << 8) / n, v = 256 - w;
    int r = ((a >> 11) * v + (b >> 11) * w) >> 8;
    int g = (((a >> 5) & 63) * v + ((b >> 5) & 63) * w) >> 8;
    int bl = ((a & 31) * v + (b & 31) * w) >> 8;
    return (u16)((r << 11) | (g << 5) | bl);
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
        else if (c == ',') g = 0xB8;
        else if (c == '-') g = 0xAE;
        else if (c == '\'') g = CHAR_SGL_QUOTE_RIGHT;
        else if (c == '$') g = CHAR_CURRENCY;
        else if (c == '?') g = CHAR_QUESTION_MARK;
        else if (c == '!') g = CHAR_EXCL_MARK;
        else if (c == '=') g = CHAR_EQUALS;
        else if (c == '%') g = CHAR_PERCENT;
        else if (c == '+') g = CHAR_PLUS;
        else g = 0x00; /* space */
        buf[n++] = g;
    }
    buf[n] = EOS;
    return buf;
}

#define BATTLE_RADIUS 10

/* ── Shapes and labels: smooth rounded boxes, glossy buttons and outlined
 * text, after Black 2 and White 2. ── */

static inline u16 Get(int x, int y)
{
    return sDst[x * sDstH + (sDstH - 1 - y)];
}

/* dst towards src by a sixteenths: the three channels at once, spread
 * apart in a word (green above, red and blue below), one multiply. */
static inline u16 Blend565(u16 dst, u16 src, int a)
{
    u32 d = (dst | (u32)dst << 16) & 0x07E0F81F;
    u32 s = (src | (u32)src << 16) & 0x07E0F81F;
    u32 r = (d + (((s - d) * (u32)(a << 1)) >> 5)) & 0x07E0F81F;

    return (u16)(r | r >> 16);
}

/* Coverage, in sixteenths, of the pixels of a corner of radius r: row i and
 * column j of the top-left corner, counted from its outer edges (4x4
 * samples against the circle). The other corners are its mirror images.
 * Made once a radius. */
#define COVER_MAX_R 20
static u8 sCover[COVER_MAX_R + 1][COVER_MAX_R][COVER_MAX_R];
static bool8 sCoverMade[COVER_MAX_R + 1];

static const u8 *CoverRow(int r, int i)
{
    if (!sCoverMade[r])
    {
        for (int ci = 0; ci < r; ++ci)
            for (int cj = 0; cj < r; ++cj)
            {
                int n = 0;

                for (int sy = 0; sy < 4; ++sy)
                    for (int sx = 0; sx < 4; ++sx)
                    {
                        /* sample centres, in eighths, from the circle's centre */
                        int dx = ((cj - r) * 4 + sx) * 2 + 1, dy = ((ci - r) * 4 + sy) * 2 + 1;

                        if (dx * dx + dy * dy <= r * r * 64)
                            ++n;
                    }
                sCover[r][ci][cj] = n;
            }
        sCoverMade[r] = TRUE;
    }
    return sCover[r][i];
}

/* Rows above this are left out of SoftBox: a shadow, of which only the part
 * under its box's bottom shows. */
static int sRowFrom = -32768;

/* A rounded box with smooth corners, its rows shaded from top to mid to
 * bottom (a step at mid when topMid and midBottom differ), laid over the
 * canvas with alpha 0..16. */
static void SoftBox(int x, int y, int w, int h, int r, u16 top, u16 topMid, u16 midBottom, u16 bottom, int alpha)
{
    /* Column by column, as the canvas is laid out: each row's colour made
     * once, the corners' rows weighed by their coverage. */
    u16 rowColour[256];
    int half = h / 2, i0, i1;

    if (w <= 0 || h <= 0 || h > 256)
        return;
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    if (r > COVER_MAX_R) r = COVER_MAX_R;
    if (r > 0)
        CoverRow(r, 0);
    i0 = 0;
    if (y + i0 < 0) i0 = -y;
    if (y + i0 < sRowFrom) i0 = sRowFrom - y;
    i1 = h;
    if (y + i1 > sDstH) i1 = sDstH - y;
    if (i0 >= i1)
        return;
    for (int i = i0; i < i1; ++i)
        rowColour[i] = i < half ? Mix(top, topMid, i, half > 1 ? half - 1 : 1)
                                : Mix(midBottom, bottom, i - half, h - half > 1 ? h - half - 1 : 1);
    for (int j = 0; j < w; ++j)
    {
        int px = x + j;
        u16 *column;
        bool8 edge = j < r || j >= w - r;
        int jj = j < r ? j : w - 1 - j;

        if ((unsigned)px >= (unsigned)sDstW)
            continue;
        /* row y of this column is column[-y] */
        column = sDst + px * sDstH + (sDstH - 1) - y;
        for (int i = i0; i < i1; ++i)
        {
            int cov = 16;

            if (edge && (i < r || i >= h - r))
            {
                cov = sCover[r][i < r ? i : h - 1 - i][jj];
                if (!cov)
                    continue;
            }
            else if (alpha >= 16)
            {
                /* the straight run down to the bottom corner */
                int end = edge ? h - r : h;
                u16 *p = column - i;

                if (end > i1) end = i1;
                for (; i < end; ++i)
                    *p-- = rowColour[i];
                --i;
                continue;
            }
            cov = cov * alpha >> 4;
            column[-i] = cov >= 16 ? rowColour[i] : Blend565(column[-i], rowColour[i], cov);
        }
    }
}

static void FlatBox(int x, int y, int w, int h, int r, u16 c, int alpha)
{
    SoftBox(x, y, w, h, r, c, c, c, c, alpha);
}

/* The shadow of a box at (x, y, w, h), cast dy below it: only the rows that
 * show under the box's bottom (its rounded corners and below). */
static void Shadow(int x, int y, int w, int h, int r, int dy, int alpha)
{
    sRowFrom = y + h - r;
    FlatBox(x + 1, y + dy, w, h, r, C_BLACK, alpha);
    sRowFrom = -32768;
}

/* A battle button after Black 2 and White 2: a soft shadow under it, a dark
 * rim, a light rim inside that, and a glossy face: light over the top half,
 * a step to the colour, darker towards the bottom. Dimmed when it can't be
 * pressed; sunk when pressed. The game's cursor: a white halo around it. */
/* `level`, 0..16: how far it is pressed in, eased frame by frame (Motion):
 * as CSS's :active with a transition, it sinks, shrinks a little, darkens
 * and its shadow fades. */
static void BattleButtonLevel(int x, int y, int w, int h, u16 colour, bool8 on, int level, bool8 ring)
{
    int r = BATTLE_RADIUS;
    u16 c = on ? colour : Mix(colour, C_BATTLE_BOTTOM, 5, 8);
    int inset = level / 7, shadow = 7 * (16 - level) / 16;

    x += inset;
    w -= inset * 2;
    h -= inset * 2;
    y += inset + level / 9;
    if (shadow > 0)
        Shadow(x, y, w, h, r, 3 - level / 8, shadow);
    if (ring)
    {
        FlatBox(x - 4, y - 4, w + 8, h + 8, r + 4, C_RING_GLOW, 16);
        FlatBox(x - 2, y - 2, w + 4, h + 4, r + 2, C_WHITE, 16);
    }
    FlatBox(x, y, w, h, r, Mix(c, C_BLACK, 3, 5), 16);
    FlatBox(x + 1, y + 1, w - 2, h - 2, r - 1, Mix(c, C_WHITE, on ? 3 : 1, 5), 16);
    if (level)
        c = Mix(c, C_BLACK, level, 80);
    SoftBox(x + 3, y + 3, w - 6, h - 6, r - 3, Mix(c, C_WHITE, 2, 5), Mix(c, C_WHITE, 1, 5), c,
            Mix(c, C_BLACK, 2, 7), 16);
}

static void BattleButton(int x, int y, int w, int h, u16 colour, bool8 on, bool8 down, bool8 ring)
{
    BattleButtonLevel(x, y, w, h, colour, on, down ? 16 : 0, ring);
}

/* How far a label moves down with its button pressed `level` in. */
#define PRESS_DY(level) ((level) / 7 + (level) / 9)

/* Text after Black 2 and White 2's: white, with a dark outline and a shadow
 * under it, at 1 or 2 times the game's glyphs. Centred on cx. */
static void DrawLabel(const Font *font, const u8 *str, int cx, int y, int scale, u16 fg, u16 outline)
{
    int x0 = cx - StrWidth(font, str) * scale / 2;

    for (int pass = 0; pass < 2; ++pass)
    {
        const u8 *p = str;
        int x = x0;

        for (u16 g; (g = NextGlyph(&p)) != 0xFFFF;)
        {
            int width = font->widths[g], draw = width > 16 ? 16 : width;

            for (int row = 0; row < font->height; ++row)
                for (int half = 0; half < 2 && half * 8 < draw; ++half)
                {
                    u16 bits = GlyphBits(font, g, row, half);

                    for (int k = 0; bits && k < 8 && half * 8 + k < draw; ++k)
                    {
                        u8 byte = k < 4 ? bits >> 8 : bits & 0xFF;
                        int px = x + (half * 8 + k) * scale, py = y + row * scale;

                        if (((byte >> (6 - 2 * (k & 3))) & 3) != 1)
                            continue;
                        if (pass == 0)
                            FillRect(px - (scale > 2 ? 2 : 1), py - (scale > 2 ? 2 : 1), scale + (scale > 2 ? 4 : 2),
                                     scale + (scale > 2 ? 5 : scale > 1 ? 3 : 2), outline);
                        else
                            FillRect(px, py, scale, scale, fg);
                    }
                }
            x += width * scale;
        }
    }
}

/* A card's frame: a shadow, a dark rim and a face shaded top to bottom. */
static void CardFace(int x, int y, int w, int h, u16 top, u16 bottom)
{
    Shadow(x, y, w, h, 7, 2, 6);
    FlatBox(x, y, w, h, 7, C_CARD_RIM, 16);
    SoftBox(x + 1, y + 1, w - 2, h - 2, 6, top, Mix(top, bottom, 1, 3), Mix(top, bottom, 1, 2), bottom, 16);
    FillRect(x + 7, y + 2, w - 14, 1, Mix(top, C_WHITE, 1, 2));
}

/* A glossy button with a big outlined label, or a smaller one if it
 * doesn't fit. */
static void LabelButtonLevel(int x, int y, int w, int h, u16 colour, bool8 on, int level, const u8 *label)
{
    u16 fg = on ? C_WHITE : Mix(C_WHITE, C_BATTLE_BOTTOM, 1, 2);
    u16 outline = Mix(on ? colour : Mix(colour, C_BATTLE_BOTTOM, 5, 8), C_BLACK, 5, 8);
    int dy = PRESS_DY(level);

    BattleButtonLevel(x, y, w, h, colour, on, level, FALSE);
    if (h >= 34 && StrWidth(&sSmall, label) * 2 <= w - 24)
        DrawLabel(&sSmall, label, x + w / 2, y + (h - 24) / 2 + dy, 2, fg, outline);
    else
        DrawLabel(&sNormal, label, x + w / 2, y + (h - 14) / 2 + dy, 1, fg, outline);
}

static void LabelButton(int x, int y, int w, int h, u16 colour, bool8 on, bool8 down, const u8 *label)
{
    LabelButtonLevel(x, y, w, h, colour, on, down ? 16 : 0, label);
}

/* The battle's backdrop, made once: dark slate, lighter at the top, fine
 * lines across, and a large faint Poké Ball behind the buttons. */
static u16 sBattleBack[W * H] __attribute__((aligned(32)));
static bool8 sBattleBackReady;

static void BuildBattleBackdrop(void)
{
    const int bx = W / 2, by = 140, R = 118;

    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            u16 c = Mix(C_BATTLE_TOP, C_BATTLE_BOTTOM, y, H - 1);
            int dx = x - bx, dy = y - by, d2 = dx * dx + dy * dy;
            int edge = (x < 24 ? 24 - x : x >= W - 24 ? x - (W - 25) : 0);

            if ((y & 1) == 0)
                c = Mix(c, C_BATTLE_LINE, 1, 5);
            /* the ball: its rim, the band across and the button's ring */
            if ((d2 <= R * R && d2 >= (R - 7) * (R - 7)) || (d2 <= R * R && dy >= -4 && dy <= 3 && (dx < -26 || dx > 26))
                || (d2 <= 27 * 27 && d2 >= 20 * 20))
                c = Mix(c, C_BATTLE_BALL, 1, 2);
            else if (d2 < (R - 7) * (R - 7) && dy < -4)
                c = Mix(c, C_BATTLE_BALL, 1, 6);
            if (edge)
                c = Mix(c, C_BLACK, edge, 60);
            sBattleBack[x * H + (H - 1 - y)] = c;
        }
    sBattleBackReady = TRUE;
}

static void DrawBattleBackdrop(void)
{
    if (!sBattleBackReady)
        BuildBattleBackdrop();
    memcpy(sCanvas, sBattleBack, sizeof(sCanvas));
}

/*
 * Partial redraws. Each part of a screen (a button, a card, the header) owns
 * a rectangle that no other part draws into, shadow and ring included, so
 * one part is redrawn by putting the backdrop back under its rectangle and
 * drawing it again; only the rectangles touched are sent.
 */
static int sDirtyX0, sDirtyY0, sDirtyX1, sDirtyY1;

static void DirtyReset(void)
{
    sDirtyX0 = sDirtyY0 = 0x7FFF;
    sDirtyX1 = sDirtyY1 = 0;
}

static void Dirty(int x, int y, int w, int h)
{
    int x1 = x + w, y1 = y + h;

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    if (x >= x1 || y >= y1)
        return;
    if (x < sDirtyX0) sDirtyX0 = x;
    if (y < sDirtyY0) sDirtyY0 = y;
    if (x1 > sDirtyX1) sDirtyX1 = x1;
    if (y1 > sDirtyY1) sDirtyY1 = y1;
}

static void Restore(int x, int y, int w, int h)
{
    int x1 = x + w, y1 = y + h;

    if (!sBattleBackReady)
        BuildBattleBackdrop();
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    for (int cx = x; cx < x1; ++cx)
        memcpy(&sCanvas[cx * H + (H - y1)], &sBattleBack[cx * H + (H - y1)], (size_t)(y1 - y) * sizeof(u16));
    Dirty(x, y, w, h);
}

static bool8 Transitioning(void); /* 3ds_frlg_motion.inc */

/*
 * The bottom screen has one buffer, which the LCD reads while it is written:
 * a copy made late in a frame lands while the panel is half scanned, and one
 * side of the screen shows the new picture a frame after the other (plain
 * to see while a screen slides). So what a frame draws is only noted here,
 * and copied at the start of the next CtrBottom_Frame, right after the
 * display's refresh began, when the copy outruns the scan.
 */
static const u16 *sPresentSrc;
static s16 sPresentX0, sPresentY0, sPresentX1, sPresentY1;

static void Present(const u16 *src, int x0, int y0, int x1, int y1)
{
    if (sPresentSrc && sPresentSrc != src)
        x0 = 0, y0 = 0, x1 = W, y1 = H; /* another canvas: all of it, from the new one */
    else if (sPresentSrc)
    {
        if (sPresentX0 < x0) x0 = sPresentX0;
        if (sPresentY0 < y0) y0 = sPresentY0;
        if (sPresentX1 > x1) x1 = sPresentX1;
        if (sPresentY1 > y1) y1 = sPresentY1;
    }
    sPresentSrc = src;
    sPresentX0 = x0, sPresentY0 = y0, sPresentX1 = x1, sPresentY1 = y1;
}

static void PresentPending(void)
{
    if (!sPresentSrc)
        return;
    if (sPresentX0 == 0 && sPresentY0 == 0 && sPresentX1 == W && sPresentY1 == H)
        CtrBottom_Blit(sPresentSrc, 0, W);
    else
        CtrBottom_BlitRect(sPresentSrc, sPresentX0, sPresentY0, sPresentX1, sPresentY1);
    sPresentSrc = NULL;
}

static void SendDirty(void)
{
    if (sDirtyX0 < sDirtyX1 && sDirtyY0 < sDirtyY1 && !Transitioning())
        Present(sCanvas, sDirtyX0, sDirtyY0, sDirtyX1, sDirtyY1);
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

#define PRESS_SLOTS 8
#define GLIDE_FRAMES 14

typedef struct
{
    bool8 inGame;
    u8 mapSec;
    u16 hours;
    u8 minutes;
    u32 money;
    u8 cable;         /* the network link cable (enum CtrCableState) */
    u32 cableIp;      /* this console's address, to type into the emulator */
    u8 playerName[PLAYER_NAME_LENGTH + 1];
    MonView party[PARTY_SIZE];
    u8 enabled;  /* a bit per ACT_*: the menu would list it now (ACT_POKEMON:
                  * the MAP button, which took POKéMON's place) */
    bool8 partyOn; /* the cards open the party */
    u8 pressed;  /* ACT_* under the finger, a pending request, or NO_ACTION */
    bool8 cardsPressed;
    u8 iconFrame;
    u8 screen;
    /* SCREEN_MAP */
    u8 region;        /* the region shown */
    u8 playerRegion;  /* the player's */
    u8 regions;       /* how many the map can show */
    s16 mapX, mapY;   /* the player's cell */
    s16 curX, curY;   /* the cell picked, -1 for none */
    bool8 markerShown;
    u8 mapPressed;    /* MAPB_* under the finger, or NO_ACTION */
    /* SCREEN_ACTIONS and SCREEN_MOVES */
    bool8 battleWaiting;  /* the player's menu takes input */
    u8 battlePressed;     /* 0-3, BATTLE_BACK, or NO_ACTION */
    u8 moveCount, moveCursor;
    u8 moveHint[MAX_MON_MOVES]; /* MOVE HINTS (OPTIONS, ASSIST): HINT_* */
    u8 actionCursor;      /* the game's cursor in FIGHT/BAG/POKéMON/RUN */
    u16 moves[MAX_MON_MOVES];
    u8 pp[MAX_MON_MOVES], maxPP[MAX_MON_MOVES];
    /* SCREEN_FIELD: the field's message box is up (its text and palette, as a
     * hash, so that the panel is redrawn as the text prints) */
    bool8 talking;
    u32 messageHash;
    bool8 skipping, skipDown;
    /* SCREEN_DEX */
    u8 dexPage;           /* DEX_LIST or DEX_INFO */
    bool8 dexNational, dexNationalOn, dexOwnedOnly;
    u16 dexCount, dexCursor;
    s32 dexScroll;
    u16 dexSeen, dexOwned;
    u8 dexPressed;        /* DEXB_* or DEXI_* under the finger, or NO_ACTION */
    s16 dexRowDown;       /* the row under the finger, or -1 */
    /* SCREEN_OPTIONS */
    u8 optTab, optCursor, optPressed;
    u8 optValues[16];
    s32 jukeScroll;       /* the jukebox (3ds_frlg_jukebox.inc) */
    u16 jukeCursor, jukePlaying, jukeKept;
    s16 jukeRowDown;
    /* SCREEN_FIELD: the party (3ds_frlg_party.inc) */
    s8 partyPick;     /* the Pokémon picked, or -1: the party's buttons show */
    bool8 partySwap;  /* SWITCH waits for the other card */
    s8 partyOver;     /* the card a dragged one would swap with, or -1 */
    s8 dragFrom;      /* the card dragged, or -1 */
    s16 dragDX, dragDY; /* where it is drawn, from its place */
    s8 cardDown;      /* the card under the finger, or -1 */
    u8 partyPressed;  /* PB_* under the finger, or NO_ACTION */
    /* SCREEN_FIELD: the item shortcuts (3ds_frlg_shortcuts.inc) */
    u16 shortcut[4];  /* the item each would use, or ITEM_NONE */
    u16 shortcutCount[4];
    u8 shortcutDown;  /* the one under the finger (or asked for), or NO_ACTION */
    u8 statsMode;     /* the party's top card: its stats, IVs or EVs (STATS_*) */
    /* Motion (3ds_frlg_motion.inc): how far each button of the screen is
     * pressed in, each party card's highlight and how far it has faded in,
     * and the frame of a swap's glide (GLIDE_FRAMES: none) */
    u8 press[PRESS_SLOTS];
    u8 cardLook[PARTY_SIZE], cardLevel[PARTY_SIZE];
    u8 glideT;
    /* SCREEN_BAG */
    u8 bagPocket, bagPressed;
    u8 bagOn;         /* the side buttons that work, a bit each */
    u16 bagCount, bagCursor;
    s32 bagScroll;
    s16 bagRowDown;
    u32 bagHash;
    /* SCREEN_BOX */
    u8 boxNum, boxCursor, boxHeldBox, boxHeldPos, boxPressed, boxOver, boxToast, boxOn;
    s16 boxDragX, boxDragY; /* the Pokémon under the finger, or -1 */
    u32 boxHash;
    /* SCREEN_LEARN (the moves in moves, pp and maxPP; HMs in moveHint) */
    u16 learnNew, learnSpecies;
    u8 learnPick, learnPressed;
    bool8 learnForget, learnToast, learnSent;
    /* SCREEN_RELEARN (the Pokémon's name in name) */
    u16 relearnMoves[25], relearnSpecies;
    u8 relearnCount, relearnPick, relearnPressed, relearnPhase;
    u32 relearnText;
    bool8 relearnSent;
    s16 relearnDown;
    s32 relearnScroll;
    u32 relearnHash;
    /* SCREEN_GAMEBAG (the list in the bag* fields) */
    u8 gbPhase, gbLocation, gbMenuCount, gbMenuPick;
    u8 gbMenu[5];
    bool8 gbCanSwitch;
    /* SCREEN_GAMEPARTY (the cards in party, cardLook, cardLevel) */
    u8 gpPhase, gpFlags, gpPick, gpMenuPick, gpDown, gpPressed, gpMenuCount;
    const u8 *gpPrompt;
    const u8 *gpMenu[8];
    /* SCREEN_SUMMARY (the moves in moves, pp, maxPP; the party in party) */
    u8 sumPage, sumIndex, sumCount, sumCursor, sumLevel, sumDown, sumPressed;
    bool8 sumParty, sumSwapping, sumEgg;
    u8 sumName[POKEMON_NAME_LENGTH + 1];
    /* SCREEN_ITEMLIST (the list in the bag* fields) */
    u8 ilKind, ilPhase, ilMenuCount, ilMenuPick;
    bool8 ilCanClose;
    u32 ilMoney;
    const u8 *ilMenu[CTR_ITEMLIST_MENU_MAX];
    /* SCREEN_KEYBOARD */
    const u8 *nameTitle;
    u8 name[16];
    u8 nameMax, kbPage, keyDown;
} View;

static View sShown, sView;
static bool8 sDirty = TRUE;
static bool8 sInGame;
static u8 sRequest = NO_ACTION;
static u8 sRequestFrames;
static u8 sBattleTap = NO_ACTION;
static u8 sBattleTapFrames;
static bool8 sShowMap;
/* The touch Pokédex (3ds_frlg_dex.inc): open, and holding the game's
 * buttons until they are let go after it closes. */
static bool8 sShowDex, sDexHoldKeys;
static void ReadDex(View *v);
static void DrawDex(const View *v);
/* The touch OPTIONS page (3ds_frlg_options.inc). */
static bool8 sShowOptions;
static void ReadOptions(View *v);
static void DrawOptions(const View *v);
/* The party (3ds_frlg_party.inc). */
enum { CARD_LOOK_NORMAL, CARD_LOOK_PRESSED, CARD_LOOK_PICKED, CARD_LOOK_SWAP, CARD_LOOK_TARGET };
enum { PB_SUMMARY, PB_SWITCH, PB_PARTY, PB_PREV, PB_NEXT, PB_DONE, PB_COUNT };
static s8 sPartyPick = -1;  /* the Pokémon picked, or -1 */
static bool8 sPartySwap;    /* SWITCH: the next card tapped swaps with it */
static bool8 sPartyShown;   /* the party's buttons are up (the game's keys held) */
static void ReadPartyPick(View *v);
static u8 CardLook(const View *v, int i);
static void DrawPartyButton(u8 b, const View *v);
static void Request(u8 action);
/* Motion (3ds_frlg_motion.inc). */
static void Animate(View *v);
static void TransitionStart(const View *from, const View *to);
static void TransitionFrame(void);
static int GlideOffset(int i, int *dx, int *dy);
static void EaseParty(View *v);
static u32 EaseMoney(u32 money);
static s16 sGlideFrom[PARTY_SIZE][2];
static s8 sCardDragged = -1;
static s16 sCardDragDX, sCardDragDY;
static void GlideStart(int from, int to, int dragDX, int dragDY);
/* The touch bag (3ds_frlg_bag.inc). */
static bool8 sShowBag;
static void ReadBag(View *v);
static void DrawBag(const View *v);
static void BagResume(bool8 free);
/* The touch PC boxes (3ds_frlg_box.inc). */
static bool8 sShowBox;
static void ReadBox(View *v);
static void DrawBox(const View *v);
static void OpenBox(int partySlot);
static void BoxResumeCheck(u8 returned, bool8 free);
static bool8 sBoxFromPc;
/* The touch move-learning screen (3ds_frlg_learn.inc). */
static bool8 sLearnShown;
static bool8 ReadLearn(View *v);
static void DrawLearn(const View *v);
/* The touch move relearner (3ds_frlg_relearn.inc). */
static bool8 sRelearnShown, sRelearnHold;
static bool8 ReadRelearn(View *v);
static void DrawRelearn(const View *v);
static bool8 RedrawRelearn(const View *a, const View *b);
/* The game's own bag (3ds_frlg_gamebag.inc). */
static bool8 sGbHold;
static bool8 ReadGameBag(View *v);
static void DrawGameBag(const View *v);
static bool8 RedrawGameBag(const View *a, const View *b);
/* The game's own party menu (3ds_frlg_gameparty.inc). */
static bool8 sGpHold;
static bool8 ReadGameParty(View *v);
static void DrawGameParty(const View *v);
static bool8 RedrawGameParty(const View *a, const View *b);
/* The game's summary screen (3ds_frlg_summary.inc). */
static bool8 ReadSummary(View *v);
static void DrawSummary(const View *v);
static bool8 RedrawSummary(const View *a, const View *b);
/* The shop, TM Case and Berry Pouch (3ds_frlg_itemlist.inc). */
static bool8 ReadItemList(View *v);
static void DrawItemList(const View *v);
static bool8 RedrawItemList(const View *a, const View *b);
/* The item shortcuts (3ds_frlg_shortcuts.inc). */
static void ReadShortcuts(View *v);
static void DrawShortcuts(const View *v);
static u8 ShortcutAt(int x, int y);
#define SHORTCUT_REQUEST 0x40
/* While a Pokémon is picked the row holds the party's extras instead. */
enum { PX_BOXES, PX_RELEARN, PX_STATS, PX_COUNT };
enum { STATS_PLAIN, STATS_IV, STATS_EV, STATS_COUNT };
#define REQUEST_BOXES   0x50 /* the PC's boxes, from the field */
#define REQUEST_RELEARN 0x60 /* | slot: the move relearner for that Pokémon */
static u8 sStatsMode;
static u8 PartyExtraAt(int x, int y);
static bool8 PartyExtraReleased(const View *v, int x, int y);
/* The map's own state: the region shown and the cell picked, set to the
 * player's when it opens (sMapFresh). */
static bool8 sMapFresh;
static u8 sMapRegion;
static s16 sCurX = -1, sCurY = -1;
/* A tap on a printed message: A for the frame after it. */
static bool8 sPressA;
static u16 sPressKeys; /* the game's keys, pressed for a frame by a button */
/* SKIP: the message runs to its end on its own, A after A, until it closes
 * or asks something. */
static bool8 sSkipping;
static bool8 sSkipPressed;
/* What CtrMessage_OnlyOnBottom last said: BG0 is sent again when it changes. */
static bool8 sOnlyOnBottom;
/* Where the player was last seen on the map: kept while in a battle or a
 * menu, which have no map position of their own. */
static u8 sRegion;
static s16 sMapX = -1, sMapY = -1;
static u32 sFrame;

/* Touch: where it went down, and where it is. */
static bool8 sTouching;
static s16 sTouchX, sTouchY;
/* Taps through a message: one that went down while it was up, or came just
 * after it closed, is for the message and doesn't reach the panel below. */
#define TALK_GRACE_FRAMES 30
static bool8 sTouchForMessage;
static u32 sTalkEndFrame;
static bool8 sWasTalking;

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

void CtrText_SkipPage(u8 id);
bool8 CtrOakSpeech_Running(void);
bool8 CtrText_IsPrinting(u8 id);

/* ── The message box ───────────────────────────────────────────────────── */

/*
 * The field's message box (new_menu_helpers.c's standard text box, window 0)
 * shown on this screen as well: its pixels, as the game prints them, so the
 * text appears letter by letter, scrolls and shows its arrow as on the top
 * screen. It counts as up while its tiles are in BG0's tilemap: the game puts
 * them there when a message opens and clears them when it closes. Not during
 * the "Previously on your quest" replay, whose boxes are the replay's own.
 * It takes the whole screen. The top screen doesn't show the box
 * (CtrMessage_OnlyOnBottom); a tap here finishes the page or, once it is
 * printed, presses A.
 */
#define MSG_TILES_W 26
#define MSG_TILES_H 4
#define MSG_W (MSG_TILES_W * 8)
#define MSG_H (MSG_TILES_H * 8)
/* The battle's box (B_WIN_MSG) is wider: the decoded pixels have its width. */
#define BATTLE_MSG_TILES_W 28
#define MSG_STRIDE (BATTLE_MSG_TILES_W * 8)

/* Where the standard text box talks: the field (out of battle and out of the
 * quest log replay) and Oak's speech before a new game. */
static bool8 TalkingPlace(void)
{
    return (gMain.callback1 == CB1_Overworld && !gMain.inBattle && !QL_IS_PLAYBACK_STATE) || CtrOakSpeech_Running();
}

/* The rows of a battle above its text box. */
#define BATTLE_STAGE_ROWS 112

/* The battle scene itself, its intro included, not the Bag or party screens
 * it opens: its windows are the battle's, window 0 its text box. */
static bool8 BattleScene(void)
{
    const struct Window *win = &gWindows[B_WIN_MSG];

    return gMain.inBattle && win->tileData != NULL && win->window.bg == 0
        && win->window.tilemapLeft == 1 && win->window.tilemapTop == 15
        && win->window.width == BATTLE_MSG_TILES_W && win->window.height == MSG_TILES_H;
}

/* Window 0 is the standard text box, where it talks. */
static const struct Window *FieldMessageWindow(void)
{
    const struct Window *win = &gWindows[0];

    if (!TalkingPlace() || win->tileData == NULL
     || win->window.bg != 0 || win->window.width != MSG_TILES_W || win->window.height != MSG_TILES_H)
        return NULL;
    return win;
}

/* A window is up: its first tile is in BG0's tilemap, as PutWindowTilemap
 * puts it; a cleared window holds the clear tile instead. */
static bool8 WindowUp(const struct Window *win)
{
    const u16 *tilemap = GetBgTilemapBuffer(0);

    return win->tileData != NULL && tilemap != NULL
        && (tilemap[win->window.tilemapTop * 32 + win->window.tilemapLeft] & 0x3FF) == win->window.baseBlock;
}

/* A battle's text box (B_WIN_MSG), or the tutorials' (B_WIN_OAK_OLD_MAN)
 * where it is up instead. */
static const struct Window *BattleMessageWindow(void)
{
    static const u8 ids[] = { B_WIN_OAK_OLD_MAN, B_WIN_MSG };

    if (!BattleScene())
        return NULL;
    for (unsigned i = 0; i < ARRAY_COUNT(ids); ++i)
    {
        const struct Window *win = &gWindows[ids[i]];

        if (win->window.bg == 0 && win->window.width <= BATTLE_MSG_TILES_W
         && win->window.height == MSG_TILES_H && WindowUp(win))
            return win;
    }
    return NULL;
}

/* A battle's YES/NO box is up: A there would answer. */
static bool8 BattleYesNoUp(void)
{
    return gWindows[B_WIN_YESNO].window.bg == 0 && WindowUp(&gWindows[B_WIN_YESNO]);
}

/* The box is up. */
static const struct Window *MessageWindow(void)
{
    const struct Window *win = FieldMessageWindow();
    const u16 *tilemap = GetBgTilemapBuffer(0);

    if (win == NULL || tilemap == NULL
     || (tilemap[win->window.tilemapTop * 32 + win->window.tilemapLeft] & 0x3FF) != win->window.baseBlock)
        return NULL;
    return win;
}

/*
 * The message box is shown on this screen only: bg.c's
 * CopyBgTilemapBufferToVram asks, and sends the top screen a copy of BG0's
 * tilemap without the box and its frame (new_menu_helpers.c's dialogue frame:
 * two tiles left and right of the text, one above and below).
 */
/* Another window on BG0 besides the box (YES/NO, a list, the money box): A
 * there would choose something, so a tap leaves it to the buttons. */
static bool8 OtherWindowsUp(void)
{
    for (int i = 1; i < WINDOWS_MAX; ++i)
        if (gWindows[i].tileData != NULL && gWindows[i].window.bg == 0)
            return TRUE;
    return FALSE;
}

/* A for the message: only while a script holds the field (so that it can't
 * talk to someone again once the message is done) and nothing else on BG0
 * would take it as a choice. */
static bool8 CanPressA(void)
{
    return (CtrOakSpeech_Running() || (!FieldIsFree() && gMain.callback1 == CB1_Overworld)) && !OtherWindowsUp();
}

static void RunSkip(void)
{
    if (!sSkipping)
        return;
    /* Oak's speech closes the box between messages: there SKIP runs on until
     * a question (another window) or the end of the speech. */
    if ((MessageWindow() == NULL && !CtrOakSpeech_Running()) || OtherWindowsUp())
    {
        sSkipping = sSkipPressed = FALSE;
        return;
    }
    if (CtrText_IsPrinting(0))
        CtrText_SkipPage(0);
    /* A on every other frame: the game needs it let go between presses. */
    else if (!sSkipPressed && CanPressA())
        sPressA = TRUE;
    sSkipPressed = !sSkipPressed && sPressA;
}

bool8 CtrMessage_OnlyOnBottom(void)
{
    return FieldMessageWindow() != NULL || BattleScene();
}

/* A battle's text box and its frame: whole rows of BG0 (the box's frame
 * spans the screen). Nothing else on BG0 is there: the level-up stats are on
 * BG1, and the tutorials' box (B_WIN_OAK_OLD_MAN) takes the same place and is
 * shown on this screen too. */
static void MaskBattleTilemap(u16 *tilemap)
{
    int top = gWindows[B_WIN_MSG].window.tilemapTop;

    for (int y = top - 1; y < top + MSG_TILES_H + 1; ++y)
        for (int x = 0; x < 32; ++x)
            tilemap[y * 32 + x] = 0;
}

void CtrMessage_MaskTilemap(u16 *tilemap)
{
    const struct Window *win = &gWindows[0];

    if (BattleScene())
    {
        MaskBattleTilemap(tilemap);
        return;
    }
    {
    int x0 = win->window.tilemapLeft - 2, x1 = win->window.tilemapLeft + MSG_TILES_W + 2;
    int y0 = win->window.tilemapTop - 1, y1 = win->window.tilemapTop + MSG_TILES_H + 1;

    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 32) x1 = 32;
    if (y1 > 32) y1 = 32;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            tilemap[y * 32 + x] = 0;
    }
}

static u32 MessageHash(const struct Window *win)
{
    const u32 *tiles = (const u32 *)win->tileData;
    const u16 *pal = &gPlttBufferFaded[win->window.paletteNum * 16];
    u32 h = 2166136261u;

    for (int i = 0; i < win->window.width * MSG_TILES_H * 8; ++i)
        h = (h ^ tiles[i]) * 16777619u;
    for (int i = 0; i < 16; ++i)
        h = (h ^ pal[i]) * 16777619u;
    return h;
}

static bool8 Inside(int x, int y, int rx, int ry, int rw, int rh);

/* ── The keyboard ──────────────────────────────────────────────────────── */

/*
 * While a naming screen is up (the player's name, the rival's, a nickname, a
 * box name), the touch screen is a keyboard: QWERTY letters in either case,
 * the game's digits and symbols, SPACE, DEL and OK, and the name so far. A
 * key goes to naming_screen.c (CtrNaming_Key), which takes it as its own
 * keys: a character as A on it, DEL as B, OK as A on OK.
 */
enum { KB_UPPER, KB_LOWER, KB_SYMBOLS };
enum {
    KEY_CASE = 1, /* ABC/abc */
    KEY_PAGE,     /* 123/ABC */
    KEY_SPACE, KEY_DELETE, KEY_OK,
    KEY_CHAR = 0x100, /* | the character */
};
#define KB_KEY_H 34
#define KB_ROW_Y(r) (48 + (r) * (KB_KEY_H + 4))
#define KB_MAX_KEYS 48
#define KB_NO_KEY 0xFF

typedef struct {
    s16 x, y, w, h;
    u16 code;
} Key;

static u8 sKbPage = KB_UPPER;
static Key sKeys[KB_MAX_KEYS];
static u8 sKeyCount;
static u8 sKeysPage = 0xFF;

static void AddKey(int x, int y, int w, u16 code)
{
    if (sKeyCount < KB_MAX_KEYS)
        sKeys[sKeyCount++] = (Key){ x, y, w, KB_KEY_H, code };
}

/* A row of character keys, 30 wide on a 32 pitch, centred. */
static void AddCharRow(int row, const char *ascii)
{
    u8 chars[16];
    int n = 0, x;

    Ascii(ascii, chars, sizeof(chars));
    while (chars[n] != EOS)
        ++n;
    x = (W - n * 32 + 2) / 2;
    for (int i = 0; i < n; ++i)
        AddKey(x + i * 32, KB_ROW_Y(row), 30, KEY_CHAR | chars[i]);
}

static void AddCharCodes(int row, const u8 *chars, int n)
{
    int x = (W - n * 32 + 2) / 2;

    for (int i = 0; i < n; ++i)
        AddKey(x + i * 32, KB_ROW_Y(row), 30, KEY_CHAR | chars[i]);
}

static void BuildKeys(u8 page)
{
    static const u8 sSymbols1[] = {
        CHAR_EXCL_MARK, CHAR_QUESTION_MARK, CHAR_MALE, CHAR_FEMALE, CHAR_SLASH,
        CHAR_HYPHEN, CHAR_ELLIPSIS, CHAR_DBL_QUOTE_LEFT, CHAR_DBL_QUOTE_RIGHT,
    };
    static const u8 sSymbols2[] = { CHAR_SGL_QUOTE_LEFT, CHAR_SGL_QUOTE_RIGHT, CHAR_PERIOD, CHAR_COMMA };

    if (sKeysPage == page)
        return;
    sKeysPage = page;
    sKeyCount = 0;
    if (page == KB_SYMBOLS)
    {
        AddCharRow(0, "1234567890");
        AddCharCodes(1, sSymbols1, ARRAY_COUNT(sSymbols1));
        AddCharCodes(2, sSymbols2, ARRAY_COUNT(sSymbols2));
    }
    else
    {
        AddCharRow(0, page == KB_UPPER ? "QWERTYUIOP" : "qwertyuiop");
        AddCharRow(1, page == KB_UPPER ? "ASDFGHJKL" : "asdfghjkl");
        AddCharRow(2, page == KB_UPPER ? "ZXCVBNM.," : "zxcvbnm.,");
        AddKey(1, KB_ROW_Y(3), 76, KEY_CASE);
    }
    AddKey(79, KB_ROW_Y(3), 162, KEY_SPACE);
    AddKey(243, KB_ROW_Y(3), 76, KEY_DELETE);
    AddKey(1, KB_ROW_Y(4), 76, KEY_PAGE);
    AddKey(79, KB_ROW_Y(4), 240, KEY_OK);
}

static u8 KeyAt(int x, int y)
{
    for (int i = 0; i < sKeyCount; ++i)
        if (Inside(x, y, sKeys[i].x, sKeys[i].y, sKeys[i].w, sKeys[i].h))
            return i;
    return KB_NO_KEY;
}

static int NameLength(const View *v)
{
    int n = 0;

    while (n < v->nameMax && v->name[n] != EOS)
        ++n;
    return n;
}

static bool8 ReadKeyboard(View *v)
{
    const u8 *title, *text;
    u8 max;

    if (!CtrNaming_Get(&title, &text, &max))
        return FALSE;
    v->screen = SCREEN_KEYBOARD;
    v->nameTitle = title;
    if (max > sizeof(v->name) - 1)
        max = sizeof(v->name) - 1;
    v->nameMax = max;
    memset(v->name, EOS, sizeof(v->name));
    for (int i = 0; i < max && text[i] != EOS; ++i)
        v->name[i] = text[i];
    v->kbPage = sKbPage;
    v->keyDown = KB_NO_KEY;
    BuildKeys(sKbPage);
    return TRUE;
}

static const u8 *KeyLabel(const Key *k, const View *v, u8 *buf, int size)
{
    switch (k->code)
    {
    case KEY_CASE:   return Ascii(v->kbPage == KB_UPPER ? "abc" : "ABC", buf, size);
    case KEY_PAGE:   return Ascii(v->kbPage == KB_SYMBOLS ? "ABC" : "123", buf, size);
    case KEY_SPACE:  return Ascii("SPACE", buf, size);
    case KEY_DELETE: return Ascii("DEL", buf, size);
    case KEY_OK:     return Ascii("OK", buf, size);
    }
    buf[0] = k->code & 0xFF;
    buf[1] = EOS;
    return buf;
}

static void DrawKeyboard(const View *v)
{
    bool8 full = NameLength(v) >= v->nameMax;
    int boxW = 8 + v->nameMax * 14, boxX = (W - boxW) / 2;
    u8 buf[16];

    BuildKeys(v->kbPage);
    /* The title and the name so far, with a dash for each letter left */
    if (v->nameTitle != NULL)
        DrawStrCentred(&sSmall, v->nameTitle, W / 2, 2, C_WHITE, C_WHITE_SHADOW);
    CardFace(boxX, 17, boxW, 26, C565(0xFF, 0xFF, 0xFF), C565(0xD0, 0xDA, 0xE4));
    for (int i = 0; i < v->nameMax; ++i)
    {
        int cx = boxX + 4 + i * 14 + 7;

        if (v->name[i] != EOS)
        {
            buf[0] = v->name[i];
            buf[1] = EOS;
            DrawStrCentred(&sNormal, buf, cx, 22, C_TEXT, C_TEXT_SHADOW);
        }
        else
        {
            FillRect(cx - 5, 37, 10, 2, i == NameLength(v) ? C_HP_RED : C565(0x98, 0xA8, 0xB8));
        }
    }
    for (int i = 0; i < sKeyCount; ++i)
    {
        const Key *k = &sKeys[i];
        bool8 on = !(full && (k->code & KEY_CHAR || k->code == KEY_SPACE));
        bool8 down = on && v->keyDown == i;
        u16 colour = k->code == KEY_OK ? C_POKEMON : k->code & KEY_CHAR ? C_KEY : C_KEY_FN;
        u16 fg = on ? C_WHITE : Mix(C_WHITE, C_BATTLE_BOTTOM, 1, 2);

        BattleButton(k->x, k->y, k->w, k->h, colour, on, down, FALSE);
        DrawLabel(&sNormal, KeyLabel(k, v, buf, sizeof(buf)), k->x + k->w / 2,
                  k->y + (k->h - 14) / 2 - 1 + (down ? 2 : 0), 1, fg, Mix(colour, C_BLACK, 5, 8));
    }
}

static void KeyboardTap(const View *v, int x, int y)
{
    u8 i = KeyAt(x, y);
    u16 code;

    if (i == KB_NO_KEY)
        return;
    code = sKeys[i].code;
    switch (code)
    {
    case KEY_CASE:
        sKbPage = sKbPage == KB_UPPER ? KB_LOWER : KB_UPPER;
        break;
    case KEY_PAGE:
        sKbPage = sKbPage == KB_SYMBOLS ? KB_UPPER : KB_SYMBOLS;
        break;
    case KEY_SPACE:
        CtrNaming_Key(CTR_NAMING_KEY_CHAR | CHAR_SPACE);
        break;
    case KEY_DELETE:
        CtrNaming_Key(CTR_NAMING_KEY_DELETE);
        break;
    case KEY_OK:
        CtrNaming_Key(CTR_NAMING_KEY_OK);
        break;
    default:
        CtrNaming_Key(CTR_NAMING_KEY_CHAR | (code & 0xFF));
        break;
    }
}

static void ReadView(View *v)
{
    memset(v, 0, sizeof(*v));
    v->pressed = NO_ACTION;
    v->partyPick = v->partyOver = v->dragFrom = v->cardDown = -1;
    v->partyPressed = NO_ACTION;
    v->shortcutDown = NO_ACTION;
    sPartyShown = FALSE;
    v->cable = CtrCable_State();
    v->cableIp = CtrCable_Address();
    if (ReadKeyboard(v))
        return;
    if (ReadLearn(v) || ReadRelearn(v) || ReadGameBag(v) || ReadGameParty(v) || ReadSummary(v) || ReadItemList(v))
        return;
    /* Oak's speech, before the game is under way: only its messages. */
    if (CtrOakSpeech_Running())
    {
        const struct Window *win = MessageWindow();

        if (win != NULL)
        {
            v->talking = TRUE;
            v->messageHash = MessageHash(win);
        }
        return;
    }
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
    EaseParty(v);
    v->money = EaseMoney(v->money);
    if (FieldIsFree())
    {
        for (int a = 0; a < ACT_COUNT; ++a)
            if (CtrStartMenu_Has(a))
                v->enabled |= 1 << a;
        v->partyOn = (v->enabled >> ACT_POKEMON) & 1;
        v->enabled |= 1 << ACT_POKEMON; /* MAP */
    }
    if (gMain.inBattle)
    {
        /* The battle screens show neither the party nor the header: their
         * changes (the clock, an HP) are no reason to draw them again. */
        memset(v->party, 0, sizeof(v->party));
        v->hours = v->minutes = 0;
        v->money = 0;
        v->enabled = 0;
        sPartyPick = -1;
        sPartySwap = FALSE;
        u8 menu = CtrBattle_Menu();

        v->screen = menu == 2 ? SCREEN_MOVES : SCREEN_ACTIONS;
        v->battleWaiting = menu != 0;
        v->battlePressed = NO_ACTION;
        if (menu == 1)
            v->actionCursor = CtrBattle_ActionCursor();
        {
            const struct Window *win = BattleMessageWindow();

            /* the moves screen doesn't show the text */
            if (win != NULL && v->screen == SCREEN_ACTIONS)
                v->messageHash = MessageHash(win);
        }
        if (menu == 2)
        {
            const struct ChooseMoveStruct *info = CtrBattle_Moves(&v->moveCursor, &v->moveCount);

            for (int i = 0; i < MAX_MON_MOVES; ++i)
            {
                v->moves[i] = info->moves[i];
                v->pp[i] = info->currentPp[i];
                v->maxPP[i] = info->maxPp[i];
                v->moveHint[i] = MoveHint(info->moves[i]);
            }
        }
        return;
    }
    /* The touch boxes over Bill's PC's menu (3ds_frlg_box.inc): open while
     * the field waits for them, whatever its menu shows. */
    if (sShowBox && sBoxFromPc)
    {
        if (gMain.callback1 == CB1_Overworld && !QL_IS_PLAYBACK_STATE)
        {
            ReadBox(v);
            return;
        }
        sShowBox = FALSE;
    }
    {
        const struct Window *win = MessageWindow();

        if (win != NULL)
        {
            v->talking = TRUE;
            v->messageHash = MessageHash(win);
        }
    }
    /* The party's icons move only where the cards show. */
    if (!v->talking)
        v->iconFrame = (sFrame / 16) & 1;
    /* The Pokédex, only while the field is free: anything that takes it
     * closes it. */
    if (sShowDex && (!FieldIsFree() || v->talking))
        sShowDex = FALSE;
    if (sShowOptions && (!FieldIsFree() || v->talking))
        sShowOptions = FALSE;
    if (sShowBag && (!FieldIsFree() || v->talking))
        sShowBag = FALSE;
    if (sShowBox && (!FieldIsFree() || v->talking))
        sShowBox = FALSE;
    BagResume(FieldIsFree() && !v->talking);
    if (sShowBox)
    {
        ReadBox(v);
        return;
    }
    if (sShowBag)
    {
        ReadBag(v);
        return;
    }
    if (sShowOptions)
    {
        ReadOptions(v);
        return;
    }
    if (sShowDex)
    {
        ReadDex(v);
        return;
    }
    /* Only where the game could open its own map: the field, free. */
    if (sShowMap && FieldIsFree())
        sRegion = CtrRegionMap_Locate(&sMapX, &sMapY);
    if (sShowMap && sMapX >= 0 && !v->talking)
    {
        if (sMapFresh)
        {
            sMapFresh = FALSE;
            sMapRegion = sRegion;
            sCurX = sMapX;
            sCurY = sMapY;
        }
        v->screen = SCREEN_MAP;
        v->region = sMapRegion;
        v->playerRegion = sRegion;
        v->regions = CtrRegionMap_Regions();
        v->mapX = sMapX;
        v->mapY = sMapY;
        v->curX = sCurX;
        v->curY = sCurY;
        v->markerShown = (sFrame / 24) & 1 ? FALSE : TRUE;
        v->mapPressed = NO_ACTION;
        v->iconFrame = 0;
        /* the menu's buttons don't show */
        v->enabled = 0;
        v->partyOn = FALSE;
    }
    if (v->screen == SCREEN_FIELD)
    {
        ReadPartyPick(v);
        ReadShortcuts(v);
    }
}

/* ── Layout ────────────────────────────────────────────────────────────── */

#define HEADER_H 24
#define CARD_W 154
#define CARD_H 36
#define CARD_X(i) (4 + ((i) & 1) * (CARD_W + 4))
#define CARD_Y(i) (HEADER_H + 4 + ((i) >> 1) * (CARD_H + 3))
#define CARDS_BOTTOM (CARD_Y(4) + CARD_H)
/* the item shortcuts, a row between the cards and the buttons */
#define SHORTCUTS 4
#define SHORTCUT_Y (CARDS_BOTTOM + 3)
#define SHORTCUT_H 26
#define SHORTCUT_W ((W - 8 - (SHORTCUTS - 1) * 4) / SHORTCUTS)
#define SHORTCUT_X(i) (4 + (i) * (SHORTCUT_W + 4))
#define BUTTON_W 100
#define BUTTON_H 30
#define BUTTON_X(a) (4 + ((a) % 3) * (BUTTON_W + 6))
#define BUTTON_Y(a) (SHORTCUT_Y + SHORTCUT_H + 3 + ((a) / 3) * (BUTTON_H + 3))

static u8 ButtonAt(int x, int y)
{
    for (int a = 0; a < ACT_COUNT; ++a)
        if (x >= BUTTON_X(a) && x < BUTTON_X(a) + BUTTON_W && y >= BUTTON_Y(a) && y < BUTTON_Y(a) + BUTTON_H)
            return a;
    return NO_ACTION;
}

static bool8 Inside(int x, int y, int rx, int ry, int rw, int rh)
{
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static bool8 HeaderAt(int x, int y)
{
    (void)x;
    return y < HEADER_H;
}

/*
 * Battle, laid out as Black 2 and White 2's touch screen: the text at the
 * top, a big FIGHT in the middle, BAG, RUN and POKéMON along the bottom
 * (RUN smaller, between them). In the game's order: FIGHT, BAG, POKéMON,
 * RUN.
 */
typedef struct { s16 x, y, w, h; } Rect;
static const Rect sActionRects[4] = {
    { 34, 88, 252, 84 },  /* FIGHT */
    { 8, 184, 100, 48 },  /* BAG */
    { 212, 184, 100, 48 },/* POKéMON */
    { 118, 192, 84, 40 }, /* RUN */
};
#define BATTLE_MSG_X 8
#define BATTLE_MSG_Y 8
#define BATTLE_MSG_W (W - 16)
#define BATTLE_MSG_H 72
/* The moves, in the game's 2x2 order, and CANCEL under them. */
#define MOVE_W 148
#define MOVE_H 80
#define MOVE_X(i) (8 + ((i) & 1) * (MOVE_W + 8))
#define MOVE_Y(i) (8 + ((i) >> 1) * (MOVE_H + 10))
#define BACK_X 40
#define BACK_Y (MOVE_Y(2) + MOVE_H + 12)
#define BACK_W (W - 80)
#define BACK_H (H - 8 - BACK_Y)
/* The map: the art's (16,16)-(224,160) at 1:1 on the left, the place
 * picked under it, and HERE, the region and CLOSE down the right. The
 * game's cells are 8x8, cell (0,0) at (32,32) of the art. */
#define ART_X0 16
#define ART_Y0 16
#define ART_W 208
#define ART_H 144
#define MAP_X 8
#define MAP_Y (HEADER_H + 8)
#define MAP_CELLS_W 22
#define MAP_CELLS_H 15
#define CELL_X(cx) (MAP_X - ART_X0 + 32 + 8 * (cx))
#define CELL_Y(cy) (MAP_Y - ART_Y0 + 32 + 8 * (cy))
#define INFO_X 4
#define INFO_Y (MAP_Y + ART_H + 8)
#define INFO_W (MAP_X + ART_W + 4 - INFO_X)
#define INFO_H (H - 6 - INFO_Y)
#define SIDE_X (INFO_X + INFO_W + 6)
#define SIDE_W (W - 4 - SIDE_X)
#define SIDE_H 44
enum { MAPB_HERE, MAPB_REGION, MAPB_CLOSE, MAPB_COUNT };
static const s16 sMapButtonY[MAPB_COUNT] = { MAP_Y - 4, MAP_Y + 48, H - 6 - SIDE_H };
#define LEGEND_Y (MAP_Y + 104)
#define LEGEND_H (sMapButtonY[MAPB_CLOSE] - 10 - LEGEND_Y)

static u8 MapButtonAt(int x, int y)
{
    for (int b = 0; b < MAPB_COUNT; ++b)
        if (x >= SIDE_X && x < SIDE_X + SIDE_W && y >= sMapButtonY[b] && y < sMapButtonY[b] + SIDE_H)
            return b;
    return NO_ACTION;
}

/* The cell under a point of the map, or FALSE outside it. */
static bool8 MapCellAt(int x, int y, s16 *cx, s16 *cy)
{
    int ix = x - CELL_X(0), iy = y - CELL_Y(0);

    if (x < MAP_X || x >= MAP_X + ART_W || y < MAP_Y || y >= MAP_Y + ART_H)
        return FALSE;
    ix = ix < 0 ? 0 : ix >> 3;
    iy = iy < 0 ? 0 : iy >> 3;
    *cx = ix >= MAP_CELLS_W ? MAP_CELLS_W - 1 : ix;
    *cy = iy >= MAP_CELLS_H ? MAP_CELLS_H - 1 : iy;
    return TRUE;
}

static u8 ActionAt(int x, int y)
{
    for (int i = 0; i < 4; ++i)
        if (Inside(x, y, sActionRects[i].x, sActionRects[i].y, sActionRects[i].w, sActionRects[i].h))
            return i;
    return NO_ACTION;
}

static u8 MoveAt(int x, int y)
{
    for (int i = 0; i < MAX_MON_MOVES; ++i)
        if (Inside(x, y, MOVE_X(i), MOVE_Y(i), MOVE_W, MOVE_H))
            return i;
    if (Inside(x, y, BACK_X, BACK_Y, BACK_W, BACK_H))
        return BATTLE_BACK;
    return NO_ACTION;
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

/* Under each card's icon, as DrawCard left it before the icon: an icon's
 * next frame is that and the icon, not the whole card. */
#define ICON_UNDER 32
static u16 sIconUnder[PARTY_SIZE][ICON_UNDER * ICON_UNDER];

static void DrawCardIcon(int i, const MonView *m, u8 frame)
{
    int x = CARD_X(i), y = CARD_Y(i);

    for (int c = 0; c < ICON_UNDER; ++c)
        memcpy(&sCanvas[(x + 3 + c) * H + (H - (y + 2 + ICON_UNDER))], &sIconUnder[i][c * ICON_UNDER],
               ICON_UNDER * sizeof(u16));
    DrawIcon(m, x + 3, y + 2, m->isEgg || m->hp == 0 ? 0 : frame);
}

static void DrawCard(int i, const MonView *m, u8 frame, u8 look, u8 level)
{
    int x = CARD_X(i), y = CARD_Y(i);
    u8 buf[16];
    u16 top, bottom, toTop = 0, toBottom = 0;
    int dx, dy;

    if (GlideOffset(i, &dx, &dy))
        x += dx, y += dy;

    if (m->species == SPECIES_NONE)
    {
        FlatBox(x, y, CARD_W, CARD_H, 7, C_BATTLE_EDGE, 9);
        FlatBox(x + 2, y + 2, CARD_W - 4, CARD_H - 4, 5, C_BATTLE_EMPTY, 9);
        return;
    }
    if (look == CARD_LOOK_PICKED)
        toTop = C565(0xFF, 0xF8, 0xD8), toBottom = C565(0xF8, 0xCC, 0x58);
    else if (look == CARD_LOOK_SWAP)
        toTop = C565(0xFF, 0xE8, 0xB8), toBottom = C565(0xF0, 0x98, 0x38);
    else if (look == CARD_LOOK_TARGET)
        toTop = C565(0xE0, 0xFF, 0xE0), toBottom = C565(0x88, 0xD8, 0x90);
    else if (look == CARD_LOOK_PRESSED)
        toTop = C565(0xD8, 0xF0, 0xFF), toBottom = C565(0x90, 0xC8, 0xF0);
    if (!m->isEgg && m->hp == 0)
        top = C565(0xFF, 0xE8, 0xE4), bottom = C565(0xE8, 0xB0, 0xA8);
    else
        top = C565(0xFF, 0xFF, 0xFF), bottom = C565(0xC8, 0xD4, 0xE0);
    /* the highlight fades in and out (Motion) */
    if (look != CARD_LOOK_NORMAL && level)
    {
        top = Mix(top, toTop, level, 16);
        bottom = Mix(bottom, toBottom, level, 16);
    }
    CardFace(x, y, CARD_W, CARD_H, top, bottom);
    /* the icon on a round plate */
    FlatBox(x + 4, y + 4, 30, 30, 15, Mix(bottom, C_CARD_RIM, 1, 5), 16);
    /* what's under the icon, for its next frame (DrawCardIcon) */
    for (int c = 0; c < ICON_UNDER; ++c)
        memcpy(&sIconUnder[i][c * ICON_UNDER], &sCanvas[(x + 3 + c) * H + (H - (y + 2 + ICON_UNDER))],
               ICON_UNDER * sizeof(u16));
    DrawIcon(m, x + 3, y + 2, m->isEgg || m->hp == 0 ? 0 : frame);
    DrawStr(&sNormal, m->name, x + 38, y + 3, C_TEXT, C_TEXT_SHADOW);
    if (m->isEgg)
        return;
    /* Level, right of the name. */
    {
        int right = x + CARD_W - 7 - NumberWidth(&sSmall, m->level);

        DrawNumber(&sSmall, m->level, x + CARD_W - 7, y + 4, C_TEXT, C_TEXT_SHADOW);
        DrawStrRight(&sSmall, Ascii("Lv", buf, sizeof(buf)), right, y + 4, C_TEXT, C_TEXT_SHADOW);
    }
    /* HP: the bar, with the status tag before it, and the numbers after. */
    {
        int barX = x + 38, barW = 68, barY = y + 25;
        u16 tagColour;
        const char *tag = StatusTag(m, &tagColour);

        if (tag)
        {
            FlatBox(barX - 1, barY - 4, 25, 13, 5, tagColour, 16);
            DrawLabel(&sSmall, Ascii(tag, buf, sizeof(buf)), barX + 11, barY - 4, 1, C_WHITE, Mix(tagColour, C_BLACK, 1, 2));
            barX += 27;
            barW -= 27;
        }
        FlatBox(barX, barY - 1, barW, 7, 3, C_HP_BACK, 16);
        if (m->maxHP && m->hp)
        {
            int fill = (barW - 2) * m->hp / m->maxHP;
            u16 colour = m->hp * 2 > m->maxHP ? C_HP_GREEN : m->hp * 5 > m->maxHP ? C_HP_YELLOW : C_HP_RED;

            if (fill < 2) fill = 2;
            FlatBox(barX + 1, barY, fill, 5, 2, colour, 16);
            FillRect(barX + 2, barY + 1, fill - 2, 1, Mix(colour, C_WHITE, 1, 2));
        }
        {
            int right = x + CARD_W - 7 - NumberWidth(&sSmall, m->maxHP);

            DrawNumber(&sSmall, m->maxHP, x + CARD_W - 7, y + 21, C_TEXT, C_TEXT_SHADOW);
            DrawStrRight(&sSmall, Ascii("/", buf, sizeof(buf)), right, y + 21, C_TEXT, C_TEXT_SHADOW);
            right -= StrWidth(&sSmall, buf);
            DrawNumber(&sSmall, m->hp, right, y + 21, C_TEXT, C_TEXT_SHADOW);
        }
    }
}

/* The party's cards; those gliding to a new place (a swap) over the rest. */
static void DrawCards(const View *v)
{
    int dx, dy;

    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < PARTY_SIZE; ++i)
            if ((GlideOffset(i, &dx, &dy) != 0) == pass)
                DrawCard(i, &v->party[i], v->iconFrame, v->cardLook[i], v->cardLevel[i]);
}

static const u8 *ButtonLabel(u8 action, const View *v)
{
    switch (action)
    {
    case ACT_POKEDEX: return gText_MenuPokedex;
    case ACT_POKEMON: { static u8 map[4]; return Ascii("MAP", map, sizeof(map)); }
    case ACT_BAG: return gText_MenuBag;
    case ACT_PLAYER: return v->playerName;
    case ACT_SAVE: return gText_MenuSave;
    default: return gText_MenuOption;
    }
}

static void DrawButton(u8 action, const View *v)
{
    static const u16 colours[ACT_COUNT] = {
        [ACT_POKEDEX] = C_FIGHT, [ACT_POKEMON] = C_POKEMON, [ACT_BAG] = C_BAG,
        [ACT_PLAYER] = C_RUN, [ACT_SAVE] = C_SAVE, [ACT_OPTION] = C_CANCEL,
    };
    bool8 on = (v->enabled >> action) & 1;

    LabelButtonLevel(BUTTON_X(action), BUTTON_Y(action), BUTTON_W, BUTTON_H, colours[action], on,
                     on ? v->press[action] : 0, ButtonLabel(action, v));
}

/* The network link cable: its state, and this console's address for the
 * other player to type into VBA-M (Link > Start Network > Client). Its
 * right edge is returned. */
static int DrawCableChip(const View *v, int x, int y, int w, int h)
{
    static const char *const states[] = { "", "CABLE: WAITING", "CABLE: LINKED", "CABLE: NO WI-FI" };
    u16 colour = v->cable == CTR_CABLE_LINKED ? C_POKEMON : v->cable == CTR_CABLE_WAITING ? C565(0xE0, 0x90, 0x20) : C_FIGHT;
    u8 buf[32];
    char ip[20];
    int tx;

    FlatBox(x, y, w, h, h / 2, C565(0x10, 0x16, 0x20), 16);
    FlatBox(x + 2, y + 2, w - 4, h - 4, (h - 4) / 2, Mix(colour, C_BLACK, 6, 16), 16);
    snprintf(ip, sizeof(ip), "%lu.%lu.%lu.%lu", (unsigned long)(v->cableIp & 0xFF),
             (unsigned long)((v->cableIp >> 8) & 0xFF), (unsigned long)((v->cableIp >> 16) & 0xFF),
             (unsigned long)(v->cableIp >> 24));
    if (h >= 28)
    {
        /* two lines: the state (without "CABLE: "), the address under it */
        DrawStrCentred(&sSmall, Ascii(states[v->cable < 4 ? v->cable : 0] + 7, buf, sizeof(buf)), x + w / 2, y + h / 2 - 13,
                       C_WHITE, C_BLACK);
        if (v->cableIp)
            DrawStrCentred(&sSmall, Ascii(ip, buf, sizeof(buf)), x + w / 2, y + h / 2 + 1, C565(0xFF, 0xF0, 0xB0), C_BLACK);
        return x + w;
    }
    tx = DrawStr(&sSmall, Ascii(states[v->cable < 4 ? v->cable : 0], buf, sizeof(buf)), x + 8, y + (h - 12) / 2,
                 C_WHITE, C_BLACK);
    if (v->cableIp)
        DrawStr(&sSmall, Ascii(ip, buf, sizeof(buf)), tx + 8, y + (h - 12) / 2, C565(0xFF, 0xF0, 0xB0), C_BLACK);
    return x + w;
}

static void DrawHeader(const View *v)
{
    u8 name[32], buf[16];
    int x;

    SoftBox(0, 0, W, HEADER_H, 0, C565(0x48, 0x56, 0x6C), C565(0x36, 0x42, 0x54), C565(0x26, 0x2E, 0x3C),
            C565(0x1C, 0x22, 0x2C), 16);
    FillRect(0, HEADER_H - 1, W, 1, C565(0x68, 0x80, 0x98));
    FlatBox(0, HEADER_H, W, 2, 0, C_BLACK, 6);
    if (v->cable != CTR_CABLE_OFF)
        x = DrawCableChip(v, 4, 2, 200, HEADER_H - 4);
    else
    {
        GetMapName(name, v->mapSec, 0);
        x = DrawStr(&sNormal, name, 8, 5, C_WHITE, C_WHITE_SHADOW);
    }
    /* The name opens the map, outside a battle. */
    if (v->cable == CTR_CABLE_OFF && (v->screen == SCREEN_FIELD || v->screen == SCREEN_MAP))
    {
        bool8 open = v->screen == SCREEN_MAP;

        FlatBox(x + 6, 4, 32, 16, 8, open ? C_WHITE : C565(0x80, 0xB8, 0xE8), 16);
        FlatBox(x + 7, 5, 30, 14, 7, open ? C565(0x80, 0xB8, 0xE8) : C565(0x24, 0x34, 0x4C), 16);
        DrawLabel(&sSmall, Ascii("MAP", buf, sizeof(buf)), x + 22, 5, 1, C_WHITE, C565(0x10, 0x18, 0x28));
    }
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
        DrawStrRight(&sSmall, time, x, 6, C565(0x98, 0xC0, 0xE8), C_WHITE_SHADOW);
    }
}

/* ── Battle ── */

static const u16 sTypeColours[NUMBER_OF_MON_TYPES] = {
    [TYPE_NORMAL]   = C565(0xA8, 0xA4, 0x8C), [TYPE_FIGHTING] = C565(0xC0, 0x30, 0x28),
    [TYPE_FLYING]   = C565(0xA8, 0x90, 0xF0), [TYPE_POISON]   = C565(0xA0, 0x40, 0xA0),
    [TYPE_GROUND]   = C565(0xE0, 0xC0, 0x68), [TYPE_ROCK]     = C565(0xB8, 0xA0, 0x38),
    [TYPE_BUG]      = C565(0xA8, 0xB8, 0x20), [TYPE_GHOST]    = C565(0x70, 0x58, 0x98),
    [TYPE_STEEL]    = C565(0xB8, 0xB8, 0xD0), [TYPE_MYSTERY]  = C565(0x68, 0xA0, 0x90),
    [TYPE_FIRE]     = C565(0xF0, 0x80, 0x30), [TYPE_WATER]    = C565(0x68, 0x90, 0xF0),
    [TYPE_GRASS]    = C565(0x78, 0xC8, 0x50), [TYPE_ELECTRIC] = C565(0xF8, 0xD0, 0x30),
    [TYPE_PSYCHIC]  = C565(0xF8, 0x58, 0x88), [TYPE_ICE]      = C565(0x98, 0xD8, 0xD8),
    [TYPE_DRAGON]   = C565(0x70, 0x38, 0xF8), [TYPE_DARK]     = C565(0x70, 0x58, 0x48),
};

/* The state an action's button is drawn in: lit, pressed, ringed. */
static u8 ActionLook(const View *v, int i)
{
    bool8 on = v->battleWaiting;
    bool8 down = on && v->battlePressed == i;
    bool8 ring = on && i == v->actionCursor && !down;

    return on | ring << 2 | (on ? v->press[i] : 0) << 3;
}

static void DrawAction(const View *v, int i)
{
    static const u16 colours[4] = {C_FIGHT, C_BAG, C_POKEMON, C_RUN};
    u8 buf[12];

    {
        const Rect *r = &sActionRects[i];
        bool8 on = v->battleWaiting;
        bool8 down = on && v->battlePressed == i;
        bool8 ring = on && i == v->actionCursor && !down;
        int level = on ? v->press[i] : 0;
        const u8 *label = i == 0 ? Ascii("FIGHT", buf, sizeof(buf)) : i == 1 ? Ascii("BAG", buf, sizeof(buf))
                        : i == 2 ? gText_MenuPokemon : Ascii("RUN", buf, sizeof(buf));
        u16 fg = on ? C_WHITE : Mix(C_WHITE, C_BATTLE_BOTTOM, 1, 2);
        u16 outline = Mix(on ? colours[i] : Mix(colours[i], C_BATTLE_BOTTOM, 5, 8), C_BLACK, 5, 8);
        int y = r->y + PRESS_DY(level);

        BattleButtonLevel(r->x, r->y, r->w, r->h, colours[i], on, level, ring);
        if (i == 0)
            DrawLabel(&sNormal, label, r->x + r->w / 2, y + (r->h - 39) / 2, 3, fg, outline);
        else
            DrawLabel(&sNormal, label, r->x + r->w / 2, y + (r->h - 26) / 2, 2, fg, outline);
    }
}

static void DrawActions(const View *v)
{
    for (int i = 0; i < 4; ++i)
        DrawAction(v, i);
}

/* The hint over a move's button (MOVE HINTS): how its type would do
 * against the foe's, by the game's own type chart. Singles only (in a double
 * battle the target is not picked yet), and only attacks. */
enum { HINT_NONE, HINT_NO_EFFECT, HINT_WEAK, HINT_SUPER };

static u8 MoveHint(u16 move)
{
    u8 target, type, t1, t2;
    int mul = 100;

    if (!CtrOption_MoveHints() || move == MOVE_NONE || gBattleMoves[move].power == 0
     || (gBattleTypeFlags & BATTLE_TYPE_DOUBLE))
        return HINT_NONE;
    target = GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT);
    if (target >= gBattlersCount || gBattleMons[target].hp == 0)
        return HINT_NONE;
    type = gBattleMoves[move].type;
    t1 = gBattleMons[target].type1;
    t2 = gBattleMons[target].type2;
    for (int i = 0; TYPE_EFFECT_ATK_TYPE(i) != TYPE_ENDTABLE; i += 3)
    {
        if (TYPE_EFFECT_ATK_TYPE(i) != type)
            continue;
        if (TYPE_EFFECT_DEF_TYPE(i) == t1)
            mul = mul * TYPE_EFFECT_MULTIPLIER(i) / 10;
        if (TYPE_EFFECT_DEF_TYPE(i) == t2 && t2 != t1)
            mul = mul * TYPE_EFFECT_MULTIPLIER(i) / 10;
    }
    return mul == 0 ? HINT_NO_EFFECT : mul < 100 ? HINT_WEAK : mul > 100 ? HINT_SUPER : HINT_NONE;
}

static void DrawMove(const View *v, int i)
{
    u8 buf[24];

    do
    {
        int x = MOVE_X(i), y = MOVE_Y(i);
        u16 move = i < v->moveCount ? v->moves[i] : MOVE_NONE;
        u8 type;
        u16 colour, outline, fg;
        bool8 down, on;

        if (move == MOVE_NONE)
        {
            FlatBox(x, y, MOVE_W, MOVE_H, BATTLE_RADIUS, C_BATTLE_EDGE, 10);
            FlatBox(x + 2, y + 2, MOVE_W - 4, MOVE_H - 4, BATTLE_RADIUS - 2, C_BATTLE_EMPTY, 10);
            break;
        }
        type = gBattleMoves[move].type;
        colour = type < NUMBER_OF_MON_TYPES ? sTypeColours[type] : C_CANCEL;
        on = v->pp[i] != 0;
        down = v->battlePressed == i;
        BattleButtonLevel(x, y, MOVE_W, MOVE_H, colour, on, v->press[i], i == v->moveCursor && !down);
        y += PRESS_DY(v->press[i]);
        fg = on ? C_WHITE : Mix(C_WHITE, C_BATTLE_BOTTOM, 1, 2);
        outline = Mix(on ? colour : Mix(colour, C_BATTLE_BOTTOM, 5, 8), C_BLACK, 5, 8);
        /* The name, as large as fits; then the type in a tag and the PP. */
        if (StrWidth(&sNormal, gMoveNames[move]) * 2 <= MOVE_W - 14)
            DrawLabel(&sNormal, gMoveNames[move], x + MOVE_W / 2, y + 16, 2, fg, outline);
        else if (StrWidth(&sSmall, gMoveNames[move]) * 2 <= MOVE_W - 14)
            DrawLabel(&sSmall, gMoveNames[move], x + MOVE_W / 2, y + 18, 2, fg, outline);
        else
            DrawLabel(&sNormal, gMoveNames[move], x + MOVE_W / 2, y + 22, 1, fg, outline);
        if (v->moveHint[i] != HINT_NONE)
        {
            static const char *const hints[] = {"", "NO EFFECT", "NOT VERY EFFECTIVE", "SUPER EFFECTIVE"};
            static const u16 hintColours[] = {0, C565(0x70, 0x78, 0x88), C565(0xE8, 0x90, 0x30), C565(0x40, 0xC8, 0x60)};
            u16 hc = hintColours[v->moveHint[i]];
            const u8 *label = Ascii(hints[v->moveHint[i]], buf, sizeof(buf));
            int hw = StrWidth(&sSmall, label) + 12;

            FlatBox(x + (MOVE_W - hw) / 2, y + 3, hw, 13, 6, on ? hc : Mix(hc, C_BATTLE_BOTTOM, 1, 2), 16);
            DrawLabel(&sSmall, label, x + MOVE_W / 2, y + 2, 1, C_WHITE, Mix(hc, C_BLACK, 1, 2));
        }
        if (type < NUMBER_OF_MON_TYPES)
        {
            int tw = StrWidth(&sSmall, gTypeNames[type]) + 14;
            u16 tag = Mix(colour, C_BLACK, 1, 2);

            FlatBox(x + 9, y + MOVE_H - 31, tw, 19, 9, Mix(colour, C_WHITE, 1, 2), 16);
            FlatBox(x + 10, y + MOVE_H - 30, tw - 2, 17, 8, on ? tag : Mix(tag, C_BATTLE_BOTTOM, 1, 2), 16);
            DrawLabel(&sSmall, gTypeNames[type], x + 9 + tw / 2, y + MOVE_H - 28, 1, fg, Mix(tag, C_BLACK, 1, 2));
        }
        {
            u8 *p = buf;
            const u8 *t;

            p = (u8 *)Ascii("PP ", buf, sizeof(buf)) + 3;
            t = Number(v->pp[i], EOS, p);
            while (*t != EOS) *p++ = *t++;
            *p++ = CHAR_SLASH;
            t = Number(v->maxPP[i], EOS, p);
            while (*t != EOS) *p++ = *t++;
            *p = EOS;
            DrawLabel(&sNormal, buf, x + MOVE_W - 14 - StrWidth(&sNormal, buf) / 2, y + MOVE_H - 30, 1,
                      v->pp[i] == 0 ? C_HP_RED : v->pp[i] * 4 <= v->maxPP[i] ? C_HP_YELLOW : fg, outline);
        }
    } while (0);
}

static void DrawBack(const View *v)
{
    u8 buf[12];

    BattleButtonLevel(BACK_X, BACK_Y, BACK_W, BACK_H, C_CANCEL, TRUE, v->press[BATTLE_BACK],
                      v->moveCursor == BATTLE_BACK && v->battlePressed != BATTLE_BACK);
    DrawLabel(&sNormal, Ascii("CANCEL", buf, sizeof(buf)), BACK_X + BACK_W / 2,
              BACK_Y + (BACK_H - 26) / 2 + PRESS_DY(v->press[BATTLE_BACK]), 2, C_WHITE,
              Mix(C_CANCEL, C_BLACK, 5, 8));
}

static void DrawMoves(const View *v)
{
    for (int i = 0; i < MAX_MON_MOVES; ++i)
        DrawMove(v, i);
    DrawBack(v);
}

/* ── Region map ── */

/* The region's art decoded once: 240x160, RGB565, row-major, 0 where the
 * art is transparent. */
static u16 sMapArt[240 * 160];
static u8 sMapArtRegion = 0xFF;
static u16 sPlayerIcon[16 * 16];
static bool8 sPlayerIconReady;

static void Decode4bpp(const u8 *tiles, const u16 *tilemap, int widthTiles, int heightTiles, int mapStride,
                       const u16 *pal, int colours, u16 *dst, int dstStride)
{
    for (int ty = 0; ty < heightTiles; ++ty)
        for (int tx = 0; tx < widthTiles; ++tx)
        {
            u16 e = tilemap ? tilemap[ty * mapStride + tx] : (u16)(ty * widthTiles + tx);
            const u8 *tile = tiles + (e & 0x3FF) * 32;
            int bank = (e >> 12) & 15;
            bool8 hf = (e >> 10) & 1, vf = (e >> 11) & 1;

            for (int r = 0; r < 8; ++r)
                for (int c = 0; c < 8; ++c)
                {
                    u8 b = tile[r * 4 + c / 2];
                    u8 i = c & 1 ? b >> 4 : b & 15;
                    int px = tx * 8 + (hf ? 7 - c : c), py = ty * 8 + (vf ? 7 - r : r);
                    int k = bank * 16 + i;

                    u16 c = 0;

                    if (i && k < colours)
                    {
                        c = Rgb565(pal[k]);
                        if (c == 0)
                            c = 1; /* black stays drawn: 0 is transparent here */
                    }
                    dst[py * dstStride + px] = c;
                }
        }
}

static void LoadMapArt(u8 region)
{
    static u8 tiles[0x4000];
    static u16 tilemap[600];
    static u8 iconTiles[16 * 16 / 2];
    const u32 *tilesLz, *tilemapLz, *iconLz;
    const u16 *pal, *iconPal;
    u16 colours;

    CtrRegionMap_Art(region, &tilesLz, &tilemapLz, &pal, &colours, &iconLz, &iconPal);
    if (region != sMapArtRegion)
    {
        LZ77UnCompWram(tilesLz, tiles);
        LZ77UnCompWram(tilemapLz, tilemap);
        Decode4bpp(tiles, tilemap, 30, 20, 30, pal, colours, sMapArt, 240);
        sMapArtRegion = region;
    }
    if (!sPlayerIconReady)
    {
        LZ77UnCompWram(iconLz, iconTiles);
        Decode4bpp(iconTiles, NULL, 2, 2, 2, iconPal, 16, sPlayerIcon, 16);
        sPlayerIconReady = TRUE;
    }
}

/* The art under the map's window, column by column as the canvas is, and
 * what is in each of the region's cells (CtrRegionMap_Cells). */
static u16 sMapCols[ART_W * ART_H];
static u8 sMapColsRegion = 0xFF;
static u8 sCellMap[MAP_CELLS_W * MAP_CELLS_H], sCellDungeon[MAP_CELLS_W * MAP_CELLS_H];
static u8 sCellMapType[MAP_CELLS_W * MAP_CELLS_H], sCellDungeonType[MAP_CELLS_W * MAP_CELLS_H];
enum { MT_NONE, MT_ROUTE, MT_VISITED, MT_NEW };

static void LoadMapCells(u8 region)
{
    LoadMapArt(region);
    if (sMapColsRegion != region)
    {
        for (int x = 0; x < ART_W; ++x)
            for (int y = 0; y < ART_H; ++y)
            {
                u16 c = sMapArt[(ART_Y0 + y) * 240 + ART_X0 + x];

                sMapCols[x * ART_H + (ART_H - 1 - y)] = c ? c : C565(0xF8, 0xF8, 0xF0);
            }
        sMapColsRegion = region;
    }
    CtrRegionMap_Cells(region, sCellMap, sCellDungeon, sCellMapType, sCellDungeonType);
}

/* The place a cell stands for: the town or route, else the cave on it. */
static u8 CellPlace(int cx, int cy, u8 *type)
{
    int i = cy * MAP_CELLS_W + cx;

    if (cx < 0 || cy < 0 || cx >= MAP_CELLS_W || cy >= MAP_CELLS_H)
    {
        *type = MT_NONE;
        return MAPSEC_NONE;
    }
    if (sCellMap[i] != MAPSEC_NONE)
    {
        *type = sCellMapType[i];
        return sCellMap[i];
    }
    *type = sCellDungeonType[i];
    return sCellDungeon[i];
}

static void Ring(int x, int y, int w, int h, int t, u16 c)
{
    FillRect(x, y, w, t, c);
    FillRect(x, y + h - t, w, t, c);
    FillRect(x, y + t, t, h - 2 * t, c);
    FillRect(x + w - t, y + t, t, h - 2 * t, c);
}

/* The art, the towns (a green dot: been there; grey: not yet), the place
 * picked lit up with a ring on its cell, and the player blinking. Covers
 * exactly the map's window. */
static void DrawMapArt(const View *v)
{
    u8 type, picked = CellPlace(v->curX, v->curY, &type);

    for (int x = 0; x < ART_W; ++x)
        memcpy(&sCanvas[(MAP_X + x) * H + (H - (MAP_Y + ART_H))], &sMapCols[x * ART_H], ART_H * sizeof(u16));
    for (int cy = 0; cy < MAP_CELLS_H; ++cy)
        for (int cx = 0; cx < MAP_CELLS_W; ++cx)
        {
            int i = cy * MAP_CELLS_W + cx, x = CELL_X(cx), y = CELL_Y(cy);
            u8 t = sCellMapType[i];

            if (picked != MAPSEC_NONE && (sCellMap[i] == picked || (sCellMap[i] == MAPSEC_NONE && sCellDungeon[i] == picked)))
                for (int px = 0; px < 8; ++px)
                    for (int py = 0; py < 8; ++py)
                        Put(x + px, y + py, Blend565(Get(x + px, y + py), C565(0xF8, 0x58, 0x30), 10));
            if (t == MT_VISITED || t == MT_NEW)
            {
                /* one dot a town, on its top-left cell */
                if ((cx > 0 && sCellMap[i - 1] == sCellMap[i]) || (cy > 0 && sCellMap[i - MAP_CELLS_W] == sCellMap[i]))
                    continue;
                FlatBox(x + 1, y + 1, 6, 6, 3, C_WHITE, 16);
                FlatBox(x + 2, y + 2, 4, 4, 2, t == MT_VISITED ? C565(0x30, 0xB8, 0x58) : C565(0x88, 0x90, 0x98), 16);
            }
        }
    if (v->curX >= 0)
    {
        int x = CELL_X(v->curX), y = CELL_Y(v->curY);

        Ring(x - 4, y - 4, 16, 16, 1, C565(0x40, 0x10, 0x08));
        Ring(x - 3, y - 3, 14, 14, 2, C_WHITE);
    }
    if (v->markerShown && v->mapX >= 0 && v->region == v->playerRegion)
    {
        /* The game centres its icon on the middle of the cell. */
        int ox = CELL_X(v->mapX) - 4, oy = CELL_Y(v->mapY) - 4;

        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                if (sPlayerIcon[y * 16 + x])
                    Put(ox + x, oy + y, sPlayerIcon[y * 16 + x]);
    }
}

/* A tag: white text on a coloured pill. Returns its width. */
static int DrawTag(int x, int y, const char *text, u16 colour)
{
    u8 buf[24];
    int w = StrWidth(&sSmall, Ascii(text, buf, sizeof(buf))) + 12;

    FlatBox(x, y, w, 15, 7, Mix(colour, C_WHITE, 1, 3), 16);
    FlatBox(x + 1, y + 1, w - 2, 13, 6, colour, 16);
    DrawLabel(&sSmall, buf, x + w / 2, y + 1, 1, C_WHITE, Mix(colour, C_BLACK, 1, 2));
    return w;
}

/* Under the map: the place picked, large, and what it is. */
static void DrawMapInfo(const View *v)
{
    u8 name[32], type, place = CellPlace(v->curX, v->curY, &type);
    int x = INFO_X, y = INFO_Y;

    Shadow(x, y, INFO_W, INFO_H, 8, 2, 6);
    FlatBox(x, y, INFO_W, INFO_H, 8, C_CARD_RIM, 16);
    SoftBox(x + 1, y + 1, INFO_W - 2, INFO_H - 2, 7, C565(0x48, 0x56, 0x6C), C565(0x36, 0x42, 0x54),
            C565(0x2C, 0x36, 0x46), C565(0x22, 0x2A, 0x36), 16);
    if (place == MAPSEC_NONE)
    {
        DrawLabel(&sNormal, Ascii("Tap a place on the map", name, sizeof(name)), x + INFO_W / 2, y + (INFO_H - 14) / 2,
                  1, C565(0x98, 0xA8, 0xC0), C565(0x22, 0x2A, 0x36));
        return;
    }
    GetMapName(name, place, 0);
    if (StrWidth(&sSmall, name) * 2 <= INFO_W - 20)
        DrawLabel(&sSmall, name, x + 10 + StrWidth(&sSmall, name), y + 4, 2, C_WHITE, C565(0x10, 0x18, 0x28));
    else
        DrawLabel(&sNormal, name, x + 10 + StrWidth(&sNormal, name) / 2, y + 9, 1, C_WHITE, C565(0x10, 0x18, 0x28));
    {
        int i = v->curY * MAP_CELLS_W + v->curX, tx = x + 10, ty = y + INFO_H - 20;
        u8 cave = sCellDungeon[i];
        bool8 here = v->region == v->playerRegion && (place == v->mapSec || cave == v->mapSec
                     || (v->curX == v->mapX && v->curY == v->mapY));

        if (here)
            tx += DrawTag(tx, ty, "YOU ARE HERE", C_FIGHT) + 6;
        else if (type == MT_VISITED)
            tx += DrawTag(tx, ty, "VISITED", C565(0x30, 0xA0, 0x50)) + 6;
        else if (type == MT_NEW)
            tx += DrawTag(tx, ty, "NOT VISITED", C_CANCEL) + 6;
        else
            tx += DrawTag(tx, ty, "ROUTE", C_RUN) + 6;
        /* a cave or building on a town or route: its name after the tag */
        if (cave != MAPSEC_NONE && cave != place)
        {
            GetMapName(name, cave, 0);
            DrawStr(&sSmall, name, tx, ty + 1, C565(0xD8, 0xE4, 0xF0), C565(0x22, 0x2A, 0x36));
        }
    }
}

static const char *const sRegionNames[] = { "KANTO", "ISLES 1-3", "ISLES 4-5", "ISLES 6-7" };

static void DrawMapButton(const View *v, u8 b)
{
    static const u16 colours[MAPB_COUNT] = { C_FIGHT, C_RUN, C_CANCEL };
    static const char *const labels[MAPB_COUNT] = { "HERE", NULL, "CLOSE" };
    u8 buf[16];
    bool8 on = b != MAPB_REGION || v->regions > 1;

    LabelButtonLevel(SIDE_X, sMapButtonY[b], SIDE_W, SIDE_H, colours[b], on, on ? v->press[b] : 0,
                Ascii(b == MAPB_REGION ? sRegionNames[v->region & 3] : labels[b], buf, sizeof(buf)));
}

static void DrawMapLegend(void)
{
    u8 buf[16];
    int x = SIDE_X, y = LEGEND_Y;

    FlatBox(x, y, SIDE_W, LEGEND_H, 8, C_BATTLE_EDGE, 9);
    FlatBox(x + 2, y + 2, SIDE_W - 4, LEGEND_H - 4, 6, C_BATTLE_EMPTY, 9);
    FlatBox(x + 9, y + 9, 8, 8, 4, C_WHITE, 16);
    FlatBox(x + 10, y + 10, 6, 6, 3, C565(0x30, 0xB8, 0x58), 16);
    DrawStr(&sSmall, Ascii("Visited", buf, sizeof(buf)), x + 22, y + 7, C_WHITE, C_WHITE_SHADOW);
    FlatBox(x + 9, y + LEGEND_H - 17, 8, 8, 4, C_WHITE, 16);
    FlatBox(x + 10, y + LEGEND_H - 16, 6, 6, 3, C565(0x88, 0x90, 0x98), 16);
    DrawStr(&sSmall, Ascii("Not yet", buf, sizeof(buf)), x + 22, y + LEGEND_H - 19, C_WHITE, C_WHITE_SHADOW);
}

static void DrawMap(const View *v)
{
    LoadMapCells(v->region);
    Shadow(MAP_X - 4, MAP_Y - 4, ART_W + 8, ART_H + 8, 6, 3, 7);
    FlatBox(MAP_X - 4, MAP_Y - 4, ART_W + 8, ART_H + 8, 6, C_CARD_RIM, 16);
    FlatBox(MAP_X - 3, MAP_Y - 3, ART_W + 6, ART_H + 6, 5, C565(0xC8, 0xD4, 0xE0), 16);
    DrawMapArt(v);
    DrawMapInfo(v);
    for (int b = 0; b < MAPB_COUNT; ++b)
        DrawMapButton(v, b);
    DrawMapLegend();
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

/*
 * The message, over the whole screen, at the size the top screen shows the
 * game's text (1.5x), with SKIP below it. The box is 26 tiles wide, a little
 * wider than the screen at 1.5x, so its two lines are cut into words (runs of
 * ink with less than MSG_WORD_GAP blank columns inside: a space is six, and
 * no two letters of a word are that far apart) and laid out again on a
 * GBA-sized page, keeping the game's line breaks where they fit. The page is
 * then drawn at 1.5x, each screen pixel averaging the 2/3 of a GBA pixel
 * square it covers, so every letter keeps the same weight rather than the
 * uneven strokes of nearest sampling. Words appear as the game prints them,
 * and the arrow at the end of a page is a word of its own.
 */
#define MSG_LINE_H 16
#define MSG_LINES (MSG_H / MSG_LINE_H)
#define MSG_WORD_GAP 6
#define MSG_SPACE 6
#define MSG_MAX_WORDS 64
#define MSG_MARGIN 10
#define SKIP_W 140
#define SKIP_H 36
#define SKIP_X ((W - SKIP_W) / 2)
#define SKIP_Y (H - MSG_MARGIN - SKIP_H)
/* The page, in GBA pixels, and its size on the screen. */
#define PAGE_W ((W - MSG_MARGIN * 2) * 2 / 3)
#define PAGE_H ((SKIP_Y - MSG_MARGIN * 2) * 2 / 3)
#define PAGE_ZOOM_W (PAGE_W * 3 / 2)
#define PAGE_ZOOM_H (PAGE_H * 3 / 2)

typedef struct {
    u8 line, x0, x1;
} MsgWord;

/* The window's pixels, one palette index a byte. */
static u8 sMsgPixels[MSG_H * MSG_STRIDE];
/* The box decoded: its width in pixels and the colour it is filled with. */
static int sMsgW = MSG_W;
static u8 sMsgBg = 1;
/* The page used, within PAGE_W x PAGE_H. */
static int sPageW = PAGE_W, sPageH = PAGE_H;
static MsgWord sMsgWords[MSG_MAX_WORDS];
/* The page laid out, with a spare column and row in the box's colour for the
 * filter's last taps. */
static u8 sPage[(PAGE_H + 1) * (PAGE_W + 1)];
/* At 1.5x, every two GBA pixels become three screen pixels: the first and
 * last are whole GBA pixels and the middle one is half of each. sTapK is the
 * first GBA pixel a screen pixel covers and sTapW how much of it (of 2). */
static u8 sTapKX[PAGE_ZOOM_W], sTapWX[PAGE_ZOOM_W];
static u8 sTapKY[PAGE_ZOOM_H], sTapWY[PAGE_ZOOM_H];
static bool8 sTapsReady;

static void BuildTaps(void)
{
    for (int o = 0; o < PAGE_ZOOM_W; ++o)
    {
        int k = (2 * o) / 3, w = (3 * k + 3) - 2 * o;

        sTapKX[o] = k;
        sTapWX[o] = w > 2 ? 2 : w;
    }
    for (int o = 0; o < PAGE_ZOOM_H; ++o)
    {
        int k = (2 * o) / 3, w = (3 * k + 3) - 2 * o;

        sTapKY[o] = k;
        sTapWY[o] = w > 2 ? 2 : w;
    }
    sTapsReady = TRUE;
}

static void DecodeMessage(const u8 *tiles, int tilesW)
{
    sMsgW = tilesW * 8;
    /* The first pixel is the box's: the text starts inside a margin. */
    sMsgBg = tiles[0] & 15;
    for (int y = 0; y < MSG_H; ++y)
    {
        u8 *row = &sMsgPixels[y * MSG_STRIDE];

        for (int tx = 0; tx < tilesW; ++tx)
        {
            const u8 *t = tiles + ((y >> 3) * tilesW + tx) * 32 + (y & 7) * 4;

            for (int i = 0; i < 4; ++i)
            {
                *row++ = t[i] & 15;
                *row++ = t[i] >> 4;
            }
        }
    }
}

/* 0 is transparent and sMsgBg the box's own colour: anything else is ink. */
static bool8 ColumnHasInk(int line, int x)
{
    const u8 *p = &sMsgPixels[line * MSG_LINE_H * MSG_STRIDE + x];

    for (int y = 0; y < MSG_LINE_H; ++y, p += MSG_STRIDE)
        if (*p != 0 && *p != sMsgBg)
            return TRUE;
    return FALSE;
}

static int FindWords(void)
{
    int n = 0;

    for (int line = 0; line < MSG_LINES; ++line)
    {
        int start = -1, last = -1;

        for (int x = 0; x < sMsgW; ++x)
        {
            if (!ColumnHasInk(line, x))
                continue;
            if (start >= 0 && x - last - 1 >= MSG_WORD_GAP && n < MSG_MAX_WORDS)
            {
                sMsgWords[n++] = (MsgWord){ line, start, last + 1 };
                start = -1;
            }
            if (start < 0)
                start = x;
            last = x;
        }
        if (start >= 0 && n < MSG_MAX_WORDS)
            sMsgWords[n++] = (MsgWord){ line, start, last + 1 };
    }
    return n;
}

static void PutWord(const MsgWord *w, int px, int py)
{
    int width = w->x1 - w->x0;

    if (px + width > sPageW)
        width = sPageW - px;
    for (int y = 0; y < MSG_LINE_H && py + y < sPageH; ++y)
        memcpy(&sPage[(py + y) * (PAGE_W + 1) + px], &sMsgPixels[(w->line * MSG_LINE_H + y) * MSG_STRIDE + w->x0], width);
}

/* Lays the words out on the page, each of the game's lines on a row of its
 * own when breaks is set; puts them there when put is set. FALSE when they
 * don't fit. */
static bool8 LayOut(int n, bool8 breaks, bool8 put)
{
    int rows = sPageH / MSG_LINE_H;
    int x = 0, row = 0;

    for (int i = 0; i < n; ++i)
    {
        int w = sMsgWords[i].x1 - sMsgWords[i].x0;

        if (x > 0 && (x + w > sPageW || (breaks && sMsgWords[i].line != sMsgWords[i - 1].line)))
        {
            x = 0;
            ++row;
        }
        if (row >= rows)
            return FALSE;
        if (put)
            PutWord(&sMsgWords[i], x, row * MSG_LINE_H);
        x += w + MSG_SPACE;
    }
    return TRUE;
}

static const u8 sSkipLabel[] = { CHAR_S, CHAR_K, CHAR_I, CHAR_P, EOS };
static const u8 sSkippingLabel[] = { CHAR_S, CHAR_K, CHAR_I, CHAR_P, CHAR_P, CHAR_I, CHAR_N, CHAR_G, CHAR_ELLIPSIS, EOS };

static void DrawSkip(bool8 skipping, bool8 down)
{
    LabelButton(SKIP_X, SKIP_Y, SKIP_W, SKIP_H, C_RUN, TRUE, skipping || down,
                skipping ? sSkippingLabel : sSkipLabel);
}

/* The text box after Black 2 and White 2's: white and rounded, a dark rim
 * with a pale line inside it, dark text with a light shadow. The page is
 * laid out again (the words of the game's window, as many to a line as fit)
 * at twice the GBA's size, pixels whole, or at 1.5x, smoothed, if it
 * doesn't fit at 2x. */
#define C_PAGE_RIM   C565(0x28, 0x34, 0x48)
#define C_PAGE_LINE  C565(0x98, 0xB4, 0xD4)
#define C_PAGE_TOP   C565(0xFF, 0xFF, 0xFF)
#define C_PAGE_FOOT  C565(0xE4, 0xEA, 0xF2)

/* The empty box last drawn and where (sBoxKey), over the backdrop: the
 * rows it covers, as the canvas has them. */
static u16 sBoxCache[W * H] __attribute__((aligned(32)));
static u32 sBoxKey = 0xFFFFFFFF;

static void DrawPage(const struct Window *win, int rx, int ry, int rw, int rh)
{
    u16 pal[16];
    int r[16], g[16], b[16], count[16];
    int n, fg = -1, shadow = -1, zoom2;

    DecodeMessage(win->tileData, win->window.width);
    /* The text's two colours: the commonest ink, then the next. */
    memset(count, 0, sizeof(count));
    for (int i = 0; i < MSG_H * sMsgW; ++i)
        ++count[sMsgPixels[(i / sMsgW) * MSG_STRIDE + i % sMsgW]];
    for (int i = 1; i < 16; ++i)
    {
        if (i == sMsgBg)
            continue;
        if (fg < 0 || count[i] > count[fg])
            shadow = fg, fg = i;
        else if (shadow < 0 || count[i] > count[shadow])
            shadow = i;
    }
    /* Of those two, the text is the one further from the box's colour; the
     * shadow, below and right of it, is often the commoner. */
    if (fg >= 0 && shadow >= 0)
    {
        const u16 *p = &gPlttBufferFaded[win->window.paletteNum * 16];
#define LUMA(c) (((c) & 31) * 3 + (((c) >> 5) & 31) * 6 + (((c) >> 10) & 31))
        int bg = LUMA(p[sMsgBg]), df = LUMA(p[fg]) - bg, ds = LUMA(p[shadow]) - bg;
#undef LUMA

        if ((ds < 0 ? -ds : ds) > (df < 0 ? -df : df))
        {
            int t = fg;

            fg = shadow;
            shadow = t;
        }
    }
    for (int i = 0; i < 16; ++i)
    {
        pal[i] = Rgb565(gPlttBufferFaded[win->window.paletteNum * 16 + i]);
        /* other inks (a coloured name, the arrow) as they are, unless too
         * pale for a white box */
        if (i == 0 || i == sMsgBg)
            pal[i] = C_PAGE_TOP;
        else if (i == fg)
            pal[i] = C_TEXT;
        else if (i == shadow)
            pal[i] = C_TEXT_SHADOW;
        else if ((pal[i] >> 11) > 26 && ((pal[i] >> 5) & 63) > 52 && (pal[i] & 31) > 26)
            pal[i] = C_TEXT;
        r[i] = pal[i] >> 11;
        g[i] = (pal[i] >> 5) & 63;
        b[i] = pal[i] & 31;
    }
    /* the box, empty, over the backdrop: drawn once, then copied (a letter
     * printed redraws the page alone) */
    {
        int y0 = ry, y1 = ry + rh + 4 > H ? H : ry + rh + 4;
        u32 key = (u32)rx | (u32)ry << 9 | (u32)rw << 17 | (u32)(rh & 0x7F) << 25;

        if (sDst == sCanvas && sBoxKey == key)
        {
            for (int x = 0; x < W; ++x)
                memcpy(&sCanvas[x * H + (H - y1)], &sBoxCache[x * H + (H - y1)], (y1 - y0) * sizeof(u16));
        }
        else
        {
            Shadow(rx, ry, rw, rh, 10, 3, 7);
            FlatBox(rx, ry, rw, rh, 10, C_PAGE_RIM, 16);
            FlatBox(rx + 2, ry + 2, rw - 4, rh - 4, 8, C_PAGE_LINE, 16);
            SoftBox(rx + 4, ry + 4, rw - 8, rh - 8, 6, C_PAGE_TOP, Mix(C_PAGE_TOP, C_PAGE_FOOT, 1, 2),
                    Mix(C_PAGE_TOP, C_PAGE_FOOT, 1, 2), C_PAGE_FOOT, 16);
            if (sDst == sCanvas)
            {
                for (int x = 0; x < W; ++x)
                    memcpy(&sBoxCache[x * H + (H - y1)], &sCanvas[x * H + (H - y1)], (y1 - y0) * sizeof(u16));
                sBoxKey = key;
            }
        }
    }
    n = FindWords();
    /* At 2x if it fits */
    sPageW = (rw - 24) / 2;
    sPageH = ((rh - 6) / 2) / MSG_LINE_H * MSG_LINE_H;
    if (sPageW > PAGE_W) sPageW = PAGE_W;
    if (sPageH > PAGE_H) sPageH = PAGE_H;
    memset(sPage, sMsgBg, sizeof(sPage));
    zoom2 = LayOut(n, TRUE, FALSE) || LayOut(n, FALSE, FALSE);
    if (zoom2)
    {
        int rows = 0, mx = rx + 12, my;

        if (!LayOut(n, TRUE, TRUE))
        {
            memset(sPage, sMsgBg, sizeof(sPage));
            LayOut(n, FALSE, TRUE);
        }
        /* the rows used, to centre them in a short box */
        for (int y = 0; y < sPageH; ++y)
            for (int x = 0; x < sPageW; ++x)
            {
                u8 c = sPage[y * (PAGE_W + 1) + x];

                if (c != 0 && c != sMsgBg)
                {
                    rows = y / MSG_LINE_H + 1;
                    break;
                }
            }
        my = rh <= 90 ? ry + (rh - rows * MSG_LINE_H * 2) / 2 : ry + 10;
        for (int y = 0; y < sPageH; ++y)
            for (int x = 0; x < sPageW; ++x)
            {
                u8 c = sPage[y * (PAGE_W + 1) + x];

                if (c != 0 && c != sMsgBg)
                    FillRect(mx + x * 2, my + y * 2, 2, 2, pal[c]);
            }
        return;
    }
    /* At 1.5x, smoothed */
    if (!sTapsReady)
        BuildTaps();
    sPageW = (rw - MSG_MARGIN * 2) * 2 / 3;
    sPageH = (rh - MSG_MARGIN * 2) * 2 / 3;
    if (sPageW > PAGE_W) sPageW = PAGE_W;
    if (sPageH > PAGE_H) sPageH = PAGE_H;
    memset(sPage, sMsgBg, sizeof(sPage));
    if (!LayOut(n, TRUE, TRUE))
    {
        memset(sPage, sMsgBg, sizeof(sPage));
        LayOut(n, FALSE, TRUE);
    }
    for (int oy = 0; oy < sPageH * 3 / 2; ++oy)
    {
        const u8 *row0 = &sPage[sTapKY[oy] * (PAGE_W + 1)];
        const u8 *row1 = row0 + (PAGE_W + 1);
        int wy0 = sTapWY[oy], wy1 = 2 - wy0;

        for (int ox = 0; ox < sPageW * 3 / 2; ++ox)
        {
            int kx = sTapKX[ox], wx0 = sTapWX[ox], wx1 = 2 - wx0;
            u8 c00 = row0[kx], c01 = row0[kx + 1], c10 = row1[kx], c11 = row1[kx + 1];
            u16 c;

            if (wx1 == 0) c01 = c00, c11 = c10;
            if (wy1 == 0) c10 = c00, c11 = c01;
            if (c00 == c01 && c00 == c10 && c00 == c11)
            {
                if (c00 == 0 || c00 == sMsgBg)
                    continue; /* the box's colour, already there */
                c = pal[c00];
            }
            else
            {
                int w00 = wx0 * wy0, w01 = wx1 * wy0, w10 = wx0 * wy1, w11 = wx1 * wy1;
                int sr = r[c00] * w00 + r[c01] * w01 + r[c10] * w10 + r[c11] * w11;
                int sg = g[c00] * w00 + g[c01] * w01 + g[c10] * w10 + g[c11] * w11;
                int sb = b[c00] * w00 + b[c01] * w01 + b[c10] * w10 + b[c11] * w11;

                c = (u16)(((sr >> 2) << 11) | ((sg >> 2) << 5) | (sb >> 2));
            }
            Put(rx + MSG_MARGIN + ox, ry + MSG_MARGIN + oy, c);
        }
    }
}

/* The whole canvas: the box's colour, a frame, the page and SKIP. */
static void DrawMessage(const View *v)
{
    const struct Window *win = MessageWindow();

    if (win == NULL)
        return;
    DrawBattleBackdrop();
    DrawPage(win, 6, 6, W - 12, SKIP_Y - 12);
    DrawSkip(v->skipping, v->skipDown);
    /* the link cable, while the Cable Club talks: left of SKIP, two lines */
    if (v->cable != CTR_CABLE_OFF)
    {
        DrawCableChip(v, 3, SKIP_Y, SKIP_X - 6, SKIP_H);
    }
}

/* In a battle: the text box at the top, over the buttons. */
static void DrawBattleMessage(void)
{
    const struct Window *win = BattleMessageWindow();
    int y1 = BATTLE_MSG_Y + BATTLE_MSG_H + 4;

    /* the backdrop under it first: the box's shadow is laid over it */
    if (!sBattleBackReady)
        BuildBattleBackdrop();
    for (int x = 0; x < W; ++x)
        memcpy(&sCanvas[x * H + (H - y1)], &sBattleBack[x * H + (H - y1)], y1 * sizeof(u16));
    if (win != NULL)
        DrawPage(win, BATTLE_MSG_X, BATTLE_MSG_Y, BATTLE_MSG_W, BATTLE_MSG_H);
    else
    {
        FlatBox(BATTLE_MSG_X, BATTLE_MSG_Y, BATTLE_MSG_W, BATTLE_MSG_H, 8, C_BATTLE_EDGE, 10);
        FlatBox(BATTLE_MSG_X + 2, BATTLE_MSG_Y + 2, BATTLE_MSG_W - 4, BATTLE_MSG_H - 4, 6, C_BATTLE_EMPTY, 10);
    }
}

static void Draw(const View *v)
{
    DrawBattleBackdrop();
    if (v->screen == SCREEN_LEARN)
    {
        DrawLearn(v);
        return;
    }
    if (v->screen == SCREEN_RELEARN)
    {
        DrawRelearn(v);
        return;
    }
    if (v->screen == SCREEN_GAMEBAG)
    {
        DrawGameBag(v);
        return;
    }
    if (v->screen == SCREEN_GAMEPARTY)
    {
        DrawGameParty(v);
        return;
    }
    if (v->screen == SCREEN_SUMMARY)
    {
        DrawSummary(v);
        return;
    }
    if (v->screen == SCREEN_ITEMLIST)
    {
        DrawItemList(v);
        return;
    }
    if (v->screen == SCREEN_KEYBOARD)
    {
        DrawKeyboard(v);
        return;
    }
    if (v->screen == SCREEN_FIELD && v->talking)
    {
        DrawMessage(v);
        return;
    }
    if (!v->inGame)
    {
        DrawIdle();
        return;
    }
    if (v->screen == SCREEN_ACTIONS || v->screen == SCREEN_MOVES)
    {
        if (v->screen == SCREEN_MOVES)
            DrawMoves(v);
        else
        {
            DrawBattleMessage();
            DrawActions(v);
        }
        return;
    }
    if (v->screen == SCREEN_DEX)
    {
        DrawDex(v);
        return;
    }
    if (v->screen == SCREEN_OPTIONS)
    {
        DrawOptions(v);
        return;
    }
    if (v->screen == SCREEN_BAG)
    {
        DrawBag(v);
        return;
    }
    if (v->screen == SCREEN_BOX)
    {
        DrawBox(v);
        return;
    }
    DrawHeader(v);
    if (v->screen == SCREEN_MAP)
    {
        DrawMap(v);
        return;
    }
    DrawCards(v);
    if (v->partyPick >= 0)
        for (int b = 0; b < PB_COUNT; ++b)
            DrawPartyButton(b, v);
    else
        for (int a = 0; a < ACT_COUNT; ++a)
            DrawButton(a, v);
    DrawShortcuts(v);
}

/* ── The top screen's battle bands ── */

/* Over and under the battle on the top screen: the opponents' names, levels,
 * types, status and HP above, the player's below with the HP in numbers and
 * the EXP, in place of the healthboxes (hidden there: gCtrHideHealthboxes).
 * Drawn here, shown by 3ds_video.c (CtrVideo_SetStageBands). */
#define BANDS_W 400
#define BAND_H 32
static u16 sBands[BANDS_W * BAND_H * 2] __attribute__((aligned(32)));
static struct CtrBattlerInfo sBandInfo[MAX_BATTLERS_COUNT];
static bool8 sBandShown[MAX_BATTLERS_COUNT];
static bool8 sBandsOn;
/* What the last redraw of the bands took, drawn and drawn and sent (the
 * frame log's). */
static float sBandDrawMs, sBandMs, sDrawMs, sBlitMs;
static uint64_t sBandTicks;

static void DrawTypeTag(int x, int y, u8 type)
{
    u16 c = type < NUMBER_OF_MON_TYPES ? sTypeColours[type] : C_CANCEL;
    int w = StrWidth(&sSmall, gTypeNames[type]) + 10;

    FlatBox(x, y, w, 13, 6, Mix(c, C_BLACK, 1, 3), 16);
    SoftBox(x + 1, y + 1, w - 2, 11, 5, Mix(c, C_WHITE, 1, 4), c, c, Mix(c, C_BLACK, 1, 5), 16);
    DrawLabel(&sSmall, gTypeNames[type], x + w / 2, y, 1, C_WHITE, Mix(c, C_BLACK, 1, 2));
}

static int TypeTagWidth(u8 type)
{
    return StrWidth(&sSmall, gTypeNames[type]) + 10;
}

static void DrawPlate(int x, int y, int w, const struct CtrBattlerInfo *b)
{
    u8 buf[24];
    int nx = x + 8, right = x + w - 8;
    u16 tagColour;
    MonView m;

    CardFace(x, y + 2, w, BAND_H - 5, C565(0xFF, 0xFF, 0xFF), C565(0xC8, 0xD4, 0xE0));
    /* Row 1: (caught) name, gender, level; the types and the status on the right */
    if (b->caught)
    {
        FlatBox(nx, y + 6, 9, 9, 5, C_BALL_RED, 16);
        FillRect(nx, y + 10, 9, 1, C565(0x30, 0x30, 0x38));
        FlatBox(nx, y + 11, 9, 4, 2, C_WHITE, 16);
        FlatBox(nx + 3, y + 9, 3, 3, 1, C_WHITE, 16);
        nx += 12;
    }
    nx = DrawStr(&sNormal, b->name, nx, y + 4, C_TEXT, C_TEXT_SHADOW);
    if (b->gender == MON_MALE || b->gender == MON_FEMALE)
    {
        buf[0] = b->gender == MON_MALE ? CHAR_MALE : CHAR_FEMALE;
        buf[1] = EOS;
        nx = DrawStr(&sNormal, buf, nx + 1, y + 4, b->gender == MON_MALE ? C565(0x40, 0x80, 0xF0) : C565(0xF0, 0x58, 0x60),
                     C_TEXT_SHADOW);
    }
    nx = DrawStr(&sSmall, Ascii("Lv", buf, sizeof(buf)), nx + 6, y + 5, C_TEXT, C_TEXT_SHADOW);
    DrawStr(&sSmall, Number(b->level, EOS, buf), nx, y + 5, C_TEXT, C_TEXT_SHADOW);
    if (b->type2 != b->type1 && b->type2 < NUMBER_OF_MON_TYPES)
    {
        right -= TypeTagWidth(b->type2);
        DrawTypeTag(right, y + 5, b->type2);
        right -= 3;
    }
    if (b->type1 < NUMBER_OF_MON_TYPES)
    {
        right -= TypeTagWidth(b->type1);
        DrawTypeTag(right, y + 5, b->type1);
        right -= 4;
    }
    memset(&m, 0, sizeof(m));
    m.hp = b->hp;
    m.status = b->status;
    if (b->hp != 0 && StatusTag(&m, &tagColour))
    {
        right -= 26;
        FlatBox(right, y + 5, 25, 13, 5, tagColour, 16);
        DrawLabel(&sSmall, Ascii(StatusTag(&m, &tagColour), buf, sizeof(buf)), right + 12, y + 5, 1, C_WHITE,
                  Mix(tagColour, C_BLACK, 1, 2));
    }
    /* Row 2: the HP bar, the HP in numbers (the player's) or in percent */
    {
        int barX = x + 30, barW, by = y + 19;
        const u8 *t;

        if (b->opponent)
        {
            u32 pct = b->maxHP ? (b->hp * 100 + b->maxHP - 1) / b->maxHP : 0;
            int n;

            t = Number(pct, EOS, buf);
            n = 0;
            while (buf[n] != EOS) ++n;
            buf[n++] = 0x5B; /* '%' */
            buf[n] = EOS;
        }
        else
        {
            u8 num[12];
            int n = 0;

            t = Number(b->hp, EOS, num);
            while (*t != EOS) buf[n++] = *t++;
            buf[n++] = CHAR_SLASH;
            t = Number(b->maxHP, EOS, num);
            while (*t != EOS) buf[n++] = *t++;
            buf[n] = EOS;
        }
        barW = x + w - 10 - StrWidth(&sSmall, buf) - 6 - barX;
        FlatBox(x + 8, by - 1, 20, 9, 4, C565(0xE8, 0xA0, 0x30), 16);
        DrawLabel(&sSmall, Ascii("HP", buf + 16, 8), x + 18, by - 4, 1, C_WHITE, C565(0x80, 0x48, 0x10));
        FlatBox(barX, by, barW, 7, 3, C_HP_BACK, 16);
        if (b->maxHP && b->hp > 0)
        {
            int fill = (barW - 2) * b->hp / b->maxHP;
            u16 colour = b->hp * 2 > b->maxHP ? C_HP_GREEN : b->hp * 5 > b->maxHP ? C_HP_YELLOW : C_HP_RED;

            if (fill < 2) fill = 2;
            FlatBox(barX + 1, by + 1, fill, 5, 2, colour, 16);
            FillRect(barX + 2, by + 2, fill - 2, 1, Mix(colour, C_WHITE, 1, 2));
        }
        DrawStrRight(&sSmall, buf, x + w - 9, by - 4, C_TEXT, C_TEXT_SHADOW);
    }
    /* The EXP, a thin blue line along the plate's foot */
    if (b->exp >= 0 && b->expMax > 0)
    {
        int ew = w - 16, fill = ew * (b->exp > b->expMax ? b->expMax : b->exp) / b->expMax;

        FillRect(x + 8, y + BAND_H - 6, ew, 2, C565(0x50, 0x58, 0x68));
        FillRect(x + 8, y + BAND_H - 6, fill, 2, C565(0x40, 0xC8, 0xF8));
    }
}

static void DrawBand(int y, bool8 opponents)
{
    u8 left = GetBattlerAtPosition(opponents ? B_POSITION_OPPONENT_RIGHT : B_POSITION_PLAYER_LEFT);
    u8 rightB = GetBattlerAtPosition(opponents ? B_POSITION_OPPONENT_LEFT : B_POSITION_PLAYER_RIGHT);
    bool8 doubles = (gBattleTypeFlags & BATTLE_TYPE_DOUBLE) != 0;

    /* the band: a dark shaded bar, a light line on the battle's side */
    SoftBox(0, y, BANDS_W, BAND_H, 0, C565(0x40, 0x4C, 0x60), C565(0x30, 0x3A, 0x4C), C565(0x24, 0x2C, 0x3A),
            C565(0x18, 0x1E, 0x28), 16);
    FillRect(0, opponents ? y + BAND_H - 1 : y, BANDS_W, 1, C565(0x68, 0x80, 0x98));
    if (!doubles)
    {
        u8 b = opponents ? rightB : left;

        if (b < MAX_BATTLERS_COUNT && sBandShown[b])
            DrawPlate(6, y, BANDS_W - 12, &sBandInfo[b]);
        return;
    }
    if (left < MAX_BATTLERS_COUNT && sBandShown[left])
        DrawPlate(4, y, BANDS_W / 2 - 6, &sBandInfo[left]);
    if (rightB < MAX_BATTLERS_COUNT && sBandShown[rightB])
        DrawPlate(BANDS_W / 2 + 2, y, BANDS_W / 2 - 6, &sBandInfo[rightB]);
}

/* Each frame in a battle: the battlers' info, drawn and sent again when it
 * changed. Off outside one. */
static void UpdateBands(bool8 battle)
{
    struct CtrBattlerInfo info[MAX_BATTLERS_COUNT];
    bool8 shown[MAX_BATTLERS_COUNT];

    gCtrHideHealthboxes = battle;
    if (!battle)
    {
        if (sBandsOn)
            CtrVideo_SetStageBands(NULL, 0, 0);
        sBandsOn = FALSE;
        return;
    }
    memset(info, 0, sizeof(info));
    for (int b = 0; b < MAX_BATTLERS_COUNT; ++b)
        shown[b] = CtrBattle_Info(b, &info[b]);
    if (sBandsOn && memcmp(shown, sBandShown, sizeof(shown)) == 0 && memcmp(info, sBandInfo, sizeof(info)) == 0)
        return;
    memcpy(sBandShown, shown, sizeof(shown));
    memcpy(sBandInfo, info, sizeof(info));
    sBandTicks = CtrPlatform_Ticks();
    Target(sBands, BANDS_W, BAND_H * 2);
    DrawBand(0, TRUE);
    DrawBand(BAND_H, FALSE);
    Target(sCanvas, W, H);
    sBandDrawMs = CtrPlatform_TickMs(CtrPlatform_Ticks() - sBandTicks);
    CtrVideo_SetStageBands(sBands, BANDS_W, BAND_H);
    sBandMs = CtrPlatform_TickMs(CtrPlatform_Ticks() - sBandTicks);
    sBandsOn = TRUE;
}

#include "3ds_frlg_dex.inc"
#include "3ds_frlg_options.inc"
#include "3ds_frlg_card.inc"
#include "3ds_frlg_entrance.inc"
#include "3ds_frlg_jukebox.inc"
#include "3ds_frlg_motion.inc"
#include "3ds_frlg_party.inc"
#include "3ds_frlg_bag.inc"
#include "3ds_frlg_box.inc"
#include "3ds_frlg_learn.inc"
#include "3ds_frlg_relearn.inc"
#include "3ds_frlg_gamebag.inc"
#include "3ds_frlg_gameparty.inc"
#include "3ds_frlg_summary.inc"
#include "3ds_frlg_itemlist.inc"
#include "3ds_frlg_shortcuts.inc"
#include "3ds_frlg_route.inc"

/* ── Touch ─────────────────────────────────────────────────────────────── */

static void OpenMap(void)
{
    sShowMap = TRUE;
    sMapFresh = TRUE;
}

static void Request(u8 action)
{
    sRequest = action;
    sRequestFrames = REQUEST_FRAMES;
}

static void BattleTap(u8 tap)
{
    sBattleTap = tap;
    sBattleTapFrames = REQUEST_FRAMES;
}

/* A tap is acted on when the finger is lifted, where it went down. */
static void Released(const View *v, int x, int y)
{
    u8 hit;

    switch (v->screen)
    {
    case SCREEN_FIELD:
        if (v->talking)
        {
            if (Inside(x, y, SKIP_X, SKIP_Y, SKIP_W, SKIP_H))
                sSkipping = TRUE;
            /* Anywhere else on the screen: it is all the message. */
            else if (CtrText_IsPrinting(0))
                CtrText_SkipPage(0);
            else if (CanPressA())
                sPressA = TRUE;
            break;
        }
        if (PartyExtraReleased(v, x, y) || PartyReleased(v, x, y))
            break;
        hit = ShortcutAt(x, y);
        if (hit != NO_ACTION)
        {
            if (v->enabled && v->shortcut[hit] != ITEM_NONE)
                Request(SHORTCUT_REQUEST + hit);
            break;
        }
        hit = ButtonAt(x, y);
        if (hit == ACT_POKEMON && ((v->enabled >> hit) & 1))
            OpenMap();
        else if (hit == ACT_POKEDEX && ((v->enabled >> hit) & 1))
            OpenDex();
        else if (hit == ACT_OPTION && ((v->enabled >> hit) & 1))
            OpenOptions();
        else if (hit == ACT_BAG && ((v->enabled >> hit) & 1))
            OpenBag();
        else if (hit != NO_ACTION && ((v->enabled >> hit) & 1))
            Request(hit);
        else if (HeaderAt(x, y))
            OpenMap();
        break;
    case SCREEN_KEYBOARD:
        KeyboardTap(v, x, y);
        break;
    case SCREEN_MAP:
        hit = MapButtonAt(x, y);
        if (hit == MAPB_CLOSE || HeaderAt(x, y))
            sShowMap = FALSE;
        else if (hit == MAPB_HERE)
        {
            sMapRegion = v->playerRegion;
            sCurX = v->mapX;
            sCurY = v->mapY;
        }
        else if (hit == MAPB_REGION && v->regions > 1)
        {
            sMapRegion = (sMapRegion + 1) % v->regions;
            if (sMapRegion == v->playerRegion)
                sCurX = v->mapX, sCurY = v->mapY;
            else
                sCurX = sCurY = -1;
        }
        break;
    case SCREEN_ACTIONS:
        hit = ActionAt(x, y);
        if (hit != NO_ACTION && v->battleWaiting)
            BattleTap(hit);
        /* The text: finishes the page, then goes on (A), as in the field;
         * not while a menu or YES/NO waits, where A would choose. */
        else if (!v->battleWaiting && Inside(x, y, BATTLE_MSG_X, BATTLE_MSG_Y, BATTLE_MSG_W, BATTLE_MSG_H))
        {
            const struct Window *win = BattleMessageWindow();

            if (win != NULL && CtrText_IsPrinting(win - gWindows))
                CtrText_SkipPage(win - gWindows);
            else if (win != NULL && !BattleYesNoUp())
                sPressA = TRUE;
        }
        break;
    case SCREEN_MOVES:
        hit = MoveAt(x, y);
        if (hit == BATTLE_BACK || (hit != NO_ACTION && hit < v->moveCount))
            BattleTap(hit);
        break;
    }
}

static void HandleTouch(View *v)
{
    const CtrInput *input = CtrInput_Get();

    if (sWasTalking && !v->talking)
        sTalkEndFrame = sFrame;
    sWasTalking = v->talking;
    if (v->screen == SCREEN_DEX)
    {
        sTouching = FALSE;
        DexTouch(v, input);
        return;
    }
    if (v->screen == SCREEN_BAG)
    {
        sTouching = FALSE;
        BagTouch(v, input);
        return;
    }
    if (v->screen == SCREEN_BOX)
    {
        sTouching = FALSE;
        BoxTouch(v, input);
        return;
    }
    if (v->screen == SCREEN_LEARN || v->screen == SCREEN_RELEARN || v->screen == SCREEN_GAMEBAG || v->screen == SCREEN_GAMEPARTY || v->screen == SCREEN_SUMMARY || v->screen == SCREEN_ITEMLIST) /* their Read has had it */
    {
        sTouching = FALSE;
        return;
    }
    if (v->screen == SCREEN_OPTIONS)
    {
        sTouching = FALSE;
        OptTouch(v, input);
        return;
    }
    if (input->touchActive)
    {
        if (!sTouching)
        {
            sTouchForMessage = v->talking || sFrame - sTalkEndFrame < TALK_GRACE_FRAMES;
            sTouchStartX = input->touchX;
            sTouchStartY = input->touchY;
            sCardDragging = FALSE;
        }
        sTouching = TRUE;
        sTouchX = input->touchX;
        sTouchY = input->touchY;
    }
    else if (sTouching)
    {
        sTouching = FALSE;
        if (v->talking || !sTouchForMessage)
            Released(v, sTouchX, sTouchY);
    }
    if (sTouching)
    {
        switch (v->screen)
        {
        case SCREEN_FIELD:
            if (v->talking)
                v->skipDown = Inside(sTouchX, sTouchY, SKIP_X, SKIP_Y, SKIP_W, SKIP_H);
            if (v->talking || sTouchForMessage)
                break;
            v->pressed = ButtonAt(sTouchX, sTouchY);
            v->shortcutDown = v->partyPick >= 0 ? PartyExtraAt(sTouchX, sTouchY) : ShortcutAt(sTouchX, sTouchY);
            PartyTouching(v, sTouchX, sTouchY);
            break;
        case SCREEN_MAP:
            /* The finger picks the cell under it, and drags the pick along. */
            if (MapCellAt(sTouchX, sTouchY, &sCurX, &sCurY))
            {
                v->curX = sCurX;
                v->curY = sCurY;
            }
            v->mapPressed = MapButtonAt(sTouchX, sTouchY);
            break;
        case SCREEN_KEYBOARD:
            v->keyDown = KeyAt(sTouchX, sTouchY);
            break;
        case SCREEN_ACTIONS:
            v->battlePressed = ActionAt(sTouchX, sTouchY);
            break;
        case SCREEN_MOVES:
            v->battlePressed = MoveAt(sTouchX, sTouchY);
            break;
        }
    }
    if (sRequest >= SHORTCUT_REQUEST && sRequest < SHORTCUT_REQUEST + SHORTCUTS)
        v->shortcutDown = sRequest - SHORTCUT_REQUEST; /* lit until the field takes it */
    else if (sRequest == REQUEST_BOXES)
        v->shortcutDown = PX_BOXES;
    else if (sRequest >= REQUEST_RELEARN && sRequest < REQUEST_RELEARN + PARTY_SIZE)
        v->shortcutDown = PX_RELEARN;
    if (sRequest == ACT_POKEMON)
        v->cardsPressed = v->screen == SCREEN_FIELD; /* the cards asked for the party */
    else if (sRequest < ACT_COUNT)
    {
        v->pressed = sRequest;
        /* Hold it lit until the field takes it. */
        v->enabled |= 1 << sRequest;
    }
    if (sBattleTap != NO_ACTION)
        v->battlePressed = sBattleTap;
}

/* ── Entry points ──────────────────────────────────────────────────────── */

u16 CtrBottom_ExtraKeys(void)
{
    u16 keys = sPressKeys | (sPressA ? A_BUTTON : 0);

    sPressA = FALSE;
    sPressKeys = 0;
    sPressKeys = 0;
    return keys;
}

unsigned char CtrBottom_TakeBattleTap(void)
{
    u8 tap = sBattleTap;

    sBattleTap = NO_ACTION;
    return tap;
}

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

/* The rectangles each part owns (see Restore). */
#define CARD_RECT(i) CARD_X(i), CARD_Y(i), CARD_W + 1, CARD_H + 2
#define BUTTON_RECT(a) BUTTON_X(a), BUTTON_Y(a), BUTTON_W + 1, BUTTON_H + 3
#define ACTION_RECT(i) sActionRects[i].x - 4, sActionRects[i].y - 4, sActionRects[i].w + 9, sActionRects[i].h + 8
#define MOVE_RECT(i) MOVE_X(i) - 4, MOVE_Y(i) - 4, MOVE_W + 8, MOVE_H + 8
#define BACK_RECT BACK_X - 4, BACK_Y - 4, BACK_W + 8, BACK_H + 8
#define MAPB_RECT(b) SIDE_X, sMapButtonY[b], SIDE_W + 1, SIDE_H + 3

static u8 MoveLook(const View *v, int i)
{
    bool8 down = v->battlePressed == i;

    return down | (i == v->moveCursor && !down) << 1 | v->press[i] << 2;
}

/* Redraws only the parts of the screen whose look has changed since it was
 * last drawn, and sends them; FALSE when it takes a full redraw (another
 * screen, the message, something no part covers). */
static bool8 RedrawParts(void)
{
    const View *a = &sShown, *b = &sView;
    View same = sView;

    /* the buttons' presses: compared by each screen's own parts */
    memcpy(same.press, a->press, sizeof(same.press));
    if (sDirty || a->screen != b->screen || a->talking || b->talking || !a->inGame || !b->inGame)
        return FALSE;
    DirtyReset();
    switch (b->screen)
    {
    case SCREEN_FIELD:
        same.mapSec = a->mapSec;
        same.hours = a->hours;
        same.minutes = a->minutes;
        same.money = a->money;
        memcpy(same.playerName, a->playerName, sizeof(same.playerName));
        memcpy(same.party, a->party, sizeof(same.party));
        same.enabled = a->enabled;
        same.partyOn = a->partyOn;
        same.pressed = a->pressed;
        same.cardsPressed = a->cardsPressed;
        same.iconFrame = a->iconFrame;
        same.partyPick = a->partyPick;
        same.partySwap = a->partySwap;
        same.partyOver = a->partyOver;
        same.dragFrom = a->dragFrom;
        same.cardDown = a->cardDown;
        same.partyPressed = a->partyPressed;
        memcpy(same.cardLook, a->cardLook, sizeof(same.cardLook));
        memcpy(same.cardLevel, a->cardLevel, sizeof(same.cardLevel));
        same.glideT = a->glideT;
        same.dragDX = a->dragDX;
        same.dragDY = a->dragDY;
        if (memcmp(&same, a, sizeof(same)) != 0 || (a->partyPick >= 0) != (b->partyPick >= 0))
            return FALSE;
        if (a->mapSec != b->mapSec || a->hours != b->hours || a->minutes != b->minutes || a->money != b->money)
        {
            Restore(0, 0, W, HEADER_H + 2);
            DrawHeader(b);
        }
        if (a->glideT != b->glideT || a->dragFrom >= 0 || b->dragFrom >= 0 || b->glideT < GLIDE_FRAMES)
        {
            /* a swap gliding: all the cards, the moving ones on top */
            Restore(0, CARD_Y(0) - 4, W, CARDS_BOTTOM - CARD_Y(0) + 8);
            DrawCards(b);
        }
        else for (int i = 0; i < PARTY_SIZE; ++i)
        {
            if (memcmp(&a->party[i], &b->party[i], sizeof(MonView)) != 0
                || a->cardLook[i] != b->cardLook[i] || a->cardLevel[i] != b->cardLevel[i])
            {
                Restore(CARD_RECT(i));
                DrawCard(i, &b->party[i], b->iconFrame, b->cardLook[i], b->cardLevel[i]);
            }
            else if (a->iconFrame != b->iconFrame && b->party[i].species != SPECIES_NONE)
            {
                DrawCardIcon(i, &b->party[i], b->iconFrame);
                Dirty(CARD_X(i) + 3, CARD_Y(i) + 2, ICON_UNDER, ICON_UNDER);
            }
        }
        if (b->partyPick >= 0)
        {
            for (int pb = 0; pb < PB_COUNT; ++pb)
                if (a->press[pb] != b->press[pb] || (pb == PB_SWITCH && a->partySwap != b->partySwap))
                {
                    Restore(BUTTON_RECT(pb));
                    DrawPartyButton(pb, b);
                }
            break;
        }
        for (int act = 0; act < ACT_COUNT; ++act)
        {
            bool8 onA = (a->enabled >> act) & 1, onB = (b->enabled >> act) & 1;

            if (onA != onB || (onA && a->press[act] != b->press[act])
             || (act == ACT_PLAYER && memcmp(a->playerName, b->playerName, sizeof(a->playerName)) != 0))
            {
                Restore(BUTTON_RECT(act));
                DrawButton(act, b);
            }
        }
        break;
    case SCREEN_ACTIONS:
        same.messageHash = a->messageHash;
        same.iconFrame = a->iconFrame;
        same.battleWaiting = a->battleWaiting;
        same.battlePressed = a->battlePressed;
        same.actionCursor = a->actionCursor;
        if (memcmp(&same, a, sizeof(same)) != 0)
            return FALSE;
        if (a->messageHash != b->messageHash)
        {
            DrawBattleMessage();
            Dirty(0, 0, W, BATTLE_MSG_Y + BATTLE_MSG_H + 4);
        }
        for (int i = 0; i < 4; ++i)
            if (ActionLook(a, i) != ActionLook(b, i))
            {
                Restore(ACTION_RECT(i));
                DrawAction(b, i);
            }
        break;
    case SCREEN_MOVES:
        same.battleWaiting = a->battleWaiting;
        same.battlePressed = a->battlePressed;
        same.moveCursor = a->moveCursor;
        if (memcmp(&same, a, sizeof(same)) != 0)
            return FALSE;
        for (int i = 0; i < MAX_MON_MOVES; ++i)
            if (i < b->moveCount && MoveLook(a, i) != MoveLook(b, i))
            {
                Restore(MOVE_RECT(i));
                DrawMove(b, i);
            }
        if (MoveLook(a, BATTLE_BACK) != MoveLook(b, BATTLE_BACK))
        {
            Restore(BACK_RECT);
            DrawBack(b);
        }
        break;
    case SCREEN_DEX:
        if (!RedrawDex(a, b))
            return FALSE;
        break;
    case SCREEN_BAG:
        if (!RedrawBag(a, b))
            return FALSE;
        break;
    case SCREEN_BOX:
        if (!RedrawBox(a, b))
            return FALSE;
        break;
    case SCREEN_RELEARN:
        if (!RedrawRelearn(a, b))
            return FALSE;
        break;
    case SCREEN_GAMEBAG:
        if (!RedrawGameBag(a, b))
            return FALSE;
        break;
    case SCREEN_GAMEPARTY:
        if (!RedrawGameParty(a, b))
            return FALSE;
        break;
    case SCREEN_SUMMARY:
        if (!RedrawSummary(a, b))
            return FALSE;
        break;
    case SCREEN_ITEMLIST:
        if (!RedrawItemList(a, b))
            return FALSE;
        break;
    case SCREEN_OPTIONS:
        return FALSE;
    case SCREEN_MAP:
        same.curX = a->curX;
        same.curY = a->curY;
        same.mapX = a->mapX;
        same.mapY = a->mapY;
        same.markerShown = a->markerShown;
        same.mapPressed = a->mapPressed;
        if (memcmp(&same, a, sizeof(same)) != 0)
            return FALSE;
        if (a->curX != b->curX || a->curY != b->curY || a->mapX != b->mapX || a->mapY != b->mapY
         || a->markerShown != b->markerShown)
        {
            DrawMapArt(b);
            Dirty(MAP_X, MAP_Y, ART_W, ART_H);
        }
        if (a->curX != b->curX || a->curY != b->curY || a->mapX != b->mapX || a->mapY != b->mapY)
        {
            Restore(INFO_X, INFO_Y, INFO_W + 1, INFO_H + 2);
            DrawMapInfo(b);
        }
        for (int m = 0; m < MAPB_COUNT; ++m)
            if (a->press[m] != b->press[m])
            {
                Restore(MAPB_RECT(m));
                DrawMapButton(b, m);
            }
        break;
    default:
        return FALSE;
    }
    sShown = sView;
    SendDirty();
    return TRUE;
}

static void FrameBody(void);
static void CardFrame(void);

/* Each frame, timed: a frame that takes the panel long (a redraw at a
 * letter, a battle menu) is logged, the slowest so far and any over 8 ms,
 * with what it showed. */
void CtrBottom_Frame(void)
{
    static float peak;
    uint64_t start = CtrPlatform_Ticks();
    float ms;

    sBandMs = sBandDrawMs = sDrawMs = sBlitMs = 0;
    PresentPending();
    FrameBody();
    TransitionFrame();
    CardFrame();
    ms = CtrPlatform_TickMs(CtrPlatform_Ticks() - start);
    if (ms > peak + 0.25f || ms > 8.0f)
    {
        if (ms > peak)
            peak = ms;
        CtrLog_Write(CTR_LOG_VIDEO, "bottom: frame %.2f ms (peak %.2f) screen %u talking %u bands %.2f (drawn %.2f) "
                     "redraw %.2f sent %.2f", ms, peak, sView.screen, sView.talking, sBandMs, sBandDrawMs, sDrawMs, sBlitMs);
    }
}

static void FrameBody(void)
{
    ++sFrame;
    if (sRequest != NO_ACTION && --sRequestFrames == 0)
        sRequest = NO_ACTION;
    if (sBattleTap != NO_ACTION && --sBattleTapFrames == 0)
        sBattleTap = NO_ACTION;
    {
        bool8 only = CtrMessage_OnlyOnBottom();

        /* A battle's intro doesn't run the scheduled copies: its box goes
         * from the top screen at once. */
        if (only != sOnlyOnBottom && BattleScene())
            CopyBgTilemapBufferToVram(0);
        else if (only != sOnlyOnBottom && TalkingPlace())
            ScheduleBgCopyTilemapToVram(0);
        sOnlyOnBottom = only;
    }
    /* The battle's top screen ends where its text box began: the art under
     * it is cut off (the player's Pokémon, its platform). */
    CtrVideo_SetStageBottom(BattleScene() ? BATTLE_STAGE_ROWS : 160);
    UpdateBands(BattleScene());
    RunSkip();
    ReadView(&sView);
    sView.skipping = sSkipping;
    HandleTouch(&sView);
    Animate(&sView);
    if (!sDirty && memcmp(&sView, &sShown, sizeof(sView)) == 0)
        return;
    /* Only the message has changed (a letter printed, the arrow moved): it
     * alone is redrawn, without the rest of the panel. */
    if (!sDirty && sView.talking && sShown.talking && sView.screen == sShown.screen)
    {
        View same = sView;

        same.messageHash = sShown.messageHash;
        if (memcmp(&same, &sShown, sizeof(same)) == 0)
        {
            sShown = sView;
            DrawMessage(&sView);
            if (!Transitioning())
                Present(sCanvas, 0, 0, W, H);
            return;
        }
    }
    /* Only some parts have changed (a button pressed, an icon's frame, the
     * text in a battle, the pick on the map): they alone are redrawn. */
    {
        uint64_t t0 = CtrPlatform_Ticks();

        if (RedrawParts())
        {
            sDrawMs = CtrPlatform_TickMs(CtrPlatform_Ticks() - t0);
            return;
        }
    }
    if (!sDirty)
        TransitionStart(&sShown, &sView);
    sShown = sView;
    sDirty = FALSE;
    {
        uint64_t t0 = CtrPlatform_Ticks(), copy, flush;

        Draw(&sView);
        sDrawMs = CtrPlatform_TickMs(CtrPlatform_Ticks() - t0);
        if (!Transitioning())
            Present(sCanvas, 0, 0, W, H);
        CtrBottom_LastBlitTicks(&copy, &flush);
        sBlitMs = CtrPlatform_TickMs(copy + flush);
    }
}

void CtrBottom_SoftReset(void)
{
    sInGame = FALSE;
    sRequest = NO_ACTION;
    sBattleTap = NO_ACTION;
    sShowMap = FALSE;
    sShowDex = FALSE;
    sShowOptions = FALSE;
    sShowBag = FALSE;
    sShowBox = FALSE;
    sBoxFromPc = FALSE;
    sLearnShown = FALSE;
    sRelearnShown = sRelearnHold = FALSE;
    sGbShown = sGbHold = FALSE;
    sGpShown = sGpHold = FALSE;
    sIlShown = FALSE;
    sSumShown = FALSE;
    sPartyPick = -1;
    sPartySwap = FALSE;
    sPartyShown = FALSE;
    sDexHoldKeys = FALSE;
    sPressA = FALSE;
    sSkipping = sSkipPressed = FALSE;
    sMapX = sMapY = -1;
    sMapArtRegion = 0xFF;
    sPlayerIconReady = FALSE;
    sTouching = FALSE;
    sCardDragging = FALSE;
    sCardDragged = -1;
    sGlideT = GLIDE_FRAMES;
    sTransT = TRANS_FRAMES;
    sMoneyReady = FALSE;
    sPresentSrc = NULL;
    memset(sMonKey, 0, sizeof(sMonKey));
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
