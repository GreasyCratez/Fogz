"""panel_geom.py - where everything sits on Fogz's pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bake (render_plates.py) and the skin (make_skin.py) all read this one
file, so the art, the hardware and the touch areas cannot drift apart. The camera is orthographic and tilted TILT degrees,
so a point on the panel's top lands exactly where it is written here; only things that stand up shift upwards a little.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 12.0
CT = math.cos(math.radians(TILT))
PANEL_Z = 0.20
KNOB = (0.31, 0.30)                # skirt radius and height, in units (1 unit = PPU pixels)
CAP = 0.70                         # the pale cap's radius, in skirt radii
SWEEP = 270.0
HEADER_Y = 30
TAB_H = 28
COLW, GAP, X0 = 298, 10, 29
FOG_PAGES = ("FOG GRN", "FOG TAPE", "FOG SPEC")
MODE_PAGES = ("TAPE", "GRAIN", "SPECTRUM")

# the FOG page: the forest window, the two keys, four columns under them
GLASS = (40, 70, 1000, 282)
COL_CW = 10                        # width of one picture column there (96 of them)
KEYS = {"catch": (1022, 66, 1250, 180), "freeze": (1022, 188, 1250, 284)}
# the mode pages: a smaller window on the right
SIDE_GLASS = (662, 92, 1238, 396)  # 576 x 304: 96 columns of 6
SIDE_TEXT = (662, 420, 1238, 612)


def columns(page):
    """[(caption, frame rectangle, [(parameter index, cell rectangle)])] for a page's Q-Link columns."""
    out = []
    fog = page in FOG_PAGES
    top, row0, pitch, ch = (294, 325, 74, 74) if fog else (64, 98, 129, 124)
    for c, (caption, ids) in enumerate(panel.pages[page]):
        x = X0 + (COLW + GAP) * c
        frame = (x, top, x + COLW, 624)
        cells = [(i, (x + 3, row0 + pitch * r, x + COLW - 3, row0 + pitch * r + ch)) for r, i in enumerate(ids)]
        out.append((caption, frame, cells))
    return out


def cells(page):
    return [q for _, _, col in columns(page) for q in col]


def is_toggle(i):
    p = panel.params[i]
    return p[6] == "choice" and len(p[7]) == 2


def parts(page, cell):
    """Knob centre on the panel, the name's left-middle point, the read-out's inset."""
    x0, y0, x1, y1 = cell
    if page in FOG_PAGES:
        cy = y0 + 37
        return dict(knob=(x0 + 39, cy + 1), name=(x0 + 82, cy), window=(x1 - 110, cy - 22, x1 - 3, cy + 22), name_size=22)
    return dict(knob=(x0 + 50, y0 + 64), name=(x0 + 102, y0 + 34), window=(x0 + 98, y0 + 54, x1 - 8, y0 + 100), name_size=24)


PAGES = [t[0] for t in panel.TABS if t[0] != "BENT"]
NAMES = {"gpitch": "PITCH", "spitch": "PITCH", "gsize": "SIZE", "gdens": "DENSITY", "gspray": "SPRAY", "sblur": "BLUR", "sgate": "GATE",
         "scomb": "COMB", "sdrift": "DRIFT", "sshift": "SHIFT", "gscat": "SCATTER", "gback": "REVERSE", "gwidth": "WIDTH", "gfocus": "FOCUS",
         "lkloop": "LOOP", "lkmove": "MOVE", "lkfog": "FOG", "lkout": "OUT", "csize": "SIZE", "dice": "ROLL", "restore": "RESTORE"}


def short(i):
    return NAMES.get(panel.params[i][0], panel.params[i][1].upper())
