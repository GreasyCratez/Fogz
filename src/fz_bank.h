// Written by tools/bank.py: do not edit.
#pragma once
#include "fz_params.h"
namespace fz {
struct BankValue { int id; float value; };
struct BankProgram { const char* name; int count; BankValue values[40]; };
static const BankProgram factoryBank[] = {
    {"Morning Fog", 1, {{kvolume, 0}}},
    {"Slow Echo Drift", 8, {{kmode, 0}, {kspeed, 50}, {kstart, 92}, {klength, 57.14f}, {kmix, 40}, {kage, 45}, {kwow, 30}, {kslip, 20}}},
    {"Half Speed Shadow", 7, {{kmode, 0}, {kspeed, 35.36f}, {klength, 57.14f}, {kmix, 45}, {kage, 35}, {kwow, 18}, {ktone, -10}}},
    {"Behind You", 7, {{kmode, 1}, {kspeed, -50}, {klength, 28.57f}, {kgsize, 180}, {kgdens, 60}, {kgwidth, 90}, {kmix, 45}}},
    {"Little Stutter Road", 8, {{kmode, 0}, {kspeed, 61.24f}, {klength, 14.29f}, {kwindow, 8}, {kage, 10}, {kwow, 4}, {kflutter, 0}, {kmix, 45}}},
    {"Octave Mist", 9, {{kmode, 1}, {kspeed, 35.36f}, {kgpitch, 12}, {kgsize, 220}, {kgdens, 75}, {kgspray, 45}, {kgwidth, 100}, {kgscat, 0}, {kmix, 40}}},
    {"Low Cloud", 8, {{kmode, 1}, {kspeed, 25}, {kgpitch, -12}, {kgsize, 260}, {kgdens, 70}, {kgspray, 30}, {ktone, -35}, {kmix, 45}}},
    {"Backwards Lake", 7, {{kmode, 0}, {kspeed, -35.36f}, {klength, 71.43f}, {kwindow, 220}, {kage, 40}, {kwow, 40}, {kmix, 45}}},
    {"Glass Choir", 8, {{kmode, 2}, {kspeed, 25}, {kspitch, 12}, {ksblur, 55}, {kscomb, 85}, {kchord, 5}, {kpress, 35}, {kmix, 45}}},
    {"Pine Chord", 8, {{kmode, 2}, {kspeed, 35.36f}, {kscomb, 100}, {kchord, 6}, {kkey, 9}, {ksblur, 35}, {kpress, 35}, {kmix, 50}}},
    {"Breathing Room", 6, {{kmode, 2}, {kspeed, 0}, {ksblur, 75}, {kmix, 35}, {klength, 42.86f}, {kstart, 98}}},
    {"Broken Radio Hills", 7, {{kmode, 2}, {kspeed, 50}, {ksgate, 55}, {ksshift, 90}, {ksdrift, 35}, {krate, 72}, {kmix, 50}}},
    {"Night Drive", 9, {{kmode, 1}, {kspeed, 35.36f}, {kgsize, 90}, {kgdens, 45}, {kgback, 40}, {kwander, 35}, {kpress, 35}, {ktone, -15}, {kmix, 45}}},
    {"Old Reel", 11, {{kmode, 0}, {kspeed, 50}, {kstart, 96}, {klength, 42.86f}, {kage, 85}, {kwow, 55}, {kflutter, 40}, {knoise, 30}, {kdropout, 35}, {kbias, 20}, {kmix, 70}}},
    {"Rain On The Tape", 8, {{kmode, 0}, {kspeed, 50}, {kage, 60}, {knoise, 45}, {kdropout, 75}, {kwow, 35}, {kbias, -30}, {kmix, 65}}},
    {"Crushed Morning", 7, {{kmode, 0}, {kspeed, 50}, {krate, 48}, {kpress, 60}, {kclip, 40}, {kage, 20}, {kmix, 55}}},
    {"Hold The Valley", 7, {{kmode, 2}, {kspeed, 0}, {ksblur, 30}, {ksync, 1}, {klength, 28.57f}, {kmix, 55}, {kcsize, 0}}},
    {"Slow Loop To Live In", 8, {{kmode, 0}, {kspeed, 35.36f}, {klength, 71.43f}, {kerode, 30}, {kwindow, 120}, {kcsize, 3}, {kmix, 55}, {kage, 40}}},
    {"Erosion", 8, {{kmode, 0}, {kspeed, 50}, {klength, 57.14f}, {kerode, 65}, {kcsize, 2}, {kmix, 55}, {kage, 15}, {kwow, 12}}},
    {"Scrub The Bar", 7, {{kmode, 1}, {kspeed, 0}, {kgsize, 100}, {kgdens, 70}, {kgspray, 4}, {kwander, 60}, {kmix, 60}}},
    {"Ghost Sequence", 8, {{kmode, 1}, {kspeed, -70.71f}, {klength, 57.14f}, {kgsize, 60}, {kgdens, 40}, {kgpitch, 7}, {kgscat, 8}, {kmix, 45}}},
    {"Bent: Lost Pages", 7, {{kmode, 0}, {kspeed, 50}, {klength, 57.14f}, {kb_jump, 65}, {kb_crackle, 20}, {kmix, 55}, {kbent, 1}}},
    {"Bent: Flat Battery", 6, {{kmode, 0}, {kspeed, 35.36f}, {kb_starve, 60}, {kb_xtal, 55}, {kmix, 55}, {kbent, 1}}},
    {"Bent: Rotten Memory", 7, {{kmode, 1}, {kspeed, 35.36f}, {kb_rot, 60}, {kb_ram, 1}, {kgsize, 200}, {kmix, 50}, {kbent, 1}}},
    {"Bent: Feeds On Itself", 7, {{kmode, 2}, {kspeed, 35.36f}, {kb_leak, 70}, {kb_xtal, 20}, {ksblur, 40}, {kmix, 45}, {kbent, 1}}},
};
}
