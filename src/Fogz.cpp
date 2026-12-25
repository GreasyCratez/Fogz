// GreasyCratez Fogz: get lost inside the last half minute. Everything that comes in is held in a memory; a loop of it is
// played as worn tape, as grains or as a frozen spectrum, at any speed from -4x to +4x, standing still included.
//
// SPDX-License-Identifier: MIT
//
// Files: src/fz_engine.h (the audio; signal flow at its top), src/fz_spectrum.h (the phase vocoder), src/fz_dsp.h (maths
// and the memory), src/fz_bank.h (programs, written by tools/bank.py), src/fz_params.h (the list, written by
// tools/panel.py; never reorder it).
//
// This file turns parameters into engine settings once a block, mixes dry and wet, runs the two one-shot keys (Dice and
// Restore) and draws the picture: 96 display values (the memory as a ridge in fog), at most 24 changes 12 times a second,
// nothing in the two seconds after a load. No threads, no allocation, no locks or I/O in process().
#include "fz_engine.h"
#include "fz_bank.h"
#include "gc_preset_report.h"

#include <atomic>

using namespace fz;

class Fogz : public mpc::Plugin {
  public:
    Engine eng;
  private:
    std::atomic<bool> clearFlag{true};
    std::atomic<float> wanted{44100};
    std::atomic<float> lenShown{2.0f}, bpmShown{120}, barShown{4};
    float sr = 0, volume = -1, mixNow = -1;
    double freeBeat = 0;
    int quiet = 0, tick = 0, next = 0, shown[COLS];
    bool diceWas = false, restoreWas = false;
    Rng dice;

    static mpc::PluginInfo info() {
        mpc::PluginInfo i;
        i.name = "Fogz"; i.vendor = "GreasyCratez"; i.uniqueId = MPC_FOURCC('F', 'o', 'g', 'z');
        i.version = 1000;                               // 0.1.0
        i.isInstrument = false; i.numInputs = 2; i.numOutputs = 2; i.wantsMidi = false; i.sendsMidi = false;
        i.tailSamples = 0;
        return i;
    }
    static int pick(float x, int n) { return std::min(n - 1, std::max(0, int(x + 0.5f))); }
    static float db(float x) { return std::pow(10.0f, x / 20.0f); }
    void say(int index, float value) { set(index, value); notifyHostParameterChanged(index); }

  public:
    // the Speed knob: a square law (half turn = 1x), optionally snapped
    static float speedOf(float raw, int snap) {
        const float x = raw / 50.0f;
        float s = x * std::fabs(x);
        const float a = std::fabs(s);
        static const float oct[] = {0, 0.25f, 0.5f, 1, 2, 4}, fifth[] = {0, 0.5f, 2.0f / 3, 1, 1.5f, 2, 3, 4};
        if (snap == 1 || snap == 2) {
            const float* t = snap == 1 ? oct : fifth; const int n = snap == 1 ? 6 : 8;
            float best = 0; for (int i = 1; i < n; i++) if (std::fabs(a - t[i]) < std::fabs(a - best)) best = t[i];
            return s < 0 ? -best : best;
        }
        for (float d : {0.0f, 0.5f, 1.0f, 2.0f})                        // a soft detent on the speeds worth finding
            if (std::fabs(a - d) < 0.006f + 0.014f * d) return s < 0 ? -d : d;
        return s;
    }

