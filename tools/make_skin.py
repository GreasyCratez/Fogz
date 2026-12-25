"""The skin of Fogz: the live parts on top of the rendered instrument.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview

The pages are 3D plates baked once with Blender (tools/panel_paint.py, then tools/render_all.py -> tools/chassis/,
checked in). This script needs only Pillow + NumPy and writes skins/ (TUI.json, Q-Links.json, PNGs):

  knobs      the plate holds the knob; one film strip holds its engraved pine pointer
  window     the forest: 96 film strips bound to the 96 display parameters, one spruce each (the whole memory, oldest at
             the left); an XYPad over it sets Start (across) and Length (up)
  keys       CATCH and FREEZE (lit plate crops); two-way parameters are small latching keys
  FOG page   three sub-tabs, one per mode, the same page with that mode's four knobs; while another mode plays, the
             column says so and offers the switch
  BENT       the family's circuit board (tools/bent_board.py + tools/bent_spec.py)

Every page in vertical Q-Link columns (top knob = top control); the page lists and the parameter order come from
tools/panel.py, every position from tools/panel_geom.py.
"""
import argparse, json, math, os, sys
from pathlib import Path
from PIL import Image, ImageDraw
here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
sdk = Path(os.getenv("MPC_SDK", here.parents[2]))
sys.path.insert(0, str(sdk / "tools"))
from gen_ui import Obj, obj, entry, component_definition as comp, action, knob_filmstrip_data, overlay_component, \
    knob_overlay_data, dump_json, button_data, hit_button
import art, panel
import panel_geom as G
import bent_board, bent_spec
from knob_indent_line import indent_line_strip

ap = argparse.ArgumentParser()
ap.add_argument("params", type=Path); ap.add_argument("out", type=Path); ap.add_argument("--preview", type=Path, required=True)
args = ap.parse_args()
for path in (args.out, args.preview):
    path.mkdir(parents=True, exist_ok=True)
P = json.loads(args.params.read_text())["params"]
Q = panel.params
assert len(P) == len(Q) and all(p["name"] == q[1] for p, q in zip(P, Q)), "panel.py and the build disagree"
TABS = panel.TABS
ID = panel.ID
BYNAME = {p["name"]: p["index"] for p in P}
CHASSIS = here / "chassis"
PTR = json.loads((CHASSIS / "pointer.json").read_text())
INK = art.INK
KNOB_BOX = 72
POINTER_FRAMES = 101
VALUE_SIZE = 25


def handle(i): return "Parameter %d" % i
def rect(*v): return " ".join(str(int(round(x))) for x in v)
def argb(c): return "ff%02x%02x%02x" % tuple(c[:3])


# the forest the previews show: somebody played eight bars, the loop is the last of it, the lamp walks through
def demo_column(c):
    level = int(max(0, min(23, 9 + 7 * math.sin(c * 0.21) + 5 * math.sin(c * 0.83 + 1) + 4 * math.sin(c * 2.3))))
    if c < 12:
        level = 0
    state = 1 if 62 <= c <= 91 else 0
    if c == 78:
        state = 3
    return (state * 24 + level) / 95.0


SHOW = {ID["v%02d" % c]: demo_column(c) for c in range(panel.COLS)}


def norm(i): return SHOW.get(i, P[i]["default"])


assets = {}
defs = {"knob overlay": overlay_component("KnobOverlay", knob_overlay_data(False), "ff14241f")}
tabs, links, touch = [], [], []
ACTS = [action("Mouse Down", "Q-Link", "Data", ""), action("Double Click", "Show Overlay", "Data", "knob overlay"),
        action("Enter Pressed", "Show Overlay", "Data", "knob overlay")]


def asset(name, make):
    if name not in assets:
        assets[name] = make()
    return name


def frame_of(name, frames, v):
    im = assets[name]
    h = im.height // frames
    f = min(frames - 1, max(0, int(round(v * (frames - 1)))))
    return im.crop((0, f * h, im.width, (f + 1) * h))


def value_label(col, size, just="left"):
    return obj(("version", 1), ("textStyle", obj(("version", 1), ("font", obj(("version", 1), ("name", "Titillium Web"),
               ("style", "SemiBold"), ("height", float(size)))), ("colour", argb(col)),
               ("justification", just + " verticallyCentred"), ("case", "Original"))), ("type", "Value"), ("handleName", "Data"))


def focus(w, h):
    return entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "14ffffff"), ("outlineColour", "ff1e4236"),
                 ("backgroundInset", 1.), ("outlineThickness", 2.)), rect(0, 0, w, h), "No", "Show", "WhenFocussed")


