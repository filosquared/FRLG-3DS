/*
 * The top screen's cards (included by 3ds_frlg_bottom.c, which owns the
 * fonts and the shapes used here; drawn into a canvas of their own and shown
 * by 3ds_dex_top.c, CtrTopCard_Show, in place of the game's picture).
 *
 * The naming screen: while a name is typed on the bottom screen's keyboard,
 * the top shows who is being named - the Pokémon, the player or the rival
 * large on the left, a box for a PC box - and the name in big letters as it
 * is typed, a slot under it for each letter it can have.
 *
 * The catch: once the ball has clicked shut (battle_anim_special.c,
 * CtrCatch_Caught), "Gotcha!" and the Pokémon drop in over the battle, on
 * rays of light with stars twinkling over them, through the fanfare and
 * until the message under it is moved on.
 *
 * The party: the Pokémon picked on the bottom screen (3ds_frlg_party.inc).
 * The bag: the item picked in the touch bag (3ds_frlg_bag.inc).
 * The map: the wild Pokémon of the place picked (3ds_frlg_route.inc).
 * A battle's entrance: the VS screen (3ds_frlg_entrance.inc).
 */

#define TOPCARD_W CTR_TOP_CARD_W
#define TOPCARD_H CTR_TOP_CARD_H
/* The catch's card stays at least GOTCHA_MIN frames, then until A, B or a
 * touch moves the message on, GOTCHA_MAX at most. */
#define GOTCHA_MIN 150
#define GOTCHA_MAX 1200

enum { CARD_NONE, CARD_NAMING, CARD_GOTCHA, CARD_PARTY, CARD_BAG, CARD_ENTRANCE, CARD_ROUTE, CARD_BOX, CARD_LEARN, CARD_RELEARN, CARD_GAMEBAG, CARD_GAMEPARTY, CARD_ITEMLIST };

static bool8 PartyCardFrame(void); /* 3ds_frlg_party.inc */
static bool8 BagCardFrame(void);   /* 3ds_frlg_bag.inc */
static bool8 BoxCardFrame(void);   /* 3ds_frlg_box.inc */
static bool8 LearnCardFrame(void); /* 3ds_frlg_learn.inc */
static bool8 RelearnCardFrame(void); /* 3ds_frlg_relearn.inc */
static bool8 GameBagCardFrame(void); /* 3ds_frlg_gamebag.inc */
static bool8 GamePartyCardFrame(void); /* 3ds_frlg_gameparty.inc */
static bool8 ItemListCardFrame(void); /* 3ds_frlg_itemlist.inc */
static bool8 RouteCardFrame(void); /* 3ds_frlg_route.inc */
static bool8 EntranceFrame(void);  /* 3ds_frlg_entrance.inc */

static u16 sCardCanvas[TOPCARD_W * TOPCARD_H] __attribute__((aligned(32)));
static u16 sCardPic[CTR_DEX_TOP_DIM * CTR_DEX_TOP_DIM];
static u8 sCardKind;
static u32 sCardHash;
static u16 sGotchaFrames, sGotchaSpecies;
static bool8 sGotchaShiny, sGotchaNew;

/* 3ds_frlg_dex_top.c */
unsigned CtrFrlg_DecodePic(const void *lzTiles, const void *lzPal, u16 *out, unsigned frames);

void CtrCatch_Caught(u16 species, bool8 shiny)
{
    sGotchaSpecies = species;
    sGotchaShiny = shiny;
    sGotchaFrames = 1;
    sGotchaNew = TRUE;
}

/* ── Shapes for the cards ── */

/* A disc, its edge smoothed over a pixel, laid over at alpha 0..16. */
static void CardDisc(int cx, int cy, int rx, int ry, u16 colour, int alpha)
{
    /* Inside when x^2 ry^2 + y^2 rx^2 <= rx^2 ry^2; how far inside, in
     * pixels, near enough (R - d) / (2 rx ry max(rx, ry)). */
    s32 R = (s32)rx * rx * ry * ry, edge = 2 * rx * ry * (rx > ry ? rx : ry);

    for (int y = -ry - 1; y <= ry + 1; ++y)
        for (int x = -rx - 1; x <= rx + 1; ++x)
        {
            s32 d = (s32)x * x * ry * ry + (s32)y * y * rx * rx;
            int cov = 8 + (int)(16 * (R - d) / edge);

            if (cov <= 0)
                continue;
            if (cov > 16)
                cov = 16;
            cov = cov * alpha >> 4;
            if (cov > 0 && (unsigned)(cx + x) < (unsigned)sDstW && (unsigned)(cy + y) < (unsigned)sDstH)
                Put(cx + x, cy + y, cov >= 16 ? colour : Blend565(Get(cx + x, cy + y), colour, cov));
        }
}