  private:
    void derive(const float* p) {
        Ctl& c = eng.c;
        c.sr = sr;
        c.mode = pick(p[kmode], 3);
        c.speed = speedOf(p[kspeed], pick(p[ksnap], 3));
        c.start = p[kstart] * 0.01f; c.length = p[klength] * 0.01f; c.sync = pick(p[ksync], 2) == 1;
        c.slip = p[kslip] * 0.01f; c.window = p[kwindow]; c.wander = p[kwander] * 0.01f;
        c.rate = p[krate] * 0.01f; c.press = p[kpress] * 0.01f; c.erode = p[kerode] * 0.01f; c.tone = p[ktone] * 0.01f; c.clip = p[kclip] * 0.01f;
        c.freeze = pick(p[kfreeze], 2) == 1; c.grab = pick(p[kcatch], 2) == 1; c.csize = pick(p[kcsize], 5);
        c.glide = p[kglide] * 0.01f; c.age = p[kage] * 0.01f; c.wow = p[kwow] * 0.01f; c.flutter = p[kflutter] * 0.01f;
        c.noise = p[knoise] * 0.01f; c.bias = p[kbias] * 0.01f; c.dropout = p[kdropout] * 0.01f;
        c.gpitch = std::floor(p[kgpitch] + 0.5f); c.gsize = p[kgsize]; c.gdens = p[kgdens] * 0.01f; c.gspray = p[kgspray] * 0.01f;
        c.gscat = p[kgscat] * 0.01f; c.gback = p[kgback] * 0.01f; c.gwidth = p[kgwidth] * 0.01f; c.gfocus = p[kgfocus] * 0.01f;
        c.spitch = std::floor(p[kspitch] + 0.5f); c.sblur = p[ksblur] * 0.01f; c.sgate = p[ksgate] * 0.01f; c.scomb = p[kscomb] * 0.01f;
        c.sdrift = p[ksdrift] * 0.01f; c.sshift = std::floor(p[ksshift] + 0.5f); c.key = pick(p[kkey], 12); c.chord = pick(p[kchord], 10);
        c.bent = pick(p[kbent], 2) == 1;
        c.jump = p[kb_jump] * 0.01f; c.xtal = p[kb_xtal] * 0.01f; c.rot = p[kb_rot] * 0.01f; c.leak = p[kb_leak] * 0.01f;
        c.starve = p[kb_starve] * 0.01f; c.crackle = p[kb_crackle] * 0.01f; c.ram = pick(p[kb_ram], 3);
    }

    // DICE: every column that is not locked gets new, musical settings. Volume, Mix, Freeze and Catch are left alone.
    void roll() {
        auto u = [&](float lo, float hi) { return std::floor(lo + (hi - lo) * dice.next() + 0.5f); };
        auto some = [&](float chance, float lo, float hi) { return dice.next() < chance ? u(lo, hi) : 0.0f; };
        if (get(klkloop) < 0.5f) {
            say(kstart, u(55, 100)); say(klength, u(30, 85)); say(kslip, some(0.4f, 5, 60)); say(kwindow, u(10, 160));
        }
        if (get(klkmove) < 0.5f) {
            static const float raw[] = {35.36f, 50, 25, -50, -35.36f, 70.71f, 0, 35.36f, 25};
            say(kspeed, raw[int(dice.next() * 8.99f)]); say(kwander, some(0.4f, 5, 50)); say(ksnap, 0); say(kmode, u(0, 2));
        }
        if (get(klkfog) < 0.5f) {
            say(kage, u(10, 80)); say(kwow, u(0, 60)); say(kflutter, u(0, 40)); say(knoise, some(0.4f, 5, 40)); say(kbias, u(-40, 50)); say(kdropout, some(0.35f, 5, 50));
            static const float st[] = {0, 0, 0, 12, -12, 7, -5, 0};
            say(kgpitch, st[int(dice.next() * 7.99f)]); say(kgsize, u(50, 350)); say(kgdens, u(30, 90)); say(kgspray, u(0, 60));
            say(kgscat, some(0.3f, 5, 60)); say(kgback, some(0.35f, 20, 100)); say(kgwidth, u(30, 100)); say(kgfocus, some(0.3f, 20, 70));
            say(kspitch, st[int(dice.next() * 7.99f)]); say(ksblur, u(0, 80)); say(ksgate, some(0.35f, 20, 70)); say(kscomb, some(0.5f, 40, 100));
            say(ksdrift, some(0.35f, 10, 60)); say(ksshift, some(0.15f, -120, 120)); say(kchord, u(0, 9));
        }
        if (get(klkout) < 0.5f) {
            say(krate, dice.next() < 0.25f ? u(45, 90) : 100); say(kpress, some(0.4f, 15, 60)); say(kerode, some(0.4f, 10, 50)); say(ktone, u(-35, 30)); say(kclip, some(0.25f, 10, 45));
        }
    }

