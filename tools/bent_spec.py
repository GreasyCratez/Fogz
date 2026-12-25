"""bent_spec.py - Fogz's BENT page: what goes on the frost-lake board (drawn by tools/bent_board.py, the family's shared
board; this file only says what is on this plugin's board).

The board is the memory's workings: the eight RAM chips that hold the last half minute, the crystal that clocks them, a
counter, the rail. The bends:
  JUMP      a wire on the address counter     -> the play head skips to other pages
  XTAL      a finger on the crystal           -> the clock swims
  BIT ROT   a resistor across a data line     -> bits stick and flip
  LEAK      output wired back to the input    -> the memory feeds on itself
  STARVE    a pot in series with the rail     -> the battery goes flat
  CRACKLE   a dirty contact                   -> ticks and spits
  RAM       16 / 12 / 8 bit                   -> pull data lines
  BEND      the toggle that switches all of it in (down = stock)
Frost-lake (deep winter teal) mask, a heron in the copper, REV GC-138. Two Q-Link columns, as the house does.
"""
from PIL import Image, ImageDraw

import bent_board as bb

bb.MASKS["frostlake"] = dict(sub=(16, 44, 52), pour=(36, 86, 98), hi=(48, 104, 116), hi2=(74, 132, 144), hatch=(68, 126, 138),
                             panel=(9, 26, 32), line=(214, 234, 236), dim=(186, 214, 218), edge=(8, 24, 30), bevel=(64, 116, 128))
_mascot = bb.mascot_mask


def _mascot_mask(kind, x, y, s=1.0):
    if kind != "heron":
        return _mascot(kind, x, y, s)
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)
    at = lambda px, py: (bb.P(x + px * s), bb.P(y + py * s))  # noqa: E731
    poly = lambda pts, fill=255: d.polygon([at(*p) for p in pts], fill=fill)  # noqa: E731
    line = lambda pts, w: d.line([at(*p) for p in pts], fill=255, width=bb.PW(w * s), joint="curve")  # noqa: E731
    poly([(112, 22), (168, 34), (112, 34)])                                            # bill
    d.ellipse([at(84, 12), at(118, 40)], fill=255)                                     # head
    line([(90, 18), (62, 6), (40, 12)], 4)                                             # crest plume
    line([(96, 34), (80, 52), (72, 70), (80, 90), (92, 104), (88, 122)], 13)           # S of the neck
    poly([(88, 108), (108, 126), (104, 150), (72, 164), (34, 170), (-6, 188), (20, 154), (48, 126), (72, 112)])   # body and tail
    line([(74, 158), (80, 196), (70, 232)], 5)                                         # legs
    line([(56, 164), (50, 190), (64, 204)], 5)
    line([(52, 236), (70, 232), (92, 238)], 4)
    for k in range(3):
        line([(8 + 30 * k, 244 + 4 * (k % 2)), (34 + 30 * k, 244 + 4 * (k % 2))], 3)   # water
    d.ellipse([at(100, 20), at(107, 27)], fill=0)                                      # eye
    d.line([at(78, 122), at(52, 146), at(22, 168)], fill=0, width=bb.PW(3 * s))        # wing
    d.line([at(92, 132), at(66, 154), at(46, 164)], fill=0, width=bb.PW(3 * s))
    return m, [], []


bb.mascot_mask = _mascot_mask

COL_X = (40, 962)
ROW_Y = (44, 186, 328, 470)


def _slot_box(row, col):
    return COL_X[row], ROW_Y[col], bb.SLOT_W, bb.SLOT_H


def _qlink_rects():
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + bb.SLOT_H - ROW_Y[0] + 12) for x in COL_X]


_layout = bb.control_layout


def _control_layout(ctl, row, col):
    out = _layout(ctl, row, col)
    for wd in out:
        if wd["kind"] == "bseg":
            wd.update(y=wd["y"] - 8, h=56)
    return out


bb.control_layout = _control_layout
bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)
LPAD, RPAD = bb.SLOT_W + 14, -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + bb.SLOT_H + 14)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] - 14)