/* A decoded 64x64 picture (RGBA5551) at `scale`, its top left at (x, y). */
static void CardPicture(const u16 *pic, int x, int y, int scale)
{
    for (int py = 0; py < CTR_DEX_TOP_DIM; ++py)
        for (int px = 0; px < CTR_DEX_TOP_DIM; ++px)
        {
            u16 c = pic[py * CTR_DEX_TOP_DIM + px];
            u16 g5 = (c >> 6) & 31;

            if (!(c & 1))
                continue;
            FillRect(x + px * scale, y + py * scale, scale, scale,
                     (u16)((((c >> 11) & 31) << 11) | (((g5 << 1) | (g5 >> 4)) << 5) | ((c >> 1) & 31)));
        }
}

/* The picture's lowest row with anything in it: where its feet are. */
static int CardPictureBottom(const u16 *pic)
{
    for (int py = CTR_DEX_TOP_DIM - 1; py >= 0; --py)
        for (int px = 0; px < CTR_DEX_TOP_DIM; ++px)
            if (pic[py * CTR_DEX_TOP_DIM + px] & 1)
                return py + 1;
    return CTR_DEX_TOP_DIM;
}

/* Light falling across the card: wide soft stripes on the diagonal. */
static void CardStripes(u16 colour, int alpha)
{
    for (int x = 0; x < TOPCARD_W; ++x)
        for (int y = 0; y < TOPCARD_H; ++y)
        {
            int band = (x + y * 2) % 96;

            if (band < 36)
                Put(x, y, Blend565(Get(x, y), colour, band < 4 || band > 31 ? alpha / 2 : alpha));
        }
}

/* Rays out from (cx, cy), every other one lighter. */
static void CardRays(int cx, int cy, u16 colour, int alpha)
{
    for (int x = 0; x < TOPCARD_W; ++x)
        for (int y = 0; y < TOPCARD_H; ++y)
        {
            int dx = x - cx, dy = y - cy, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            int sum = ax + ay, a;

            if (sum == 0)
                continue;
            /* the "diamond angle", 0..4 round the circle, in 256ths */
            a = dy >= 0 ? (dx >= 0 ? (dy << 8) / sum : 512 - (dx << 8) / sum)
                        : (dx < 0 ? 512 + (ay << 8) / sum : 768 + (dx << 8) / sum);
            if ((a * 20 >> 10) & 1)
                Put(x, y, Blend565(Get(x, y), colour, alpha));
        }
}

/* ── The naming card ── */

static u32 NamingHash(u8 templateNum, u16 species, const u8 *title, const u8 *text, u8 max)
{
    u32 h = 2166136261u ^ templateNum ^ (species << 8) ^ (max << 24) ^ (u32)(uintptr_t)title;

    for (int i = 0; i < 16 && text[i] != EOS; ++i)
        h = (h ^ text[i]) * 16777619u;
    return h;
}

/* A PC box, for a box's name: a crate with its lid and a label. */
static void CardBox(int cx, int bottom)
{
    const u16 wood = C565(0xD8, 0xA8, 0x60), dark = C565(0x88, 0x58, 0x28), light = C565(0xF0, 0xD0, 0x90);

    FlatBox(cx - 58, bottom - 84, 116, 84, 8, dark, 16);
    SoftBox(cx - 55, bottom - 81, 110, 78, 6, light, wood, wood, Mix(wood, dark, 1, 2), 16);
    FlatBox(cx - 62, bottom - 96, 124, 18, 6, dark, 16);
    FlatBox(cx - 59, bottom - 93, 118, 12, 4, light, 16);
    FlatBox(cx - 24, bottom - 60, 48, 24, 4, C_WHITE, 14);
    FlatBox(cx - 18, bottom - 52, 36, 3, 1, dark, 10);
    FlatBox(cx - 18, bottom - 45, 28, 3, 1, dark, 10);
}

