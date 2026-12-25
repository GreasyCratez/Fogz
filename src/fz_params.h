// Written by tools/panel.py: do not edit. The order and the ids are permanent.
#pragma once
#include "mpc_plugin.h"
#include <cstdio>
namespace fz {
enum Param { kvolume, kmix, kmode, kspeed, kstart, klength, ksync, kslip, kwindow, kwander, ksnap, krate, kpress, kerode, ktone, kclip, kfreeze, kcatch, kcsize, krestore, kglide, kage, kwow, kflutter, knoise, kbias, kdropout, kgpitch, kgsize, kgdens, kgspray, kgscat, kgback, kgwidth, kgfocus, kspitch, ksblur, ksgate, kscomb, ksdrift, ksshift, kkey, kchord, kdice, klkloop, klkmove, klkfog, klkout, kb_jump, kb_xtal, kb_rot, kb_leak, kb_starve, kb_crackle, kb_ram, kbent, kPic, kPicEnd = kPic + 96, Count = kPicEnd };
constexpr int kSound = kPic, COLS = 96;
inline mpc::Param descriptor(int i) {
    if (i >= kPic) { char id[8], nm[12]; std::snprintf(id, 8, "v%02d", i - kPic); std::snprintf(nm, 12, "Pic %d", i - kPic + 1); auto p = mpc::floatParam(id, nm, 0, 1, 0, "", 0); p.automatable = false; return p; }
    switch (i) {
    case 0: return mpc::floatParam("volume","Volume",-40,6,0,"",1);
    case 1: return mpc::floatParam("mix","Mix",0,100,50,"",0);
    case 2: return mpc::choiceParam("mode","Mode",{"Tape","Grain","Spectrum"},1);
    case 3: return mpc::floatParam("speed","Speed",-100,100,35.36,"",2);
    case 4: return mpc::floatParam("start","Start",0,100,100,"",2);
    case 5: return mpc::floatParam("length","Length",0,100,57.14,"",2);
    case 6: return mpc::choiceParam("sync","Sync",{"Free","Sync"},1);
    case 7: return mpc::floatParam("slip","Slip",0,100,0,"",0);
    case 8: return mpc::logParam("window","Window",1,500,40,"",0);
    case 9: return mpc::floatParam("wander","Wander",0,100,0,"",0);
    case 10: return mpc::choiceParam("snap","Snap",{"Free","Octaves","Fifths"},0);
    case 11: return mpc::floatParam("rate","Rate",0,100,100,"",0);
    case 12: return mpc::floatParam("press","Press",0,100,0,"",0);
    case 13: return mpc::floatParam("erode","Erode",0,100,0,"",0);
    case 14: return mpc::floatParam("tone","Tone",-100,100,0,"",0);
    case 15: return mpc::floatParam("clip","Clip",0,100,0,"",0);
    case 16: return mpc::choiceParam("freeze","Freeze",{"Off","On"},0);
    case 17: return mpc::choiceParam("catch","Catch",{"Off","On"},0);
    case 18: return mpc::choiceParam("csize","Catch Size",{"1 Beat","2 Beats","1 Bar","2 Bars","4 Bars"},2);
    case 19: return mpc::choiceParam("restore","Restore",{"Off","On"},0);
    case 20: return mpc::floatParam("glide","Glide",0,100,12,"",0);
    case 21: return mpc::floatParam("age","Age",0,100,30,"",0);
    case 22: return mpc::floatParam("wow","Wow",0,100,20,"",0);
    case 23: return mpc::floatParam("flutter","Flutter",0,100,12,"",0);
    case 24: return mpc::floatParam("noise","Noise",0,100,0,"",0);
    case 25: return mpc::floatParam("bias","Bias",-100,100,0,"",0);
    case 26: return mpc::floatParam("dropout","Dropout",0,100,0,"",0);
    case 27: return mpc::intParam("gpitch","Grain Pitch",-24,24,0,"");
    case 28: return mpc::logParam("gsize","Grain Size",20,500,140,"",0);
    case 29: return mpc::floatParam("gdens","Density",0,100,55,"",0);
    case 30: return mpc::floatParam("gspray","Spray",0,100,15,"",0);
    case 31: return mpc::floatParam("gscat","Scatter",0,100,0,"",0);
    case 32: return mpc::floatParam("gback","Backwards",0,100,0,"",0);
    case 33: return mpc::floatParam("gwidth","Width",0,100,60,"",0);
    case 34: return mpc::floatParam("gfocus","Focus",0,100,0,"",0);
    case 35: return mpc::intParam("spitch","Spec Pitch",-24,24,0,"");
    case 36: return mpc::floatParam("sblur","Blur",0,100,20,"",0);
    case 37: return mpc::floatParam("sgate","Gate",0,100,0,"",0);
    case 38: return mpc::floatParam("scomb","Comb",0,100,0,"",0);
    case 39: return mpc::floatParam("sdrift","Drift",0,100,0,"",0);
    case 40: return mpc::intParam("sshift","Shift",-500,500,0,"");
    case 41: return mpc::choiceParam("key","Key",{"C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B"},0);
    case 42: return mpc::choiceParam("chord","Chord",{"Octaves","Fifths","Major","Minor","Sus 4","Major 7","Minor 7","Add 9","Penta","Dorian"},2);
    case 43: return mpc::choiceParam("dice","Dice",{"Off","On"},0);
    case 44: return mpc::choiceParam("lkloop","Lock Loop",{"Off","On"},0);
    case 45: return mpc::choiceParam("lkmove","Lock Move",{"Off","On"},0);
    case 46: return mpc::choiceParam("lkfog","Lock Fog",{"Off","On"},0);
    case 47: return mpc::choiceParam("lkout","Lock Out",{"Off","On"},0);
    case 48: return mpc::floatParam("b_jump","Jump",0,100,0,"",0);
    case 49: return mpc::floatParam("b_xtal","Xtal",0,100,0,"",0);
    case 50: return mpc::floatParam("b_rot","Bit Rot",0,100,0,"",0);
    case 51: return mpc::floatParam("b_leak","Leak",0,100,0,"",0);
    case 52: return mpc::floatParam("b_starve","Starve",0,100,0,"",0);
    case 53: return mpc::floatParam("b_crackle","Crackle",0,100,0,"",0);
    case 54: return mpc::choiceParam("b_ram","RAM",{"16 Bit","12 Bit","8 Bit"},0);
    case 55: return mpc::choiceParam("bent","Bend",{"Off","On"},0);
    default: return {};
    }
}
constexpr const char* unitOf[] = {"dB","%","","","","","","%","ms","%","","%","%","%","","%","","","","","%","%","%","%","%","","%","st","ms","%","%","%","%","%","%","st","%","%","%","%","Hz","","","","","","","","%","%","%","%","%","%","",""};
}