def parts(d, lyr):
    for k in range(4):                                             # eight RAM chips, two banks
        for r in range(2):
            bb.dip(d, 446 + 92 * k, 372 + 70 * r, 16, 76, 38, ("RAM %d" % (r * 4 + k),), socket=False, print_size=12)
    bb.crystal(d, 420, 130, "48.000")
    bb.silk_text(d, (392, 96), "X1", 13)
    bb.dip(d, 500, 250, 16, 118, 50, ("COUNTER", "4040"))
    bb.electrolytic(d, 878, 196, 17, "C7 470u")
    bb.resistor(d, 796, 900, 270)
    bb.silk_text(d, (846, 284), "R9 47k", 13)
    bb.pot(d, 420, 524, 24, "STARVE")
    bb.electrolytic(d, 478, 520, 13, "100u")
    bb.film_box(d, 540, 508, 52, 22, "100n")
    bb.ceramic(d, 424, 200, 10, "22p")
    bb.ceramic(d, 424, 232, 10, "22p")


SPEC = dict(
    mask="frostlake", title="FOGZ", rev="REV GC-138", mascot=("heron", 660, 78, 0.92), seed=138,
    top=[
        dict(kind="knob", param="Jump", name="Jump", pad_dx=LPAD, to=(440, 250),
             path=[lpad(0), (380, lpad(0)[1]), (398, 176), (398, 250), (440, 250)]),
        dict(kind="knob", param="Xtal", name="Xtal", pad_dx=LPAD, to=(392, 130),
             path=[lpad(1), (372, lpad(1)[1]), (372, 130), (392, 130)]),
        dict(kind="knob", param="Bit Rot", name="Bit Rot", pad_dx=LPAD, to=(406, 372),
             path=bb.route_hv(lpad(2), (406, 372))),
        dict(kind="knob", param="Leak", name="Leak", pad_dx=LPAD, to=(464, 564),
             path=[lpad(3), (370, lpad(3)[1]), (392, 576), (448, 576), (464, 564)]),
    ],
    bottom=[
        dict(kind="knob", param="Starve", name="Starve", pad_dx=RPAD, to=(900, 270),
             path=[rpad(0), (930, rpad(0)[1]), (914, 46), (914, 250), (900, 270)]),
        dict(kind="knob", param="Crackle", name="Crackle", pad_dx=RPAD, to=(878, 196),
             path=[rpad(1), (930, rpad(1)[1]), (916, 186), (900, 196), (878, 196)]),
        dict(kind="seg", param="RAM", name="RAM", options=["16 BIT", "12 BIT", "8 BIT"]),
        dict(kind="toggle", param="Bend", name="BEND"),
    ],
    traces=[
        [(560, 250), (600, 250), (620, 270), (620, 340)],
        [(420, 140), (420, 188)],
        [(480, 392), (480, 420)],
        [(572, 392), (572, 420)],
        [(664, 392), (664, 420)],
        [(756, 392), (756, 420)],
        [(764, 300), (780, 290), (794, 270), (796, 270)],
    ],
    parts=parts,
    tape=[(724, 372, 56, 20, -12, 5), (412, 108, 46, 14, 66, 6)],
    wires=[
        ((430, 130), (470, 80), (600, 84), (640, 232), (236, 236, 236)),
        ((540, 250), (620, 190), (700, 500), (756, 442), (240, 200, 40)),
        ((861, 199), (806, 232), (840, 440), (800, 470), (240, 90, 60)),
    ],
    leads=[((386, 470), (452, 356), 250, 80, (220, 40, 40), 60)],
    glue=[(446, 344, 17, 12)],
    kapton=[(664, 372, 30, 14, 16, 21)],
    sticker=(604, 512),
    notes=[
        (448, 62, "lose your place", 19, -3),
        (452, 176, "wobbly clock", 19, -3),
        (462, 312, "half a minute in here", 19, 2),
        (826, 330, "flat battery", 19, 4),
        (846, 424, "feeds itself", 19, -4),
        (770, 480, "rot it", 20, -6),
        (668, 314, "very quiet bird", 19, 3),
    ],
    arrows=[], skulls=[(350, 60, 10)], stars=[(930, 340), (352, 600), (920, 600)], tag=(848, 512), legend=(552, 548),
)

TABS = ["FOG", "TAPE", "GRAIN", "SPECTRUM", "MORE", "BENT"]
DEMO = {"Jump": (0.0, "0 %"), "Xtal": (0.0, "0 %"), "Bit Rot": (0.0, "0 %"), "Leak": (0.0, "0 %"), "Starve": (0.0, "0 %"),
        "Crackle": (0.0, "0 %"), "RAM": (0, ""), "Bend": (0, "")}


def qlink_columns(spec):
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]