static void DrawNamingCard(u8 templateNum, u16 species, u32 personality, const u8 *title, const u8 *text, u8 max)
{
    const int cx = 108, floor = 178, nameCx = 300;
    const u16 top = C565(0x40, 0x78, 0xD0), bottom = C565(0x12, 0x22, 0x4C);
    unsigned have = 0;
    int length = 0, scale;
    u8 buf[32];

    (void)personality;
    SoftBox(0, 0, TOPCARD_W, TOPCARD_H, 0, top, Mix(top, bottom, 1, 2), Mix(top, bottom, 1, 2), bottom, 16);
    CardStripes(C_WHITE, 2);
    /* Who is named: on a lit disc, standing on its shadow. */
    CardDisc(cx, 112, 92, 92, C_WHITE, 3);
    CardDisc(cx, 112, 80, 80, Mix(top, C_WHITE, 1, 3), 10);
    CardDisc(cx, floor, 56, 10, C_BLACK, 6);
    if (templateNum == NAMING_SCREEN_PLAYER)
        have = CtrFrlg_DecodePic(gTrainerFrontPicTable[species == FEMALE ? TRAINER_PIC_LEAF : TRAINER_PIC_RED].data,
                                 gTrainerFrontPicPaletteTable[species == FEMALE ? TRAINER_PIC_LEAF : TRAINER_PIC_RED].data,
                                 sCardPic, 1);
    else if (templateNum == NAMING_SCREEN_RIVAL)
        have = CtrFrlg_DecodePic(gTrainerFrontPicTable[TRAINER_PIC_RIVAL_EARLY].data,
                                 gTrainerFrontPicPaletteTable[TRAINER_PIC_RIVAL_EARLY].data, sCardPic, 1);
    else if (templateNum != NAMING_SCREEN_BOX && species != SPECIES_NONE && species < NUM_SPECIES)
        have = CtrFrlg_DecodePic(gMonFrontPicTable[species].data, gMonPaletteTable[species].data, sCardPic, 1);
    if (have)
        CardPicture(sCardPic, cx - CTR_DEX_TOP_DIM, floor + 4 - CardPictureBottom(sCardPic) * 2, 2);
    else if (templateNum == NAMING_SCREEN_BOX)
        CardBox(cx, floor + 2);
    /* The question, the name, a slot for each letter. */
    DrawLabel(&sNormal, title, nameCx, 40, 1, C565(0xD0, 0xE4, 0xFF), C565(0x10, 0x20, 0x48));
    while (length < 16 && text[length] != EOS)
        ++length;
    scale = StrWidth(&sNormal, text) * 3 <= 184 ? 3 : 2;
    FlatBox(nameCx - 96, 70, 192, 64, 10, C_BLACK, 5);
    if (length)
        DrawLabel(&sNormal, text, nameCx, 102 - 7 * scale, scale, C_WHITE, C565(0x10, 0x20, 0x48));
    for (int i = 0; i < max; ++i)
    {
        int w = max > 8 ? 12 : 16, gap = 4, x = nameCx - (max * (w + gap) - gap) / 2 + i * (w + gap);
        u16 c = i < length ? C_WHITE : i == length ? C565(0xF8, 0xD8, 0x40) : Mix(top, C_WHITE, 1, 4);

        FlatBox(x, 142 + (i == length ? -2 : 0), w, i == length ? 6 : 4, 2, c, i < length || i == length ? 16 : 10);
    }
    {
        int n = 0;

        buf[n++] = CHAR_0 + length / 10 % 10;
        if (length < 10)
            n = 0;
        buf[n++] = CHAR_0 + length % 10;
        buf[n++] = CHAR_SLASH;
        if (max >= 10)
            buf[n++] = CHAR_0 + max / 10;
        buf[n++] = CHAR_0 + max % 10;
        buf[n] = EOS;
        DrawStrCentred(&sSmall, buf, nameCx, 156, C565(0xB0, 0xC8, 0xF0), C565(0x10, 0x20, 0x48));
    }
    FlatBox(nameCx - 92, 192, 184, 24, 8, C_BLACK, 6);
    DrawStrCentred(&sSmall, Ascii("Type on the touch screen", buf, sizeof(buf)), nameCx, 197, C_WHITE,
                   C_WHITE_SHADOW);
}

