"""Fogz factory programs: the source of truth. Writes src/fz_bank.h.

    python tools/bank.py

A program is a name plus the parameters that differ from the defaults (ids from tools/panel.py; a choice may be given by its
name). Names are moods and uses, never brands. Program 0 is the default sound: all six Knob FX knobs do something there.
"""
import pathlib
import panel

root = pathlib.Path(__file__).resolve().parents[1]
RAW = {0.25: 25.0, 0.5: 35.36, 1.0: 50.0, 1.5: 61.24, 2.0: 70.71, 4.0: 100.0, 0.0: 0.0}


def spd(x):
    return -spd(-x) if x < 0 else RAW.get(x, round(50 * x ** 0.5, 2))


def P(name, **kw):
    out = {}
    for k, x in kw.items():
        assert k in panel.ID and panel.ID[k] < panel.SOUND, (name, k)
        p = panel.params[panel.ID[k]]
        if k == "speed":
            x = spd(x)
        if isinstance(x, str):
            assert p[6] == "choice" and x in p[7], (name, k, x)
            x = p[7].index(x)
        assert p[3] <= x <= p[4], (name, k, x)
        out[k] = x
    assert len(name) <= 24 and len(out) <= 40, name
    return name, out


ONE, BAR, TWO, FOUR, EIGHTH, QUARTER, HALF = 57.14, 57.14, 71.43, 85.71, 14.29, 28.57, 42.86
BENT = dict(bent="On")

PROGRAMS = [
    P("Morning Fog"),                                                            # grain, half speed, one bar back
    # ---- live: it follows what you play ----
    P("Slow Echo Drift", mode="Tape", speed=1.0, start=92, length=BAR, mix=40, age=45, wow=30, slip=20),
    P("Half Speed Shadow", mode="Tape", speed=0.5, length=BAR, mix=45, age=35, wow=18, tone=-10),
    P("Behind You", mode="Grain", speed=-1.0, length=QUARTER, gsize=180, gdens=60, gwidth=90, mix=45),
    P("Little Stutter Road", mode="Tape", speed=1.5, length=EIGHTH, window=8, age=10, wow=4, flutter=0, mix=45),
    P("Octave Mist", mode="Grain", speed=0.5, gpitch=12, gsize=220, gdens=75, gspray=45, gwidth=100, gscat=0, mix=40),
    P("Low Cloud", mode="Grain", speed=0.25, gpitch=-12, gsize=260, gdens=70, gspray=30, tone=-35, mix=45),
    P("Backwards Lake", mode="Tape", speed=-0.5, length=TWO, window=220, age=40, wow=40, mix=45),
    P("Glass Choir", mode="Spectrum", speed=0.25, spitch=12, sblur=55, scomb=85, chord="Major 7", press=35, mix=45),
    P("Pine Chord", mode="Spectrum", speed=0.5, scomb=100, chord="Minor 7", key="A", sblur=35, press=35, mix=50),
    P("Breathing Room", mode="Spectrum", speed=0.0, sblur=75, mix=35, length=HALF, start=98),
    P("Broken Radio Hills", mode="Spectrum", speed=1.0, sgate=55, sshift=90, sdrift=35, rate=72, mix=50),
    P("Night Drive", mode="Grain", speed=0.5, gsize=90, gdens=45, gback=40, wander=35, press=35, tone=-15, mix=45),
    # ---- worn ----
    P("Old Reel", mode="Tape", speed=1.0, start=96, length=HALF, age=85, wow=55, flutter=40, noise=30, dropout=35, bias=20, mix=70),
    P("Rain On The Tape", mode="Tape", speed=1.0, age=60, noise=45, dropout=75, wow=35, bias=-30, mix=65),
    P("Crushed Morning", mode="Tape", speed=1.0, rate=48, press=60, clip=40, age=20, mix=55),
    # ---- catch and freeze: press CATCH or FREEZE to hold ----
    P("Hold The Valley", mode="Spectrum", speed=0.0, sblur=30, sync="Sync", length=QUARTER, mix=55, csize="1 Beat"),
    P("Slow Loop To Live In", mode="Tape", speed=0.5, length=TWO, erode=30, window=120, csize="2 Bars", mix=55, age=40),
    P("Erosion", mode="Tape", speed=1.0, length=BAR, erode=65, csize="1 Bar", mix=55, age=15, wow=12),
    P("Scrub The Bar", mode="Grain", speed=0.0, gsize=100, gdens=70, gspray=4, wander=60, mix=60),
    P("Ghost Sequence", mode="Grain", speed=-2.0, length=BAR, gsize=60, gdens=40, gpitch=7, gscat=8, mix=45),
    # ---- bent ----
    P("Bent: Lost Pages", mode="Tape", speed=1.0, length=BAR, b_jump=65, b_crackle=20, mix=55, **BENT),
    P("Bent: Flat Battery", mode="Tape", speed=0.5, b_starve=60, b_xtal=55, mix=55, **BENT),
    P("Bent: Rotten Memory", mode="Grain", speed=0.5, b_rot=60, b_ram="12 Bit", gsize=200, mix=50, **BENT),
    P("Bent: Feeds On Itself", mode="Spectrum", speed=0.5, b_leak=70, b_xtal=20, sblur=40, mix=45, **BENT),
]


def main():
    names = [n for n, _ in PROGRAMS]
    assert len(set(names)) == len(names)
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "fz_params.h"', "namespace fz {",
           "struct BankValue { int id; float value; };", "struct BankProgram { const char* name; int count; BankValue values[40]; };",
           "static const BankProgram factoryBank[] = {"]
    for name, v in PROGRAMS:
        v = v or {"volume": 0}
        out.append('    {"%s", %d, {%s}},' % (name, len(v), ", ".join("{k%s, %s}" % (k, ("%gf" % x) if x != int(x) else "%d" % x) for k, x in v.items())))
    (root / "src/fz_bank.h").write_text("\n".join(out + ["};", "}"]) + "\n")
    print("bank: %d programs" % len(PROGRAMS))


if __name__ == "__main__":
    main()