    void picture(int frames) {
        if (quiet > 0) { quiet -= frames; return; }
        if ((tick -= frames) > 0) return;
        tick = int(sr / 12);
        int sent = 0;
        for (int k = 0; k < COLS && sent < 24; k++) {
            const int col = (next + k) % COLS;
            const int f = eng.picture(col);
            if (f == shown[col]) continue;
            shown[col] = f; sent++;
            set(kPic + col, f / float(FRAMES - 1));
            notifyHostParameterChanged(kPic + col);
        }
        next = (next + 24) % COLS;
    }

  public:
    Fogz() : mpc::Plugin(info()) {
        sine();
        eng.prepare(48000);
        std::array<float, Count> seed{};
        for (int j = 0; j < Count; j++) { auto d = descriptor(j); addParam(d); seed[size_t(j)] = d.def; }
        for (const auto& pr : factoryBank) {
            std::array<float, Count> p = seed;
            for (int j = 0; j < pr.count; j++) p[size_t(pr.values[j].id)] = pr.values[j].value;
            addProgram(pr.name, std::vector<float>(p.begin(), p.begin() + kSound));     // programs leave the picture alone
        }
        for (int& s : shown) s = -1;
    }
    // the host may call these while the audio runs: they only raise flags (every buffer was made in the constructor)
    void prepare(double rate, int) override { wanted.store(rate >= 16000 && rate <= 192000 ? float(rate) : 44100.0f, std::memory_order_release); reset(); }
    void reset() override { clearFlag.store(true, std::memory_order_release); }

    bool formatValue(int index, float value, std::string& out) override {
        if (index >= kPic) { out.clear(); return true; }
        char b[32];
        const int v = int(std::floor(value + 0.5f));
        const float rate = wanted.load(std::memory_order_relaxed);
        switch (index) {
        case kspeed: { const float s = speedOf(value, pick(get(ksnap), 3)); std::snprintf(b, sizeof b, "%.2fx", s == 0 ? 0.0f : s); out = b; return true; }
        case klength: {
            const float x = value * 0.01f;
            if (get(ksync) > 0.5f) { static const char* const n[] = {"1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars", "8 Bars"}; out = n[pick(x * 7, 8)]; return true; }
            const double s = 0.02 * std::pow(1500.0, double(x));
            if (s < 0.9995) std::snprintf(b, sizeof b, "%.0f ms", s * 1000); else std::snprintf(b, sizeof b, "%.1f s", std::min(30.0, s));
            out = b; return true;
        }
        case kstart: {
            const float back = (1 - value * 0.01f) * std::max(0.0f, 30.0f - lenShown.load(std::memory_order_relaxed));
            if (back < 0.05f) { out = "Now"; return true; }
            std::snprintf(b, sizeof b, "-%.1f s", back); out = b; return true;
        }
        case krate: {
            if (value >= 99.5f) { out = "Clear"; return true; }
            const float hz = 700.0f * std::pow(rate / 700.0f, clampf(value * 0.01f, 0, 1));
            std::snprintf(b, sizeof b, "%.1f kHz", hz * 0.001f); out = b; return true;
        }
        case ktone: if (!v) out = "Flat"; else { std::snprintf(b, sizeof b, "%s %d", v < 0 ? "Dark" : "Bright", std::abs(v)); out = b; } return true;
        case kbias: if (!v) out = "Set"; else { std::snprintf(b, sizeof b, "%s %d", v < 0 ? "Under" : "Over", std::abs(v)); out = b; } return true;
        case kgpitch: case kspitch: std::snprintf(b, sizeof b, v ? "%+d st" : "0 st", v); out = b; return true;
        case ksshift: std::snprintf(b, sizeof b, v ? "%+d Hz" : "0 Hz", v); out = b; return true;
        default: break;
        }
        const std::string u = unitOf[index];
        if (u.empty()) return false;
        out = param(index).display(value) + " " + u;
        return true;
    }

