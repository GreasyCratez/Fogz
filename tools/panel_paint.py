"""panel_paint.py - the print on Fogz's panel, one picture per page, drawn from code.

    python tools/panel_paint.py          writes tools/chassis/print_<page>.png (3 x screen pixels)

Deep pine ink on fog-grey satin: the Greasy.wtf mark and the plugin's name in the header, one soft tab per Q-Link column
with a hairline down to its foot, scale dots round every knob, the names. The only other colour is headlamp yellow.
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
PANEL = (199, 205, 204)
INK = (20, 46, 38)
SOFT = (52, 76, 70)
RULE = (150, 162, 160)
TAB = (30, 66, 54)
TABINK = (236, 242, 236)
YELLOW = (246, 196, 74)
OUT = os.path.join(HERE, "chassis")
SUBTITLE = {"FOG GRN": "loop  ·  move  ·  grain  ·  out", "FOG TAPE": "loop  ·  move  ·  tape  ·  out", "FOG SPEC": "loop  ·  move  ·  spectrum  ·  out",
            "TAPE": "the reel and the head", "GRAIN": "a cloud of little pieces", "SPECTRUM": "the sound held still", "MORE": "level, catch and dice"}
ABOUT = {"TAPE": ["The loop on worn tape: speed and pitch move together.", "Age dulls it, Wow and Flutter bend it,",
                  "Bias moves from thin to warm and crushed.", "Glide: how slowly Speed gets to where you set it."],
         "GRAIN": ["Up to 24 little pieces of the loop at once.", "Pitch is free of Speed. At 0.00x the loop",
                   "stands still and keeps singing.", "Spray and Scatter turn it into weather."],
         "SPECTRUM": ["The loop taken apart into its tones.", "Freeze it or stretch it with no flutter.",
                      "Comb pulls every tone to Key and Chord.", "Blur smears, Gate keeps only the loud tones."]}


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=INK, anchor="lm", track=0.0, kind="semi"):
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def paint(page):
    im = Image.new("RGB", (G.W * S, G.H * S), PANEL)
    d = ImageDraw.Draw(im)
    gc_mark.stamp(im, 36 * S, int((G.HEADER_Y - 96 / gc_mark.ASPECT / 2) * S), 96 * S, INK)
    w = text(d, 150, G.HEADER_Y, "FOGZ", 34, INK, "lm", 9.0, "black")
    x = 150 + w + 24
    d.line([x * S, 18 * S, x * S, 44 * S], fill=RULE, width=4)
    text(d, x + 22, G.HEADER_Y + 1, SUBTITLE[page], 23, SOFT, "lm", 0.6, "medium")
    w = text(d, G.W - 40, G.HEADER_Y, "FOG" if page in G.FOG_PAGES else page, 23, INK, "rm", 4.0)
    d.ellipse([(G.W - 40 - w - 30) * S, (G.HEADER_Y - 7) * S, (G.W - 40 - w - 16) * S, (G.HEADER_Y + 7) * S], fill=YELLOW)
    for caption, (x0, y0, x1, y1), col in G.columns(page):
        d.rounded_rectangle([x0 * S, y0 * S, x1 * S, (y0 + G.TAB_H) * S], radius=9 * S, fill=TAB)
        text(d, x0 + 16, y0 + G.TAB_H / 2.0, caption, 22, TABINK, "lm", 3.0)
        d.rounded_rectangle([x0 * S, (y0 + 2) * S, x1 * S, y1 * S], radius=9 * S, outline=RULE, width=4)
        for i, cell in col:
            p = G.parts(page, cell)
            kx, ky = p["knob"]
            par = panel.params[i]
            if not G.is_toggle(i):
                n = len(par[7]) if par[6] == "choice" and len(par[7]) <= 5 else 11
                r = G.KNOB[0] * G.PPU + 4
                for k in range(n):
                    a = math.radians(-G.SWEEP / 2 + G.SWEEP * k / (n - 1))
                    big = k in (0, n - 1) or (par[3] < 0 and k == n // 2)
                    cx, cy, rr = kx + r * math.sin(a), ky - r * math.cos(a), 2.3 if big else 1.5
                    d.ellipse([(cx - rr) * S, (cy - rr) * S, (cx + rr) * S, (cy + rr) * S], fill=INK if big else SOFT)
            text(d, p["name"][0], p["name"][1], G.short(i), p["name_size"], INK, "lm", 0.8)
    if page in G.MODE_PAGES:
        x0, y0, x1, y1 = G.SIDE_TEXT
        for k, line in enumerate(ABOUT[page]):
            text(d, x0 + 6, y0 + 18 + 42 * k, line, 26, INK if k == 0 else SOFT, "lm", 0.2, "medium")
    if page == "MORE":
        x0 = G.X0 + 2 * (G.COLW + G.GAP)
        for k, line in enumerate(["Roll deals new settings", "to every column that", "is not locked.", "Volume and Mix stay."]):
            assert font(24, "medium").getlength(line) / S + 0.2 * len(line) <= G.COLW - 26, line
            text(d, x0 + 16, 262 + 34 * k, line, 24, SOFT, "lm", 0.2, "medium")
    im.save(os.path.join(OUT, "print_%s.png" % page.lower().replace(" ", "")))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for page in G.PAGES:
        paint(page)
    print("print: %d pages" % len(G.PAGES))
