"""One ordered contract for Fogz: the parameter list (order and ids are permanent once released), which page and
Q-Link column each parameter is on, and src/fz_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/fz_params.h and refreshes plugin.json
"""
import json, pathlib

VERSION = "0.1.0"
UID = "Fogz"
DESCRIPTION = ("Get lost inside the last half minute. Everything you play is held in a 32-second memory: loop a stretch of it, "
               "walk it at any speed from four times backwards to four times forwards, stand perfectly still, and hear it as worn "
               "tape, as a cloud of grains or as a frozen spectrum pulled into a chord. CATCH grabs the last bar in time with the "
               "song. A BENT page breaks the memory.")
root = pathlib.Path(__file__).resolve().parents[1]

MODES = ["Tape", "Grain", "Spectrum"]
OFFON = ["Off", "On"]
SYNC = ["Free", "Sync"]
SNAP = ["Free", "Octaves", "Fifths"]
CSIZE = ["1 Beat", "2 Beats", "1 Bar", "2 Bars", "4 Bars"]
KEYS = ["C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"]
CHORDS = ["Octaves", "Fifths", "Major", "Minor", "Sus 4", "Major 7", "Minor 7", "Add 9", "Penta", "Dorian"]
RAM = ["16 Bit", "12 Bit", "8 Bit"]
COLS = 96                       # picture columns

pages = {}      # page -> list of columns, each (caption, [parameter indices])
params = []     # (id, name, default, lo, hi, unit, kind, choices, decimals)
ID = {}


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    ID[id] = len(params)
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, index, 0, len(opts) - 1, "", "choice", opts)


add("volume", "Volume", 0, -40, 6, "dB", dec=1)          # parameter 0: the MPC nudges it on every load
add("mix", "Mix", 50)
choice("mode", "Mode", MODES, 1)
add("speed", "Speed", 35.36, -100, 100, "")               # -4x..+4x on a square law: +-35.36 = 0.5x, +-50 = 1x
add("start", "Start", 100, 0, 100, "")                    # where the loop's right edge is: 100 = now, 0 = the oldest
add("length", "Length", 57.14, 0, 100, "")                # free: 20 ms .. 30 s; synced: 1/16 .. 8 bars
choice("sync", "Sync", SYNC, 1)
add("slip", "Slip", 0)
add("window", "Window", 40, 1, 500, "ms", "log")
add("wander", "Wander", 0)
choice("snap", "Snap", SNAP, 0)
add("rate", "Rate", 100)                                  # sample-rate fog: 100 = clear
add("press", "Press", 0)
add("erode", "Erode", 0)
add("tone", "Tone", 0, -100, 100, "")
add("clip", "Clip", 0)
choice("freeze", "Freeze", OFFON, 0)
choice("catch", "Catch", OFFON, 0)
choice("csize", "Catch Size", CSIZE, 2)
choice("restore", "Restore", OFFON, 0)                    # one tap: gives an eroded loop back
add("glide", "Glide", 12)
add("age", "Age", 30)
add("wow", "Wow", 20)
add("flutter", "Flutter", 12)
add("noise", "Noise", 0)
add("bias", "Bias", 0, -100, 100, "")
add("dropout", "Dropout", 0)
add("gpitch", "Grain Pitch", 0, -24, 24, "st", "int")
add("gsize", "Grain Size", 140, 20, 500, "ms", "log")
add("gdens", "Density", 55)
add("gspray", "Spray", 15)
add("gscat", "Scatter", 0)
add("gback", "Backwards", 0)
add("gwidth", "Width", 60)
add("gfocus", "Focus", 0)
add("spitch", "Spec Pitch", 0, -24, 24, "st", "int")
add("sblur", "Blur", 20)
add("sgate", "Gate", 0)
add("scomb", "Comb", 0)
add("sdrift", "Drift", 0)
add("sshift", "Shift", 0, -500, 500, "Hz", "int")
choice("key", "Key", KEYS, 0)
choice("chord", "Chord", CHORDS, 2)
choice("dice", "Dice", OFFON, 0)
choice("lkloop", "Lock Loop", OFFON, 0)
choice("lkmove", "Lock Move", OFFON, 0)
choice("lkfog", "Lock Fog", OFFON, 0)
choice("lkout", "Lock Out", OFFON, 0)
# BENT: the eight house bends. Bend at Off = every one of them ignored.
add("b_jump", "Jump", 0)
add("b_xtal", "Xtal", 0)
add("b_rot", "Bit Rot", 0)
add("b_leak", "Leak", 0)
add("b_starve", "Starve", 0)
add("b_crackle", "Crackle", 0)
choice("b_ram", "RAM", RAM, 0)
choice("bent", "Bend", OFFON, 0)
SOUND = len(params)             # programs set these; everything after is for the picture only
for i in range(COLS):
    add("v%02d" % i, "Pic %d" % (i + 1), 0, 0, 1, "")


def column(page, caption, ids):
    pages.setdefault(page, []).append((caption, [ID[i] for i in ids]))