def film(file, frames):
    return Obj([("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", file), ("numFrames", frames), ("handleName", "Data")])


def still(name, file, x, y, invalidating=None, remap=()):
    im = assets[file]
    kids.append(entry(name, "Image", obj(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", file)),
                      rect(x, y, im.width, im.height), "No", "Show", "Always", remap=remap, invalidating=invalidating))


def pointer_strip():
    c = KNOB_BOX / 2.0
    return indent_line_strip(KNOB_BOX, POINTER_FRAMES, (c, c + PTR["dy"]), (PTR["rx"], 0), (0, -PTR["ry"]), sweep=G.SWEEP,
                             rho=(0.12, 0.94), width=0.20, depth=0.8, paint=(22, 52, 42))


def live_text(x, y, h, s, size, col):
    """Preview only: roughly what the MPC's own value label will show."""
    ImageDraw.Draw(fg).text((x, y + h / 2), s, font=art.font(size * .82, "bold"), fill=col, anchor="lm")


def cell(page, i, q):
    """One control with its live value: the whole cell selects its Q-Link column, the knob's own box turns it."""
    x0, y0, x1, y1 = q
    w, h = x1 - x0, y1 - y0
    p = G.parts(page, q)
    kx, ky = p["knob"]
    wx0, wy0, wx1, wy1 = p["window"]
    toggle = G.is_toggle(i)
    box = 68 if toggle else KNOB_BOX
    bx, by = kx - x0 - box / 2, ky - y0 - box / 2
    bx, by = max(0, bx), max(0, min(h - box, by))
    key = "%s %d %d %d %d" % ("toggle" if toggle else "cell", w, h, wx0 - x0, wy0 - y0)
    if key not in defs:
        if toggle:
            asset("sw_on.png", lambda: art.switch(True)); asset("sw_off.png", lambda: art.switch(False))
            ctl = entry("key", "Button", button_data("sw_on.png", "sw_off.png", 1, 1), rect(bx, by, box, box), "No", "Show", "Always")
            acts = [action("Mouse Down", "Q-Link", "Data", "")]
        else:
            ctl = entry("knob", "Knob", knob_filmstrip_data(asset("pointer.png", pointer_strip), POINTER_FRAMES), rect(bx, by, box, box), "No", "Show", "Always")
            acts = ACTS
        defs[key] = comp(acts, [focus(w, h), ctl, entry("value", "Label", value_label(INK, VALUE_SIZE), rect(wx0 - x0 + 8, wy0 - y0, wx1 - wx0 - 10, wy1 - wy0),
                                                        "No", "Show", "Always")], "00000000")
    kids.append(entry(P[i]["name"], key, obj(("version", 1), ("handleName", "Data")), rect(x0, y0, w, h), "Yes", "Hide", "Always",
                      remap=[("Data", handle(i))]))
    touch.append((len(tabs), P[i]["name"], x0, y0, w, h))
    live_text(wx0 + 8, wy0, wy1 - wy0, P[i]["display"], VALUE_SIZE, INK)
    if toggle:
        fg.alpha_composite(assets["sw_on.png" if norm(i) >= 0.5 else "sw_off.png"], (int(x0 + bx), int(y0 + by)))
    else:
        fg.alpha_composite(frame_of("pointer.png", POINTER_FRAMES, norm(i)), (int(x0 + bx), int(y0 + by)))


def forest(glass, cw, tag):
    """The window: the morning behind the glass is painted into the page; 96 spruces and the finger pad go on top."""
    x0, y0, x1, y1 = glass
    w, h = x1 - x0, y1 - y0
    assert w == cw * panel.COLS
    back = art.morning(w, h)
    d = ImageDraw.Draw(back)
    d.text((14, 19), "EARLIER", font=art.font(22), fill=(214, 228, 226), anchor="lm")
    d.text((w - 14, 19), "NOW", font=art.font(22), fill=(255, 226, 150), anchor="rm")
    d.text((w / 2, 19), "touch:  across = Start  ·  up = Length" if cw == 10 else "the memory", font=art.font(22), fill=(214, 228, 226), anchor="mm")
    back.alpha_composite(art.glaze(w, h))
    bg.alpha_composite(back, (x0, y0))
    file = asset("forest_%s.png" % tag, lambda: art.strip(cw, h))
    frames = art.STATES * art.HEIGHTS
    for c in range(panel.COLS):
        i = ID["v%02d" % c]
        kids.append(entry("tree %d" % c, "Image", film(file, frames), rect(x0 + c * cw, y0, cw, h), "No", "Show", "Always", remap=[("Data", handle(i))]))
        fg.alpha_composite(frame_of(file, frames, norm(i)), (x0 + c * cw, y0))
    puck = asset("puck.png", art.puck)
    kids.append(entry("loop pad", "XYPad", obj(("version", 1), ("xPositionHandle", handle(ID["start"])), ("yPositionHandle", handle(ID["length"])), ("image", puck)),
                      rect(x0, y0, w, h), "No", "Show", "Always"))
    touch.append((len(tabs), "loop pad", x0, y0, w, h))
    n = assets[puck].width
    fg.alpha_composite(assets[puck], (int(x0 + norm(ID["start"]) * (w - n)), int(y0 + (1 - norm(ID["length"])) * (h - n))))


def keys():
    off = Image.open(CHASSIS / "plate_foggrn.png").convert("RGBA")
    lit = Image.open(CHASSIS / "plate_keys.png").convert("RGBA")
    for pid, title, sub in (("catch", "CATCH", "the last bar"), ("freeze", "FREEZE", "stop the tape")):
        q = G.KEYS[pid]
        on = asset("%s_on.png" % pid, lambda: art.key(lit, q, title, "holding" if pid == "catch" else "frozen", True))
        of = asset("%s_off.png" % pid, lambda: art.key(off, q, title, sub, False))
        i = ID[pid]
        kids.append(entry(pid + " key", "Button", button_data(on, of, 1, 1), rect(*q[:2], q[2] - q[0], q[3] - q[1]), "No", "Show", "Always",
                          remap=[("Data", handle(i))]))
        touch.append((len(tabs), P[i]["name"], q[0], q[1], q[2] - q[0], q[3] - q[1]))
        fg.alpha_composite(assets[of], q[:2])


def veils(page, frame):
    """The mode column belongs to this sub-tab's mode. Under another mode it is covered, with one tap back."""
    asset("hit_area.png", lambda: Image.new("RGBA", (8, 8)))
    mine = panel.FOG_MODE[page]
    m = ID["mode"]
    x0, y0, x1, _ = frame
    x0, x1 = x0 + 3, x1 - 3
    top, w, h = y0 + G.TAB_H + 4, x1 - x0, 620 - (y0 + G.TAB_H + 4)
    for other in range(3):
        if other == mine:
            continue
        file = asset("veil_%d_%d.png" % (other, mine), lambda: art.veil(w, h, panel.MODES[other].upper(), panel.MODES[mine].upper()))
        inval = ["IndexedEnabling/%d/3/%s" % (other, handle(m))]
        still("veil %d" % other, file, x0, top, invalidating=inval, remap=[("Data", handle(m))])
        kids.append(hit_button("veil %d tap" % other, mine, 3, rect(x0 + 63, top + 158, w - 126, 76), remap=[("Data", handle(m))],
                               invalidating=inval, show_invalid="Hide"))


def begin(name):
    global bg, fg, kids
    bg = Image.open(CHASSIS / ("plate_%s.png" % name.lower().replace(" ", ""))).convert("RGBA")
    assert bg.size == (G.W, G.H)
    fg = Image.new("RGBA", bg.size)
    kids = []


def qmap(groups):
    q = {13 + c - 4 * r: v for c, col in enumerate(groups) for r, v in enumerate(col)}
    return Obj(("Q-Link %d" % n, q.get(n, -1)) for n in range(1, 17))


def finish(name, groups, boxes, extra_preview=None):
    num = len(tabs)
    _, key, sub = TABS[num]
    assert TABS[num][0] == name
    file = "page_%d.png" % num
    assets[file] = bg.convert("RGB")
    tabs.append(obj(("version", 1), ("tabName", name), ("fnKeyIndex", key), ("fnKeySubIndex", sub),
                    ("componentDefinition", comp([], kids, "ffc7cdcc", bg_image=file)), ("qlinkBoundsData", boxes)))
    links.append(obj(("Tab", key + 1), ("SubTab", sub + 1), ("Bank Direction", "Column"), ("Q-Links", qmap(groups))))
    im = bg.copy(); im.alpha_composite(fg)
    im.convert("RGB").save(args.preview / ("%d-%s.png" % (num + 1, name)))
    d = ImageDraw.Draw(im)
    for b in boxes:
        x, y, w, h = map(int, b.split())
        d.rounded_rectangle((x, y, x + w, y + h), 6, outline=(230, 60, 60), width=2)
    im.convert("RGB").save(args.preview / ("%d-%s (Q-Link frames).png" % (num + 1, name)))


def page(name):
    global bg, fg, kids
    begin(name)
    cols = G.columns(name)
    if name in G.FOG_PAGES:
        forest(G.GLASS, G.COL_CW, "big")
        keys()
    elif name in G.MODE_PAGES:
        forest(G.SIDE_GLASS, 6, "side")
    groups, boxes = [], []
    for caption, (fx0, fy0, fx1, fy1), col in cols:
        for i, q in col:
            cell(name, i, q)
        groups.append([i for i, _ in col])
        boxes.append(rect(fx0 + 2, col[0][1][1] - 2, fx1 - fx0 - 4, col[-1][1][3] - col[0][1][1] + 3))
    if name in G.FOG_PAGES:
        veils(name, cols[2][1])
    finish(name, groups, boxes)


for name, _, _ in TABS:
    if name != "BENT":
        page(name)

# what MODE = Tape looks like on the FOG GRN tab (the other three columns stay live)
im = Image.open(args.preview / "1-FOG GRN.png").convert("RGBA")
cap, frame, col = G.columns("FOG GRN")[1]
kx, ky = G.parts("FOG GRN", col[3][1])["knob"]
kbox = (int(kx - KNOB_BOX / 2), int(ky - KNOB_BOX / 2))
im.paste(Image.open(CHASSIS / "plate_foggrn.png").crop((kbox[0], kbox[1], kbox[0] + KNOB_BOX, kbox[1] + KNOB_BOX)), kbox)
im.alpha_composite(frame_of("pointer.png", POINTER_FRAMES, 0.0), kbox)
wx0, wy0, wx1, wy1 = G.parts("FOG GRN", col[3][1])["window"]
im.paste(Image.open(CHASSIS / "plate_foggrn.png").crop((wx0, wy0, wx1, wy1)), (wx0, wy0))
ImageDraw.Draw(im).text((wx0 + 8, (wy0 + wy1) / 2), "Tape", font=art.font(VALUE_SIZE * .82, "bold"), fill=INK, anchor="lm")
frame = G.columns("FOG GRN")[2][1]
im.alpha_composite(assets["veil_0_1.png"], (frame[0] + 3, frame[1] + G.TAB_H + 4))
im.convert("RGB").save(args.preview / "9-FOG GRN while Tape plays.png")

# BENT: the family board
H = lambda n: handle(BYNAME[n])
bdefs, bchildren, brects = bent_board.tui_page(bent_spec.SPEC, H)
defs.update(bdefs)
bbg = bent_board.render_page(bent_spec.SPEC)
for n, im in bent_board.make_assets(bent_spec.SPEC).items():
    assets[n] = im
bg, fg, kids = bbg.convert("RGBA"), Image.new("RGBA", bbg.size), bchildren
demo = {k: (v, t) for k, (v, t) in bent_spec.DEMO.items()}
fg.alpha_composite(bent_board.page_with_widgets(bbg, bent_spec.SPEC, assets, demo))
finish("BENT", [[BYNAME[n] for n in col] for col in bent_spec.qlink_columns(bent_spec.SPEC)], brects)

# the 16 knobs in the MPC's Program mode: page one's
PROGRAM_MODE = [ids for _, ids in panel.pages["FOG GRN"]]

# ---- checks ---------------------------------------------------------------------------------------------------
for a in range(len(touch)):
    for b in range(a + 1, len(touch)):
        ta, na, ax, ay, aw, ah = touch[a]; tb, nb, bx, by, bw, bh = touch[b]
        if ta == tb and ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah:
            sys.exit("touch areas overlap on page %d: %s / %s" % (ta + 1, na, nb))
assert len(tabs) == len(TABS)

total = 0
for name, im in assets.items():
    im.save(args.out / name, optimize=True)
    total += im.width * im.height * 4
print("skin: %d images, unpacked %.1f MB" % (len(assets), total / 1e6))
strings = [obj(("key", handle(p["index"])), ("value", p["choices"])) for p in P if p["choices"] and panel.params[p["index"]][6] == "choice"]
info = obj(("version", 1), ("type", "CompleteDescription"))
tui = obj(("version", 1), ("componentDefinitions", obj(("version", 2), ("importFiles", []), ("localComponentDefinitions",
          [obj(("key", k), ("value", v)) for k, v in defs.items()]))), ("replacementStrings", strings), ("info", info), ("tabs", tabs))
q = obj(("version", 4), ("info", info), ("Screen Mode Q-Links", obj(("version", 4), ("map", links))),
        ("Program Mode Q-Links", qmap(PROGRAM_MODE)))
for fn, data in (("TUI", obj(("pageData", tui))), ("Q-Links", q)):
    (args.out / (fn + ".json")).write_text(dump_json(data) + "\n", encoding="utf8")