/* ── The catch's card ── */

static void DrawGotchaCard(u16 species, bool8 shiny)
{
    const int cx = TOPCARD_W / 2, floor = 184;
    const u16 top = C565(0xF8, 0xD0, 0x50), bottom = C565(0xE0, 0x60, 0x20), outline = C565(0x88, 0x20, 0x10);
    u8 buf[40];
    int n = 0;

    SoftBox(0, 0, TOPCARD_W, TOPCARD_H, 0, top, Mix(top, bottom, 1, 2), Mix(top, bottom, 1, 2), bottom, 16);
    CardRays(cx, 120, C_WHITE, 4);
    CardDisc(cx, 122, 78, 78, C_WHITE, 6);
    CardDisc(cx, 122, 66, 66, C565(0xFF, 0xF4, 0xD0), 12);
    CardDisc(cx, floor, 52, 9, outline, 6);
    if (species != SPECIES_NONE && species < NUM_SPECIES
        && CtrFrlg_DecodePic(gMonFrontPicTable[species].data,
                             (shiny ? gMonShinyPaletteTable : gMonPaletteTable)[species].data, sCardPic, 1))
        CardPicture(sCardPic, cx - CTR_DEX_TOP_DIM, floor + 4 - CardPictureBottom(sCardPic) * 2, 2);
    DrawLabel(&sNormal, Ascii("Gotcha!", buf, sizeof(buf)), cx, 8, 3, C_WHITE, outline);
    if (species < NUM_SPECIES)
        for (const u8 *s = gSpeciesNames[species]; *s != EOS && n < 12; ++s)
            buf[n++] = *s;
    Ascii(" was caught!", buf + n, sizeof(buf) - n);
    DrawLabel(&sNormal, buf, cx, 198, 2, C_WHITE, outline);
}

/* ── Each frame: which card, if any, and drawn again only when it changes ── */

static void CardShow(unsigned style)
{
    CtrTopCard_Show(sCardCanvas, style);
}

static void CardFrame(void)
{
    const u8 *title, *text;
    u8 max, templateNum, gender;
    u16 species;
    u32 personality;

    if (EntranceFrame() || LearnCardFrame() || RelearnCardFrame() || GameBagCardFrame() || GamePartyCardFrame() || ItemListCardFrame())
        return;
    if (CtrNaming_Get(&title, &text, &max) && CtrNaming_Subject(&templateNum, &species, &personality, &gender))
    {
        u32 hash = NamingHash(templateNum, species, title, text, max);

        sGotchaFrames = 0;
        if (sCardKind != CARD_NAMING || hash != sCardHash)
        {
            Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
            DrawNamingCard(templateNum, species, personality, title, text, max);
            Target(sCanvas, W, H);
            CardShow(CTR_CARD_PLAIN);
            sCardKind = CARD_NAMING;
            sCardHash = hash;
        }
        return;
    }
    if (sGotchaFrames != 0 && gMain.inBattle)
    {
        if (sGotchaNew)
        {
            sGotchaNew = FALSE;
            Target(sCardCanvas, TOPCARD_W, TOPCARD_H);
            DrawGotchaCard(sGotchaSpecies, sGotchaShiny);
            Target(sCanvas, W, H);
            CardShow(CTR_CARD_CELEBRATE);
            sCardKind = CARD_GOTCHA;
        }
        {
            static bool8 sWasTouched;
            const CtrInput *input = CtrInput_Get();
            bool8 moveOn = (input->down & (A_BUTTON | B_BUTTON)) || (input->touchActive && !sWasTouched);

            sWasTouched = input->touchActive;

            if (++sGotchaFrames < GOTCHA_MAX && (sGotchaFrames < GOTCHA_MIN || !moveOn))
                return;
        }
    }
    sGotchaFrames = 0;
    if (PartyCardFrame() || BagCardFrame() || BoxCardFrame() || RouteCardFrame())
        return;
    if (sCardKind != CARD_NONE)
    {
        CtrTopCard_Hide();
        sCardKind = CARD_NONE;
    }
}
