"""art.py - the pictures Fogz's skin draws itself: the morning behind the glass, the 96 spruces that are the memory,
the lamp at the play head, the lock-style keys and the veil over a column whose mode is not playing."""
import math
import os
import random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
INK = (20, 46, 38)
SOFT = (52, 76, 70)
TAB = (30, 66, 54)
YELLOW = (250, 198, 66)
PALE = (232, 238, 234)
STATES, HEIGHTS = 4, 24
S = 4


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size)))


def horizon(h):
    return int(h * 0.80)


def morning(w, h):
    """The view behind the glass: a cold sky, a low pale sun at the right (that is where 'now' is), far hills, a lake."""
    hz = horizon(h)
    stops = [(0.0, (44, 66, 74)), (0.45, (82, 108, 114)), (1.0, (152, 170, 171))]
    col = np.zeros((h, 3))
    for y in range(h):
        if y <= hz:
            t = y / hz
            for (a, ca), (b, cb) in zip(stops, stops[1:]):
                if a <= t <= b:
                    f = (t - a) / (b - a)
                    col[y] = [ca[i] + (cb[i] - ca[i]) * f for i in range(3)]
        else:
            f = (y - hz) / max(1, h - hz)
            col[y] = [a + (b - a) * f for a, b in zip((124, 143, 146), (66, 88, 94))]
    img = np.repeat(col[:, None, :], w, 1)
    yy, xx = np.mgrid[0:h, 0:w]
    sun = np.exp(-(((xx - w * 0.93) / (w * 0.13)) ** 2 + ((yy - hz * 0.86) / (h * 0.34)) ** 2))
    img += sun[..., None] * np.array([92, 70, 18])
    im = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).convert("RGBA")
    rnd = random.Random(41)
    for base, amp, alpha, seedx in ((0.62, 0.17, 46, 1.3), (0.78, 0.11, 62, 4.1)):
        layer = Image.new("RGBA", (w * 2, h * 2))
        pts = [(0, hz * 2)]
        for x in range(0, w + 9, 8):
            y = hz * base - h * amp * (0.55 * math.sin(x / (w * 0.11) + seedx) + 0.45 * math.sin(x / (w * 0.047) + 2 * seedx)) - rnd.random() * 2
            pts.append((x * 2, min(hz, y) * 2))
        pts.append(((w + 8) * 2, hz * 2))
        ImageDraw.Draw(layer).polygon(pts, fill=(52, 80, 82, alpha))
        im.alpha_composite(layer.resize((w, h), Image.LANCZOS).filter(ImageFilter.GaussianBlur(1.2)))
    mist = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(mist)
    for _ in range(14):
        cx, cy = rnd.random() * w, hz - rnd.random() * h * 0.12
        rx, ry = w * (0.05 + 0.09 * rnd.random()), h * 0.028
        d.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=(206, 220, 218, 52))
    im.alpha_composite(mist.filter(ImageFilter.GaussianBlur(7)))
    d = ImageDraw.Draw(im)
    d.line([0, hz, w, hz], fill=(188, 202, 200, 255), width=1)
    return im


def glaze(w, h):
    """A faint reflection across the pane and a shadow under the frame's upper edge."""
    g = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(g)
    d.polygon([(w * 0.10, 0), (w * 0.24, 0), (w * 0.12, h), (w * -0.02, h)], fill=(255, 255, 255, 12))
    d.polygon([(w * 0.27, 0), (w * 0.31, 0), (w * 0.19, h), (w * 0.15, h)], fill=(255, 255, 255, 9))
    for k in range(9):
        d.line([0, k, w, k], fill=(8, 22, 20, int(110 * (1 - k / 9) ** 2)))
        d.line([k, 0, k, h], fill=(8, 22, 20, int(70 * (1 - k / 9) ** 2)))
    return g


def spruce(d, cx, base, height, half, colour, flip=1.0):
    """One spruce standing on (cx, base): drooping tiers, narrow at the top."""
    tiers = max(1, int(height / (13 * S)))
    left, right = [], []
    for k in range(tiers):
        t0, t1 = k / tiers, (k + 1) / tiers
        out = half * (0.35 + 0.65 * t1)
        y1 = base - height * (1 - t1) * flip
        ym = base - height * (1 - (t0 + (t1 - t0) * 0.62)) * flip
        right += [(cx + out, y1), (cx + out * 0.45, y1 - height / tiers * 0.14 * flip)]
        left += [(cx - out, y1), (cx - out * 0.45, y1 - height / tiers * 0.14 * flip)]
    d.polygon([(cx, base - height * flip)] + right + [(cx, base)] + left[::-1], fill=colour)