    void process(mpc::ProcessContext& ctx) override {
        if (ctx.numOutputs < 1 || ctx.numInputs < 1 || ctx.numFrames < 1) return;
        const float rate = wanted.load(std::memory_order_acquire);
        const bool fresh = rate != sr;
        if (fresh) sr = rate;
        float p[kSound];
        for (int j = 0; j < kSound; j++) { const float x = get(j); p[j] = std::isfinite(x) ? x : param(j).def; }
        const bool d = p[kdice] > 0.5f, r = p[krestore] > 0.5f;
        const bool wipe = clearFlag.exchange(false, std::memory_order_acq_rel) || fresh;
        if (wipe) { diceWas = d; restoreWas = r; }
        if (d && !diceWas) { roll(); say(kdice, 0); for (int j = 0; j < kSound; j++) p[j] = get(j); }
        if (r && !restoreWas) { eng.wear = 0; eng.passes = 0; say(krestore, 0); }
        diceWas = d; restoreWas = r;

        float bpm = float(ctx.transport.bpm);
        if (!ctx.transport.tempoValid || !(bpm >= 20 && bpm <= 400)) bpm = 120;
        Ctl& c = eng.c;
        c.bpm = bpm;
        const bool song = ctx.transport.playing && ctx.transport.ppqValid && std::isfinite(ctx.transport.ppqPos);
        c.ppqValid = song; c.playing = song;
        c.ppq = song ? ctx.transport.ppqPos : freeBeat;
        c.barStart = song && std::isfinite(ctx.transport.barStartPpq) ? ctx.transport.barStartPpq : 0;
        const int num = ctx.transport.timeSigNumerator, den = ctx.transport.timeSigDenominator;
        c.beatsPerBar = num > 0 && den > 0 && num <= 32 ? 4.0f * num / den : 4.0f;
        derive(p);
        if (fresh) eng.prepare(sr);
        else if (wipe) eng.clear();
        if (wipe) { volume = mixNow = -1; quiet = int(2 * sr); tick = 0; for (int& s : shown) s = -1; }

        const float vol = std::fabs(p[kvolume]) < 0.01f ? 1.0f : db(p[kvolume]), mix = clampf(p[kmix] * 0.01f, 0, 1);
        if (volume < 0) { volume = vol; mixNow = mix; }
        const float* inL = ctx.inputs[0]; const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : inL;
        float* outL = ctx.outputs[0]; float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;
        const double per = bpm / (60.0 * sr);
        const double ppq0 = c.ppq;
        for (int done = 0; done < ctx.numFrames;) {
            const int n = std::min(STEP, ctx.numFrames - done);
            float wl[STEP], wr[STEP];
            c.ppq = ppq0 + per * done;
            eng.process(inL + done, inR + done, wl, wr, n);
            const float q = std::min(1.0f, n / (0.012f * sr)), v0 = volume, m0 = mixNow;
            volume += q * (vol - volume); mixNow += q * (mix - mixNow);
            if (std::fabs(mix - mixNow) < 1e-4f) mixNow = mix;
            if (std::fabs(vol - volume) < 1e-5f) volume = vol;
            for (int i = 0; i < n; i++) {
                const float t = float(i + 1) / n, g = lerp(v0, volume, t), m = lerp(m0, mixNow, t);
                const float l = clean(inL[done + i]), rr = clean(inR[done + i]);
                float ol, orr;
                if (m <= 0) { ol = l * g; orr = rr * g; }                        // Mix 0: the input, untouched
                else {
                    const float wet = sine()(m * 0.25f), dry = sine().cos(m * 0.25f);
                    ol = guard((l * dry + wl[i] * wet) * g); orr = guard((rr * dry + wr[i] * wet) * g);
                }
                outL[done + i] = ol;
                if (outR) outR[done + i] = orr;
            }
            done += n;
        }
        freeBeat = ppq0 + per * ctx.numFrames;
        lenShown.store(float(eng.cur.len / sr), std::memory_order_relaxed);
        picture(ctx.numFrames);
    }
};
GC_PLUGIN_ENTRY(Fogz)