FOG = {"FOG GRN": ("GRAIN", ["gpitch", "gsize", "gdens", "gspray"]),
       "FOG TAPE": ("TAPE", ["age", "wow", "noise", "dropout"]),
       "FOG SPEC": ("SPECTRUM", ["spitch", "sblur", "sgate", "scomb"])}
FOG_MODE = {"FOG GRN": 1, "FOG TAPE": 0, "FOG SPEC": 2}
for page, (cap, ids) in FOG.items():
    column(page, "LOOP", ["start", "length", "slip", "window"])
    column(page, "MOVE", ["speed", "wander", "snap", "mode"])
    column(page, cap, ids)
    column(page, "OUT", ["rate", "press", "erode", "mix"])
column("TAPE", "REEL", ["age", "wow", "flutter", "noise"])
column("TAPE", "HEAD", ["bias", "dropout", "glide", "restore"])
column("GRAIN", "GRAINS", ["gpitch", "gsize", "gdens", "gspray"])
column("GRAIN", "SCATTER", ["gscat", "gback", "gwidth", "gfocus"])
column("SPECTRUM", "SPECTRUM", ["spitch", "sblur", "sgate", "scomb"])
column("SPECTRUM", "HARMONY", ["sdrift", "sshift", "key", "chord"])
column("MORE", "OUTPUT", ["volume", "tone", "clip"])
column("MORE", "CATCH", ["sync", "csize", "freeze", "catch"])
column("MORE", "DICE", ["dice"])
column("MORE", "LOCKS", ["lkloop", "lkmove", "lkfog", "lkout"])
column("BENT", "THE HEAD", ["b_jump", "b_xtal", "b_rot", "b_leak"])
column("BENT", "THE BOARD", ["b_starve", "b_crackle", "b_ram", "bent"])

assert len({p[0] for p in params}) == len(params) and len({p[1] for p in params}) == len(params)
# tab name, function key, sub-tab
TABS = [("FOG GRN", 0, 0), ("FOG TAPE", 0, 1), ("FOG SPEC", 0, 2), ("TAPE", 1, 0), ("GRAIN", 2, 0), ("SPECTRUM", 3, 0), ("MORE", 4, 0), ("BENT", 5, 0)]
KNOBS = [("speed", "Speed"), ("length", "Length"), ("mix", "Mix")]
SHIFT = [("mode", "Mode"), ("start", "Start"), ("freeze", "Freeze")]


def generate():
    path = root / "plugin.json"
    p = json.loads(path.read_text()) if path.exists() else {}
    kn = lambda l: [{"parameter": ID[i], "label": t} for i, t in l]
    p.update({"name": "Fogz", "manufacturer": "GreasyCratez", "author": "GreasyCratez", "version": VERSION, "sdk-version": "1.2", "format": "vst2",
              "kind": "effect", "uid": UID, "numInputs": 2, "numOutputs": 2, "category": "Effect", "shortName": "FOGZ",
              "knobs": kn(KNOBS), "shiftKnobs": kn(SHIFT),
              "file32": "VST/fogz-arm32.so", "file64": "VST/fogz-arm64.so", "description": DESCRIPTION,
              "url": "https://greasy.wtf/cratez", "license": "MIT"})
    path.write_text(json.dumps(p, indent=2) + "\n")
    enum = ", ".join("k" + a[0] for a in params[:SOUND])
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "#include <cstdio>", "namespace fz {", "enum Param { " + enum + ", kPic, kPicEnd = kPic + %d, Count = kPicEnd };" % COLS,
           "constexpr int kSound = kPic, COLS = %d;" % COLS,
           "inline mpc::Param descriptor(int i) {",
           '    if (i >= kPic) { char id[8], nm[12]; std::snprintf(id, 8, "v%02d", i - kPic); std::snprintf(nm, 12, "Pic %d", i - kPic + 1); auto p = mpc::floatParam(id, nm, 0, 1, 0, "", 0); p.automatable = false; return p; }',
           "    switch (i) {"]
    for i, (id, name, v, lo, hi, u, k, c, dec) in enumerate(params[:SOUND]):
        a = '%s,%s,%s,""' % (lo, hi, v)                       # the unit is part of the value's text (unitOf), so no host shows it twice
        if k in ("float", "log"):
            a += ",%d" % (dec if id not in ("speed", "start", "length") else 2)
        if k == "choice":
            a = "{" + ",".join(json.dumps(t) for t in c) + "}," + str(v)
        src.append('    case %d: return mpc::%sParam("%s","%s",%s);' % (i, k, id, name, a))
    (root / "src/fz_params.h").write_text("\n".join(src + ["    default: return {};", "    }", "}",
        "constexpr const char* unitOf[] = {" + ",".join('"%s"' % p[5] for p in params[:SOUND]) + "};", "}"]) + "\n")
    print("panel: %d parameters (%d sound + %d display), %d tabs" % (len(params), SOUND, COLS, len(TABS)))


if __name__ == "__main__":
    generate()