def column_frame(cw, h, state, level):
    """One picture column (cw x h): the sound there as a spruce (taller = louder) and its reflection in the lake."""
    hz = horizon(h)
    im = Image.new("RGBA", (cw * S, h * S))
    d = ImageDraw.Draw(im)
    tall = (3 + (level / (HEIGHTS - 1)) * (hz - 30)) * S
    cx, base, half = cw * S / 2, hz * S, cw * S * 0.52
    colour = {0: (212, 224, 221, 96 if level else 70), 1: (11, 36, 29, 255), 2: (252, 200, 62, 255), 3: (255, 238, 176, 255)}[state]
    if state == 3:                                                    # the lamp: a soft beam and a glow on the water
        for k in range(cw * S // 2, 0, -1):
            a = int(120 * (1 - k / (cw * S / 2)) ** 0.8) + 14
            d.line([(cx - k, 14 * S), (cx - k, h * S)], fill=(255, 206, 80, a))
            d.line([(cx + k, 14 * S), (cx + k, h * S)], fill=(255, 206, 80, a))
        d.ellipse([cx - cw * S * 0.45, 8 * S, cx + cw * S * 0.45, 8 * S + cw * S * 0.9], fill=(255, 232, 150, 255))
    if level:
        spruce(d, cx, base, tall, half, colour)
        ref = Image.new("RGBA", im.size)
        spruce(ImageDraw.Draw(ref), cx, base + S, tall * 0.30, half, colour[:3] + (int(colour[3] * 0.34),), -1.0)
        im.alpha_composite(ref)
    else:
        d.ellipse([cx - cw * S * 0.22, base - 2 * S, cx + cw * S * 0.22, base + S], fill=colour)
    if state in (1, 2):                                               # the loop: a lit stretch of shore under it
        d.rectangle([0, (h - 7) * S, cw * S, (h - 3) * S], fill=(252, 200, 62, 255) if state == 2 else (232, 238, 234, 215))
    return im.resize((cw, h), Image.LANCZOS)


def strip(cw, h):
    out = Image.new("RGBA", (cw, h * STATES * HEIGHTS))
    for s in range(STATES):
        for l in range(HEIGHTS):
            out.paste(column_frame(cw, h, s, l), (0, (s * HEIGHTS + l) * h))
    return out


def puck():
    n = 34
    im = Image.new("RGBA", (n * S, n * S))
    d = ImageDraw.Draw(im)
    d.ellipse([2 * S, 2 * S, (n - 2) * S, (n - 2) * S], outline=(14, 32, 28, 190), width=5 * S)
    d.ellipse([3 * S, 3 * S, (n - 3) * S, (n - 3) * S], outline=(255, 244, 208, 255), width=3 * S)
    d.ellipse([(n / 2 - 3) * S, (n / 2 - 3) * S, (n / 2 + 3) * S, (n / 2 + 3) * S], fill=(255, 244, 208, 255))
    return im.resize((n, n), Image.LANCZOS)


def switch(on):
    """A small latching key where a two-way parameter has no knob: pale, or lit headlamp yellow."""
    n = 68
    im = Image.new("RGBA", (n * S, n * S))
    shadow = Image.new("RGBA", im.size)
    ImageDraw.Draw(shadow).rounded_rectangle([8 * S, 15 * S, 62 * S, 59 * S], radius=12 * S, fill=(14, 30, 28, 130))
    im.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(3 * S)))
    d = ImageDraw.Draw(im)
    face = YELLOW if on else (228, 232, 227)
    d.rounded_rectangle([6 * S, 11 * S, 62 * S, 55 * S], radius=12 * S, fill=tuple(int(c * 0.72) for c in face))
    d.rounded_rectangle([6 * S, 11 * S if not on else 13 * S, 62 * S, 51 * S if not on else 53 * S], radius=12 * S, fill=face, outline=TAB, width=2 * S)
    y = 31 if not on else 33
    d.ellipse([28 * S, (y - 6) * S, 40 * S, (y + 6) * S], fill=TAB if on else (150, 164, 160))
    return im.resize((n, n), Image.LANCZOS)


def key(plate, rect, title, sub, on):
    im = plate.crop(rect).convert("RGBA")
    d = ImageDraw.Draw(im)
    w, h = im.size
    ink = (44, 30, 4) if on else INK
    d.text((w / 2, h / 2 - 13), title, font=font(40, "black"), fill=ink, anchor="mm")
    d.text((w / 2, h / 2 + 24), sub, font=font(23), fill=ink, anchor="mm")
    return im


def veil(w, h, playing, mine):
    """Over the third column of a FOG page while another mode plays: what you hear, and the way to these knobs."""
    im = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([2, 2, w - 3, h - 3], radius=9, fill=(206, 213, 212, 250))
    d.text((w / 2, 34), "%s IS PLAYING" % playing, font=font(28, "bold"), fill=INK, anchor="mm")
    d.text((w / 2, 72), "Press FOG again", font=font(28, "bold"), fill=INK, anchor="mm")
    d.text((w / 2, 104), "until this column says %s." % playing, font=font(23, "medium"), fill=SOFT, anchor="mm")
    d.text((w / 2, 134), "Other knobs still work.", font=font(23, "medium"), fill=SOFT, anchor="mm")
    d.rounded_rectangle([63, 158, w - 64, 234], radius=16, fill=YELLOW, outline=TAB, width=2)    # centred in the column
    d.text((w / 2, 181), "PLAY", font=font(22, "bold"), fill=(44, 30, 4), anchor="mm")
    d.text((w / 2, 209), mine, font=font(27, "bold"), fill=(44, 30, 4), anchor="mm")
    return im
