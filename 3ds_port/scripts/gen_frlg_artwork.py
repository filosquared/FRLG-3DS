#!/usr/bin/env python3
"""Draws the FireRed 3DS and LeafGreen 3DS artwork, as pixel art.

    python3 3ds_port/scripts/gen_frlg_artwork.py [--out 3ds_port/assets/artwork/frlg]

For each game it writes:

    icon_<game>.png    48x48    the HOME Menu / Homebrew Launcher icon
    banner_<game>.png  256x128  the HOME Menu banner (the forwarder CIA)
    logo_<game>.png    the logo, at 1x

and readme_logos.png, the two logos side by side at 3x for the README.

Everything is drawn here from shapes (no game graphics): an emblem - a
capsule ball wrapped in flames for FireRed, in leaves for LeafGreen - and the
name in chunky outlined letters, after the Emerald 3DS artwork's style.
Needs Pillow.
"""

import argparse
import math
import os

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.join(HERE, "..", "assets", "artwork", "frlg")

# ── Palettes ─────────────────────────────────────────────────────────────

GAMES = {
    "firered": {
        "word": "FIRERED",
        "letters": [(255, 236, 120), (255, 176, 48), (240, 96, 32), (196, 40, 32)],
        "outline": (60, 10, 14),
        "shine": (255, 250, 210),
        "ball": [(255, 120, 72), (226, 52, 40), (150, 24, 28)],
        "accent": [(255, 244, 150), (255, 196, 64), (250, 120, 36), (210, 56, 30)],
        "bg": [(120, 22, 26), (52, 8, 14)],
        "glow": (255, 140, 60),
        "spark": (255, 240, 170),
        "motif": "flame",
    },
    "leafgreen": {
        "word": "LEAFGREEN",
        "letters": [(220, 255, 140), (140, 230, 80), (60, 176, 64), (24, 118, 56)],
        "outline": (8, 40, 20),
        "shine": (240, 255, 210),
        "ball": [(120, 226, 110), (48, 170, 72), (20, 104, 48)],
        "accent": [(200, 250, 140), (120, 210, 80), (56, 160, 60), (26, 104, 44)],
        "bg": [(22, 96, 48), (6, 40, 22)],
        "glow": (120, 230, 120),
        "spark": (230, 255, 190),
        "motif": "leaf",
    },
}
WHITE = (250, 250, 246)
WHITE_SHADE = (196, 204, 210)
BAND = (40, 30, 38)
CLEAR = (0, 0, 0, 0)

# ── A 5x7 block font, only the letters used ──────────────────────────────

FONT = {
    "F": ["#####", "#....", "#....", "####.", "#....", "#....", "#...."],
    "I": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"],
    "R": ["####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"],
    "E": ["#####", "#....", "#....", "####.", "#....", "#....", "#####"],
    "D": ["####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."],
    "L": ["#....", "#....", "#....", "#....", "#....", "#....", "#####"],
    "A": [".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
    "G": [".####", "#....", "#....", "#.###", "#...#", "#...#", ".###."],
    "N": ["#...#", "##..#", "#.#.#", "#.#.#", "#..##", "#...#", "#...#"],
    "3": ["####.", "....#", "....#", ".###.", "....#", "....#", "####."],
    "S": [".####", "#....", "#....", ".###.", "....#", "....#", "####."],
}


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def ramp(colours, t):
    """A colour along a list of stops, t from 0 to 1."""
    t = min(max(t, 0.0), 1.0) * (len(colours) - 1)
    i = min(int(t), len(colours) - 2)
    return lerp(colours[i], colours[i + 1], t - i)


class Canvas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.img = Image.new("RGBA", (w, h), CLEAR)
        self.px = self.img.load()

    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[x, y] = c if len(c) == 4 else c + (255,)

    def get(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h:
            return self.px[x, y]
        return CLEAR

    def blend(self, x, y, c, a):
        if not (0 <= x < self.w and 0 <= y < self.h) or a <= 0:
            return
        r, g, b, al = self.px[x, y]
        if al == 0:
            self.px[x, y] = c + (int(255 * min(a, 1)),)
            return
        a = min(a, 1.0)
        self.px[x, y] = (int(r + (c[0] - r) * a), int(g + (c[1] - g) * a), int(b + (c[2] - b) * a), max(al, int(255 * a)))

    def paste(self, other, ox, oy):
        self.img.alpha_composite(other.img, (ox, oy))
        self.px = self.img.load()

    def outline(self, colour, width=1):
        """A ring of `colour` around every opaque pixel."""
        for _ in range(width):
            solid = {(x, y) for y in range(self.h) for x in range(self.w) if self.px[x, y][3] > 0}
            for (x, y) in solid:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    if (x + dx, y + dy) not in solid:
                        self.put(x + dx, y + dy, colour)


# ── The wordmark ─────────────────────────────────────────────────────────

def wordmark(text, scale, colours, outline, shine, gap=1, bold=True):
    """Chunky letters, a vertical gradient each, a shine on top, outlined."""
    cw = 5 * scale + (1 if bold else 0)
    w = len(text) * (cw + gap * scale) - gap * scale
    h = 7 * scale
    pad = 3
    c = Canvas(w + pad * 2, h + pad * 2 + 2)
    x = pad
    for ch in text:
        glyph = FONT[ch]
        for gy, row in enumerate(glyph):
            for gx, cell in enumerate(row):
                if cell != "#":
                    continue
                for sy in range(scale):
                    for sx in range(scale):
                        py = gy * scale + sy
                        colour = ramp(colours, py / (h - 1))
                        # a lit edge along the letter's top
                        if gy == 0 and sy == 0:
                            colour = shine
                        c.put(x + gx * scale + sx, pad + py, colour)
                        if bold:
                            c.put(x + gx * scale + sx + 1, pad + py, colour)
        x += cw + gap * scale
    c.outline(outline, 2)
    # a drop shadow under it
    shadow = Canvas(c.w, c.h)
    for y in range(c.h):
        for x in range(c.w):
            if c.px[x, y][3] and y + 2 < c.h:
                shadow.put(x, y + 2, (0, 0, 0, 140))
    shadow.paste(c, 0, 0)
    return shadow


# ── The emblem ───────────────────────────────────────────────────────────

def flame_shape(cx, base, height, width, lean):
    """The points inside one flame tongue: a teardrop narrowing to a tip."""
    pts = set()
    for y in range(height):
        t = y / max(height - 1, 1)          # 0 at the base, 1 at the tip
        half = width * (1 - t) ** 0.8 * (0.6 + 0.4 * math.sin(math.pi * min(t * 1.6, 1)))
        mid = cx + lean * t * t * height * 0.35
        for x in range(int(mid - half), int(mid + half) + 1):
            pts.add((x, base - y))
    return pts


def leaf_shape(cx, cy, length, width, angle):
    """The points inside a leaf: a lens `length` from the middle to each end."""
    pts = set()
    ca, sa = math.cos(angle), math.sin(angle)
    reach = length + width + 1
    for y in range(int(cy - reach), int(cy + reach) + 1):
        for x in range(int(cx - reach), int(cx + reach) + 1):
            u = ((x - cx) * ca + (y - cy) * sa) / length
            v = -(x - cx) * sa + (y - cy) * ca
            if abs(u) <= 1 and abs(v) <= width * (1 - u * u):
                pts.add((x, y))
    return pts


def emblem(size, game):
    """The capsule ball wrapped in the game's motif, `size` across."""
    g = GAMES[game]
    c = Canvas(size, size)
    cx, cy = size / 2 - 0.5, size * 0.58
    r = size * 0.27

    # behind the ball: flames rising, or leaves fanning out
    if g["motif"] == "flame":
        tongues = [(-0.55, 0.62, 0.17, -1.2), (0.55, 0.62, 0.17, 1.2), (-0.28, 0.82, 0.2, -0.5),
                   (0.28, 0.82, 0.2, 0.5), (0.0, 0.98, 0.22, 0.0)]
        for dx, hgt, wid, lean in tongues:
            base = int(cy + r * 0.5)
            height = int(size * hgt * 0.92)
            pts = flame_shape(cx + dx * r * 1.25, base, height, size * wid, lean)
            for (x, y) in pts:
                t = (base - y) / height
                mid = cx + dx * r * 1.25 + lean * t * t * height * 0.35
                half = max(size * wid * (1 - t) ** 0.8, 1)
                edge = min(abs(x - mid) / half, 1)
                # yellow at the heart, red at the edges and the tip
                heat = max(0.0, 1 - edge * 0.9 - t * 0.55)
                c.put(x, y, ramp(list(reversed(g["accent"])), 0.2 + heat * 0.8))
    else:
        # three leaves sprouting from behind the ball
        for ang, ln, wd in ((-2.45, 0.44, 0.11), (-0.69, 0.44, 0.11), (-1.57, 0.5, 0.12)):
            half = size * ln * 0.5
            lx = cx + math.cos(ang) * (r * 0.6 + half)
            ly = cy + math.sin(ang) * (r * 0.6 + half)
            pts = leaf_shape(lx, ly, int(half), max(2, int(size * wd)), ang)
            for (x, y) in pts:
                # across the leaf: light on one side of the vein, dark on the other
                u = (x - lx) * math.cos(ang) + (y - ly) * math.sin(ang)
                v = -(x - lx) * math.sin(ang) + (y - ly) * math.cos(ang)
                side = 0.25 if v < 0 else 0.6
                c.put(x, y, ramp(g["accent"], side + (u / half) * -0.15))
            for i in range(-int(half * 0.8), int(half * 0.8)):
                c.put(int(round(lx + math.cos(ang) * i)), int(round(ly + math.sin(ang) * i)), g["accent"][3])
    c.outline(g["outline"], 1)

    ball = Canvas(size, size)
    for y in range(size):
        for x in range(size):
            dx, dy = x - cx, y - cy
            d = math.hypot(dx, dy)
            if d > r:
                continue
            band = abs(dy) <= max(1.0, r * 0.12)
            if band:
                col = BAND
            elif dy < 0:
                # the top: lit from the upper left
                lit = (-dx - dy) / (2 * r)
                col = ramp(list(reversed(g["ball"])), 0.5 + lit * 0.6)
            else:
                lit = (-dx - dy) / (2 * r)
                col = lerp(WHITE_SHADE, WHITE, min(max(0.5 + lit, 0), 1))
            ball.put(x, y, col)
    # the button
    br = max(2.0, r * 0.34)
    for y in range(size):
        for x in range(size):
            d = math.hypot(x - cx, y - cy)
            if d <= br + 1.0:
                ball.put(x, y, BAND)
            if d <= br - 0.4:
                ball.put(x, y, lerp(WHITE_SHADE, WHITE, 0.7 if (x - cx) + (y - cy) < 0 else 0.2))
    # a shine on the top
    for y in range(size):
        for x in range(size):
            dx, dy = x - (cx - r * 0.42), y - (cy - r * 0.5)
            if (dx / (r * 0.28)) ** 2 + (dy / (r * 0.16)) ** 2 <= 1:
                ball.blend(x, y, (255, 255, 255), 0.75)
    ball.outline(g["outline"], 1)
    c.paste(ball, 0, 0)

    # a few sparkles
    for (sx, sy, s) in ((0.16, 0.22, 2), (0.84, 0.3, 2), (0.78, 0.12, 1), (0.2, 0.48, 1)):
        x0, y0 = int(sx * size), int(sy * size)
        for i in range(-s, s + 1):
            c.put(x0 + i, y0, g["spark"])
            c.put(x0, y0 + i, g["spark"])
    return c


# ── The three pieces ─────────────────────────────────────────────────────

def background(w, h, game, rounded=0):
    g = GAMES[game]
    c = Canvas(w, h)
    for y in range(h):
        for x in range(w):
            d = math.hypot((x - w / 2) / w, (y - h * 0.45) / h)
            col = ramp([lerp(g["bg"][0], g["glow"], 0.25), g["bg"][0], g["bg"][1]], min(d * 1.7, 1))
            # faint diagonal stripes
            if (x + y) // 3 % 4 == 0:
                col = lerp(col, (255, 255, 255), 0.04)
            if rounded:
                cxr = min(x, w - 1 - x)
                cyr = min(y, h - 1 - y)
                if cxr < rounded and cyr < rounded and math.hypot(rounded - cxr - 0.5, rounded - cyr - 0.5) > rounded:
                    continue
            c.put(x, y, col)
    return c


def make_icon(game):
    c = background(48, 48, game, rounded=5)
    em = emblem(44, game)
    c.paste(em, 2, -1)
    word = wordmark(GAMES[game]["word"][:4] if game == "firered" else "LEAF", 1, GAMES[game]["letters"],
                    GAMES[game]["outline"], GAMES[game]["shine"])
    return c, word


def make_logo(game, big=False):
    g = GAMES[game]
    word = wordmark(g["word"], 4 if big else 3, g["letters"], g["outline"], g["shine"])
    tag = wordmark("3DS", 3 if big else 2, [WHITE, WHITE, WHITE_SHADE, WHITE_SHADE], g["outline"], (255, 255, 255))
    em = emblem(76 if big else 64, game)
    w = max(word.w, em.w) + 8
    h = em.h - 18 + word.h + tag.h - 6
    c = Canvas(w, h)
    c.paste(em, (w - em.w) // 2, 0)
    c.paste(word, (w - word.w) // 2, em.h - 18)
    c.paste(tag, (w - tag.w) // 2, em.h - 18 + word.h - 6)
    return c


def make_banner(game):
    # The HOME Menu shows the banner's picture on a transparent backdrop.
    c = Canvas(256, 128)
    logo = make_logo(game, big=True)
    if logo.w > 252:
        logo.img = logo.img.resize((252, int(logo.h * 252 / logo.w)), Image.NEAREST)
        logo.w, logo.h = logo.img.size
        logo.px = logo.img.load()
    c.paste(logo, (256 - logo.w) // 2, (128 - logo.h) // 2)
    return c


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=DEFAULT_OUT)
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    for game in GAMES:
        icon, _ = make_icon(game)
        icon.img.save(os.path.join(args.out, "icon_%s.png" % game))
        make_banner(game).img.save(os.path.join(args.out, "banner_%s.png" % game))
        make_logo(game).img.save(os.path.join(args.out, "logo_%s.png" % game))
    logos = [make_logo(game, big=True).img for game in GAMES]
    gap = 16
    both = Image.new("RGBA", (sum(l.width for l in logos) + gap, max(l.height for l in logos)), CLEAR)
    x = 0
    for l in logos:
        both.alpha_composite(l, (x, both.height - l.height))
        x += l.width + gap
    both.resize((both.width * 3, both.height * 3), Image.NEAREST).save(os.path.join(args.out, "readme_logos.png"))
    print("artwork written to", os.path.normpath(args.out))


if __name__ == "__main__":
    main()
