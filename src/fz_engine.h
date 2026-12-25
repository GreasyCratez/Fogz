// Fogz engine. Signal flow:
//
//   in (+ BENT Leak) -> memory (stops while frozen or caught)
//   memory -> loop region (Start, Length, Wander) -> play head per channel (Speed, Glide, Slip), seam crossfade (Window)
//          -> TAPE (varispeed: age, wow, flutter, bias, noise, dropout) | GRAIN (24 grains) | SPECTRUM (phase vocoder)
//   -> wear (Erode: frozen loops, reversible) -> BENT -> Rate (sample fog) -> Press -> Clip -> Tone -> wet keeper -> wet
//
// The seam never clicks because it has no state: near the loop's end the head also reads one loop-length earlier and
// fades across (going backwards: near the start, one length later). The loop period is exactly Length, so a synced loop
// stays on the beat. Any other jump (knob turns, Wander, Catch, Jump bend) is a 25 ms crossfade between two heads.
//
// Realtime: everything is allocated in the constructor. SPDX-License-Identifier: MIT
#pragma once
#include "fz_params.h"
#include "fz_dsp.h"
#include "fz_spectrum.h"

namespace fz {
constexpr int STEP = 32, GRAINS = 24, HIST = 256, HEIGHTS = 24, FRAMES = 4 * HEIGHTS;

struct Ctl {
    float sr = 44100, bpm = 120;
    bool ppqValid = false, playing = false;
    double ppq = 0, barStart = 0;
    float beatsPerBar = 4;
    float mix = 0.5f;
    int mode = 1;
    float speed = 0.5f, start = 1, length = 0.57f; bool sync = true;
    float slip = 0, window = 40, wander = 0;
    float rate = 1, press = 0, erode = 0, tone = 0, clip = 0;
    bool freeze = false, grab = false; int csize = 2;
    float glide = 0.1f, age = 0.3f, wow = 0.2f, flutter = 0.1f, noise = 0, bias = 0, dropout = 0;
    float gpitch = 0, gsize = 140, gdens = 0.55f, gspray = 0.15f, gscat = 0, gback = 0, gwidth = 0.6f, gfocus = 0;
    float spitch = 0, sblur = 0.2f, sgate = 0, scomb = 0, sdrift = 0, sshift = 0; int key = 0, chord = 2;
    bool bent = false; float jump = 0, xtal = 0, rot = 0, leak = 0, starve = 0, crackle = 0; int ram = 0;
};

struct Region { double back = 64, len = 44100; };
struct Tap { double pos; float g; };
struct Grain { double pl = 0, pr = 0; float inc = 1, t = 1, dt = 0.001f, gl = 0, gr = 0; };

inline float syncBeats(int i, float bar) {                     // 1/16, 1/8, 1/4, 1/2, 1 bar, 2, 4, 8 bars
    static const float b[4] = {0.25f, 0.5f, 1, 2};
    return i < 4 ? b[i] : bar * float(1 << (i - 4));
}
inline float catchBeats(int i, float bar) { return i == 0 ? 1.0f : i == 1 ? 2.0f : bar * float(i == 2 ? 1 : i == 3 ? 2 : 4); }

struct Engine {
    Ctl c;
    Memory mem;
    Spectrum spec;
    float sr = 44100;
    // heads
    Region cur, nxt, target;
    float xf = 1;                       // 0..1 while crossfading cur -> nxt
    double u = 0, uNext = 0, offR = 0;
    float speedNow = 0.5f, duSm = -0.5f, dirW = 0, slipNow = 0;
    bool frozen = false, caught = false, grabWas = false;
    double catchLen = 0, catchSince = 0; float catchStart = 1, catchLength = 0;
    float walk = 0, walkAim = 0; double walkT = 0;
    // tape
    float wowPh = 0, flPh = 0, wowDrift = 0, ageLp[2][2] = {}, bumpLp[2][2] = {}, biasLp[2] = {}, dcX[2] = {}, dcY[2] = {}, hissLp[2] = {};
    float drop = 0, dropAim = 0; int dropLeft = 0;
    // grains
    Grain g[GRAINS];
    float spawnIn = 0; Svf focus[2];
    int newest = -1, sinceAlign = 0;    // the last grain started, and samples since the last search
    // modes
    float modeG[3] = {0, 1, 0};
    // wear
    float wear = 0, holeG = 1, wearLp[2] = {};
    double passes = 0;
    // post
    float fogPh = 0, fogA[2] = {}, fogB[2] = {}, env = 0, pressG = 1, toneLp[2] = {};
    float inPow = 0, refPow = 0, wetPow = 0, keep = 1;
    float fastPow = 0, shelf[4] = {0, 0, 0, 0};   // the keeper listens with treble lifted, as ears do
    int heard = 0;                      // samples the input still counts as playing
    float heardCount = 0;               // samples of playing since the memory was cleared
    float jumpAcc = 0, jumpNext = 0.6f;
    float lastWet[2] = {0, 0}, leakHp[2] = {};
    // bends
    float xtalPh = 0, xtalAim = 0, xtalNow = 0, starvePh = 0, starveG = 1, crack = 0;
    float ramp = 1;                     // fade-in of writes after a freeze
    // picture
    float hist[HIST] = {}, cellPeak = 0;
    int64_t cellIdx = 0; double cellLen = 14000;
    Rng rng, brng;                      // brng is only used with Bend on, so bends never change the stock path

    double range() const { return std::min(30.0 * sr, double(Memory::kSize) - 2.0 * sr); }
    double guardLen() const { return c.window * 0.001 * sr + 64; }
    double filled() const { return double(mem.w - mem.validFrom); }

    void prepare(float rate) {
        sr = rate;
        spec.prepare(rate);
        cellLen = range() / COLS;
        clear();
    }
    void clear() {
        mem.clear(); spec.clear();
        frozen = caught = false; grabWas = c.grab;
        xf = 1; u = uNext = offR = 0; wear = 0; passes = 0; holeG = 1;
        for (auto& h : hist) h = 0; cellPeak = 0; cellIdx = int64_t(double(mem.w) / cellLen);
        for (auto& x : g) x.t = 1; spawnIn = 0;
        std::memset(ageLp, 0, sizeof ageLp); std::memset(bumpLp, 0, sizeof bumpLp); std::memset(dcX, 0, sizeof dcX); std::memset(dcY, 0, sizeof dcY);
        std::memset(biasLp, 0, sizeof biasLp); std::memset(hissLp, 0, sizeof hissLp); std::memset(wearLp, 0, sizeof wearLp); std::memset(toneLp, 0, sizeof toneLp);
        std::memset(fogA, 0, sizeof fogA); std::memset(fogB, 0, sizeof fogB); std::memset(leakHp, 0, sizeof leakHp); lastWet[0] = lastWet[1] = 0;
        focus[0] = Svf{}; focus[1] = Svf{};
        drop = dropAim = 0; dropLeft = 0; heard = 0; heardCount = 0; jumpAcc = 0; jumpNext = 0.6f; env = 0; pressG = 1; inPow = refPow = wetPow = 0; keep = 1; ramp = 1; fastPow = 0; shelf[0] = shelf[1] = shelf[2] = shelf[3] = 0;
        speedNow = c.speed; slipNow = c.slip;
        for (int m = 0; m < 3; m++) modeG[m] = m == c.mode ? 1.0f : 0.0f;
        cur = target = regionFromKnobs();
    }

    double lengthSamples(float x) const {
        const double spb = 60.0 / c.bpm * sr;
        double n = c.sync ? syncBeats(int(x * 7 + 0.5f), c.beatsPerBar) * spb : 0.02 * sr * std::pow(1500.0, double(x));
        return std::max(0.02 * sr, std::min(n, range() - guardLen() - 64));
    }
    Region regionFromKnobs() const {
        Region r;
        const double room = range(), gd = guardLen();
        if (caught) {
            const bool own = std::fabs(c.length - catchLength) > 0.02f;          // Length was turned after the catch
            r.len = own ? lengthSamples(c.length) : catchLen;
            r.back = catchSince + double(catchStart - c.start) * room;
        } else {
            r.len = lengthSamples(c.length);
            r.back = gd + double(1.0f - c.start) * std::max(0.0, room - r.len - gd);
        }
        r.back += double(c.wander) * walk * room * 0.25;
        r.back = std::max(caught ? 0.0 : gd, std::min(r.back, std::max(gd, room - r.len)));
        return r;
    }

    // ---- freeze and catch (once a chunk) ------------------------------------------------------------------------------
    void unfreeze() {
        frozen = false; ramp = 0;
        for (int i = 1; i <= 256; i++)                      // soften the old edge: the new audio will not match it
            for (int ch = 0; ch < 2; ch++) { int16_t& v = mem.data[ch][size_t((mem.w - i) & Memory::kMask)]; v = int16_t(v * (i / 256.0f)); }
        wear = 0; passes = 0;
    }
    void grab() {
        const double spb = 60.0 / c.bpm * sr, bar = std::max(1.0f, c.beatsPerBar);
        double beats = catchBeats(c.csize, float(bar)), since = 0;
        if (c.ppqValid && c.playing) {
            const double unit = c.csize < 2 ? 1.0 : bar, origin = c.csize < 2 ? 0.0 : c.barStart;
            const double line = origin + std::floor((c.ppq - origin) / unit + 1e-6) * unit;
            since = std::max(0.0, c.ppq - line) * spb;
        }
        const double have = filled() - since - 64;
        if (have < 0.05 * sr) return;                        // nothing heard yet
        double len = beats * spb;
        while (len > have || len > range() - since) len *= 0.5;
        if (len < 0.02 * sr) return;
        caught = true; catchLen = len; catchSince = since; catchStart = c.start; catchLength = c.length;
        if (!frozen) frozen = true;
        nxt = regionFromKnobs();
        uNext = c.speed >= 0 ? std::fmod(since, nxt.len) : nxt.len - 1;       // in place in the bar (backwards: from its end)
        xf = 0;
    }
    void states() {
        if (c.grab && !grabWas) grab();
        if (!c.grab && caught) caught = false;
        grabWas = c.grab;
        const bool want = c.freeze || caught;
        if (want && !frozen) { if (filled() >= std::min(cur.len + cur.back + 64.0, double(sr))) frozen = true; }
        else if (!want && frozen) unfreeze();
    }

    // ---- the taps of one head -----------------------------------------------------------------------------------------
    static double wrap(double x, double len) {
        if (x >= len) { x -= len; if (x >= len) x = std::fmod(x, len); }
        else if (x < 0) { x += len; if (x < 0) { x = std::fmod(x, len); if (x < 0) x += len; } }
        return x < len && x >= 0 ? x : 0;
    }
    void taps(const Region& r, double uu, double anchor, float gain, float fadeScale, Tap* t, int& n) const {
        const double pos = anchor - r.back - r.len + uu;
        const double F = std::min(c.window * 0.001 * sr, r.len * 0.45) * fadeScale;
        const Sine& s = sine();
        if (dirW > 0.001f) {                                             // running forward against the region
            const float w = gain * (dirW > 0.999f ? 1.0f : dirW);
            if (F > 1 && uu > r.len - F) {
                const float k = float((uu - (r.len - F)) / F) * 0.25f;
                t[n++] = {pos, w * s.cos(k)}; t[n++] = {pos - r.len, w * s(k)};
            } else t[n++] = {pos, w};
        }
        if (dirW <= 0.999f) {
            const float w = gain * (dirW < 0.001f ? 1.0f : 1.0f - dirW);
            if (F > 1 && uu < F) {
                const float k = float((F - uu) / F) * 0.25f;
                t[n++] = {pos, w * s.cos(k)}; t[n++] = {pos + r.len, w * s(k)};
            } else t[n++] = {pos, w};
        }
    }
    int headTaps(double uu, double un, double anchor, float fadeScale, Tap* t) const {
        int n = 0;
        if (xf >= 1) taps(cur, uu, anchor, 1.0f, fadeScale, t, n);
        else {
            const Sine& s = sine();
            taps(cur, uu, anchor, s.cos(xf * 0.25f), fadeScale, t, n);
            taps(nxt, un, anchor, s(xf * 0.25f), fadeScale, t, n);
        }
        return n;
    }

    // ---- grains -------------------------------------------------------------------------------------------------------
    void spawn(const Tap* tl, int nl, const Tap* tr, int nr, double len, float speed) {
        int free = -1; float oldest = -1;
        for (int i = 0; i < GRAINS; i++) { if (g[i].t >= 1) { free = i; break; } if (g[i].t > oldest) oldest = g[i].t; }
        if (free < 0) return;
        Grain& x = g[free];
        float total = 0; for (int i = 0; i < nl; i++) total += tl[i].g * tl[i].g;
        float pick = rng.next() * total; int k = 0;
        while (k < nl - 1 && (pick -= tl[k].g * tl[k].g) > 0) k++;
        const float dur = c.gsize * 0.001f * sr;
        float inc = fastExp2(c.gpitch / 12.0f + c.gscat * rng.bi());
        const bool back = rng.next() < c.gback;
        double off = -double(rng.next() * c.gspray) * std::min(len, 1.5 * sr);
        if (std::fabs(speed) < 0.05f) off += rng.bi() * 0.004f * sr;
        double pl = tl[k].pos + off, pr = tr[std::min(k, nr - 1)].pos + off;
        const double lo = double(std::max(mem.validFrom, mem.w - Memory::kSize + 4)) + 2;
        // a plain grain (no scatter, forwards) is moved by a few ms to where it agrees with the grain before it: tones
        // stay whole instead of beating, above all when the head stands still
        if (!back && c.gscat < 0.02f && newest >= 0 && g[newest].t < 1 && g[newest].inc > 0 && sinceAlign >= 1024) {
            sinceAlign = 0;
            const Grain& o = g[newest];
            const int reach = int(0.006f * sr);
            const int16_t* d0 = mem.data[0].data();
            float ref[32]; const int64_t o0 = int64_t(o.pl);
            for (int j = 0; j < 32; j++) ref[j] = float(d0[(o0 + int64_t(j * 5 * o.inc)) & Memory::kMask]);
            auto score = [&](int d) {
                const int64_t at0 = int64_t(pl) + d; float sum = 0, own = 1;
                for (int j = 0; j < 32; j++) { const float a = float(d0[(at0 + int64_t(j * 5 * inc)) & Memory::kMask]); sum += a * ref[j]; own += a * a; }
                return sum / std::sqrt(own);
            };
            float best = -1e30f; int at = 0;
            for (int d = -reach; d <= reach; d += 8) { const float s = score(d); if (s > best) { best = s; at = d; } }
            const int coarse = at;
            for (int d = coarse - 7; d <= coarse + 7; d++) { const float s = score(d); if (s > best) { best = s; at = d; } }
            pl += at; pr += at;
        }
        const double latest = double(mem.w) - 4 - (frozen ? inc * dur : std::max(0.0f, inc - 1.0f) * dur);
        if (back) { pl += inc * dur; pr += inc * dur; }
        const double top = back ? double(mem.w) - 4 : latest, bot = back ? lo + inc * dur : lo;
        pl = std::max(bot, std::min(pl, top)); pr = std::max(bot, std::min(pr, top));
        x.pl = pl; x.pr = pr; x.inc = back ? -inc : inc;
        x.t = 0; x.dt = 1.0f / dur; newest = free;
        const float overlap = 1 + c.gdens * 9;
        const float a = std::min(1.3f, 1.0f / std::sqrt(0.375f * overlap));
        const float pan = rng.bi() * c.gwidth;
        x.gl = a * std::min(1.0f, 1.0f - pan); x.gr = a * std::min(1.0f, 1.0f + pan);
    }
    void grains(bool active, const Tap* tl, int nl, const Tap* tr, int nr, float speed, float& l, float& r) {
        sinceAlign++;
        if (active && (spawnIn -= 1) <= 0) {
            const float overlap = 1 + c.gdens * 9;
            spawnIn = std::max(32.0f, c.gsize * 0.001f * sr / overlap) * (0.85f + 0.3f * rng.next());
            spawn(tl, nl, tr, nr, cur.len, speed);
        }
        const Sine& s = sine();
        l = r = 0;
        for (auto& x : g) {
            if (x.t >= 1) continue;
            const float w = s(x.t * 0.5f), e = w * w;
            l += mem.read(0, x.pl) * e * x.gl; r += mem.read(1, x.pr) * e * x.gr;
            x.pl += x.inc; x.pr += x.inc; x.t += x.dt;
        }
    }

    // ---- one chunk ------------------------------------------------------------------------------------------------------
    void process(const float* inL, const float* inR, float* outL, float* outR, int n) {
        states();
        const Sine& s = sine();
        const float isr = 1.0f / sr;
        // the walk of the start point
        walkT -= n * isr;
        if (walkT <= 0) { walkT = 0.6 + rng.next() * 1.4; walkAim = std::max(-1.0f, std::min(1.0f, walk + rng.bi() * 0.6f)); }
        walk += (walkAim - walk) * std::min(1.0f, n * isr * 0.8f);
        target = regionFromKnobs();
        const bool moved = std::fabs(target.back - cur.back) > 0.003 * sr || std::fabs(target.len - cur.len) > std::max(0.002 * sr, cur.len * 0.002);
        if (xf >= 1 && moved) { nxt = target; uNext = wrap(u, nxt.len); xf = 0; }
        if (c.bent && c.jump > 0) jumpAcc += n * isr * c.jump * 8.0f; else jumpAcc = 0;                // skips: 0.8 to 8 a second, never quite regular
        if (jumpAcc >= jumpNext && xf >= 1) { jumpAcc = 0; jumpNext = 0.5f + brng.next(); nxt = cur; uNext = brng.next() * cur.len; xf = 0; }
        // bends at control rate
        float speedAim = c.speed, rateAim = c.rate;
        if (c.bent) {
            if (c.xtal > 0) {
                if ((xtalPh -= n * isr) <= 0) { xtalPh = 0.05f + 0.3f * brng.next(); xtalAim = brng.next() < 0.35f ? -brng.next() : brng.bi() * 0.25f; }
                xtalNow += (xtalAim - xtalNow) * std::min(1.0f, n * isr * 25);
                speedAim *= std::max(0.1f, 1 + c.xtal * xtalNow);
                rateAim *= 1 - 0.45f * c.xtal * (0.5f + 0.5f * s(xtalPh));
            }
        }
        const float glideK = 1.0f - std::exp(-1.0f / (sr * (0.004f + c.glide * c.glide * 1.2f)));
        const float slow = 1.0f - std::exp(-1.0f / (sr * 0.008f));
        const float mgStep = isr / 0.04f;
        // tape settings
        const float ageHz = 17000.0f * fastExp2(-c.age * 2.9f) * (c.bias > 0 ? fastExp2(-c.bias * 2.0f) : 1.0f);
        const float ageK = poleK(std::min(ageHz, 0.45f * sr), sr), bumpK = poleK(150, sr), bumpK2 = poleK(65, sr);
        const float biasDrive = 1.0f + (c.bias < 0 ? -c.bias * 2.5f : 0.0f) + c.age * 0.6f, asym = c.bias < 0 ? -c.bias * 0.18f : 0.0f;
        const float wowDepth = c.wow * c.wow * 0.0042f * sr, flDepth = c.flutter * c.flutter * 0.00035f * sr;
        // grain focus
        const float fHz = 500.0f * fastExp2(c.gfocus * 1.8f + c.gpitch / 24.0f);
        const float fg = std::tan(kPi * std::min(fHz, 0.4f * sr) / sr), fk = 1.0f / (1.0f + c.gfocus * 5.0f);
        // spectrum
        spec.ctl.rate = fastExp2(c.spitch / 12.0f); spec.ctl.blur = c.sblur; spec.ctl.gate = c.sgate; spec.ctl.comb = c.scomb;
        spec.ctl.drift = c.sdrift; spec.ctl.shift = c.sshift; spec.ctl.key = c.key; spec.ctl.chord = c.chord;
        // post
        const bool fog = rateAim < 0.995f;
        const float fogHz = 700.0f * std::pow(sr / 700.0f, clampf(rateAim, 0, 1)), fogInc = fogHz * isr;
        const float toneK = poleK(900, sr), lowG = c.tone < 0 ? 1 + 0.4f * -c.tone : 1 - 0.75f * c.tone, highG = c.tone < 0 ? 1 - 0.85f * -c.tone : 1 + 0.9f * c.tone;
        const float drive = 1 + 5 * c.clip * c.clip, trim = 1.0f / (1 + 1.6f * c.clip * c.clip);
        // level of the last chunk drives Press
        float pressAim = 1;
        if (c.press > 0) {
            const float db = 3.0103f * fastLog2(env + 1e-10f);
            float gain = clampf((-20.0f - db) * 0.75f, -20.0f, 18.0f);
            if (db < -48) gain *= sat((db + 66) / 18.0f);                        // silence stays silent
            pressAim = fastExp2(gain * c.press / 6.0206f);
        }
        const float pressStep = (pressAim - pressG) / n;
        const float relK = 1.0f - std::exp(-1.0f / (sr * 0.12f)), atkK = 1.0f - std::exp(-1.0f / (sr * 0.004f));

        for (int i = 0; i < n; i++) {
            const float il = clean(inL[i]), ir = clean(inR[i]);
            if (!frozen) {
                float wl = il, wr = ir;
                if (c.bent && c.leak > 0) {
                    const float k = poleK(60, sr);
                    for (int ch = 0; ch < 2; ch++) { const float x = lastWet[ch]; leakHp[ch] += k * (x - leakHp[ch]); (ch ? wr : wl) += c.leak * 0.92f * softClip((x - leakHp[ch]) * 1.15f); }
                    wl = softClip(wl * 0.66f) * 1.5f; wr = softClip(wr * 0.66f) * 1.5f;
                }
                if (ramp < 1) { ramp = std::min(1.0f, ramp + 1.0f / 256); wl *= ramp; wr *= ramp; }
                mem.write(wl, wr);
                cellPeak = std::max(cellPeak, std::max(std::fabs(il), std::fabs(ir)));
                const int64_t cell = int64_t(double(mem.w) / cellLen);
                if (cell != cellIdx) { hist[cellIdx & (HIST - 1)] = cellPeak; cellIdx = cell; cellPeak = 0; hist[cell & (HIST - 1)] = 0; }
            }
            // the head
            speedNow += glideK * (speedAim - speedNow);
            if (std::fabs(speedNow - speedAim) < 1e-4f) speedNow = speedAim;
            const float du = speedNow - (frozen ? 0.0f : 1.0f);
            duSm += slow * (du - duSm);
            dirW += slow * ((du >= 0 ? 1.0f : 0.0f) - dirW);
            if (dirW > 0.9995f) dirW = 1; else if (dirW < 0.0005f) dirW = 0;
            const double before = u;
            u = wrap(u + du, cur.len);
            if (std::fabs(u - before - du) > 1 && std::fabs(du) > 1e-6f) passes += 1;
            else if (std::fabs(du) < 0.25f) passes += (0.25 - std::fabs(du)) / cur.len;
            if (xf < 1) {
                uNext = wrap(uNext + du, nxt.len);
                xf += isr / 0.025f;
                if (xf >= 1) { xf = 1; cur = nxt; u = uNext; }
            }
            // slip: the right head is a little away and slowly drifts
            slipNow += slow * (c.slip - slipNow);
            if (c.slip > 0) offR += double(slipNow) * slipNow * 0.012;
            else if (offR != 0) { const double len = cur.len; offR = wrap(offR, len); offR -= std::min(offR, 0.05 + offR * 0.0004); }
            if (offR >= cur.len) offR -= cur.len;
            const double sl = slipNow * 0.018 * sr + offR;
            const double anchor = double(mem.w);
            const float fade = std::min(1.0f, std::fabs(duSm) * 20.0f);
            Tap tl[8], tr[8];
            const int nl = headTaps(u, uNext, anchor, fade, tl);
            int nr;
            if (sl > 0.01) nr = headTaps(wrap(u + sl, cur.len), xf < 1 ? wrap(uNext + sl, nxt.len) : 0, anchor, fade, tr);
            else { nr = nl; std::memcpy(tr, tl, sizeof(Tap) * size_t(nl)); }

            for (int m = 0; m < 3; m++) modeG[m] = m == c.mode ? std::min(1.0f, modeG[m] + mgStep) : std::max(0.0f, modeG[m] - mgStep);
            float wl = 0, wr = 0;
            // ---- TAPE
            if (modeG[0] > 0) {
                wowPh += 0.62f * isr; if (wowPh >= 1) { wowPh -= 1; wowDrift = rng.bi(); }
                flPh += 8.3f * isr; if (flPh >= 1) flPh -= 1;
                const double wob = wowDepth * (1.0f + 0.7f * s(wowPh) + 0.3f * s(wowPh * 2.0f + 0.21f) * wowDrift) + flDepth * (1.0f + s(flPh));
                const int over = xf >= 1 && std::fabs(speedNow) > 1.2f ? std::min(4, int(std::fabs(speedNow) + 0.9f)) : 1;
                const float step = speedNow / over;
                if (dropLeft > 0) dropLeft--;
                else {
                    dropAim = 0; dropLeft = int(sr * (0.03f + 0.12f * rng.next()));
                    if (c.dropout > 0 && rng.next() < c.dropout * 0.55f) dropAim = c.dropout * (0.55f + 0.45f * rng.next());
                }
                drop += slow * (dropAim - drop);
                const float ak = ageK * (1 - 0.85f * drop);
                for (int ch = 0; ch < 2; ch++) {
                    const Tap* t = ch ? tr : tl; const int nt = ch ? nr : nl;
                    float x = 0;
                    for (int k = 0; k < nt; k++) {
                        float v = mem.read(ch, t[k].pos - wob);
                        if (over > 1) { for (int j = 1; j < over; j++) v += mem.read(ch, t[k].pos - wob - step * j); v /= over; }
                        x += v * t[k].g;
                    }
                    if (c.age > 0 || c.bias != 0) {
                        x *= biasDrive; x = softClip(x + asym * x * x) / (0.55f + 0.45f * biasDrive);
                        ageLp[ch][0] += ak * (x - ageLp[ch][0]); ageLp[ch][1] += ak * (ageLp[ch][0] - ageLp[ch][1]);
                        x = lerp(x, ageLp[ch][1], std::min(1.0f, c.age * 2 + std::max(0.0f, c.bias) * 2 + drop));
                        bumpLp[ch][0] += bumpK * (x - bumpLp[ch][0]); bumpLp[ch][1] += bumpK2 * (x - bumpLp[ch][1]);
                        x += c.age * 0.45f * (bumpLp[ch][0] - bumpLp[ch][1]);
                    }
                    x *= 1 - drop;
                    if (c.noise > 0) {
                        const float w = rng.bi(); hissLp[ch] += 0.45f * (w - hissLp[ch]);
                        x += c.noise * c.noise * 0.03f * (w - hissLp[ch] * 0.6f);
                        if (rng.next() < c.noise * 7.0f * isr) x += rng.bi() * c.noise * 0.12f;
                    }
                    // the head cannot pick up a standing level
                    const float y = x - dcX[ch] + (1.0f - 75.0f * isr) * dcY[ch]; dcX[ch] = x; dcY[ch] = y;
                    (ch ? wr : wl) += y * modeG[0];
                }
            }
            // ---- GRAIN
            {
                bool any = modeG[1] > 0;
                if (any) {
                    float x, y;
                    grains(c.mode == 1, tl, nl, tr, nr, speedNow, x, y);
                    if (c.gfocus > 0) {
                        float lp, bp;
                        focus[0].run(fg, fk, x, lp, bp); x = (x + c.gfocus * 2.2f * bp * fk) / (1 + 0.5f * c.gfocus);
                        focus[1].run(fg, fk, y, lp, bp); y = (y + c.gfocus * 2.2f * bp * fk) / (1 + 0.5f * c.gfocus);
                    }
                    wl += x * modeG[1]; wr += y * modeG[1];
                } else if (spawnIn != 0) { for (auto& x : g) x.t = 1; spawnIn = 0; }
            }
            // ---- SPECTRUM
            if (modeG[2] > 0) {
                const bool second = xf < 1 && xf > 0.5f;
                const Region& r = second ? nxt : cur;
                const double uu = second ? uNext : u;
                spec.headL = anchor - r.back - r.len + uu;
                spec.headR = anchor - r.back - r.len + (sl > 0.01 ? wrap(uu + sl, r.len) : uu);
                float x, y; spec.tick(mem, x, y);
                wl += x * modeG[2]; wr += y * modeG[2];
            }
            // ---- wear: each pass of a frozen loop loses a little. It never dies, and Restore gives it all back.
            if (frozen && passes >= 0.02) { wear += (1 - wear) * std::min(1.0f, c.erode * c.erode * 0.16f * float(passes)); passes = 0; }
            else if (!frozen) passes = 0;
            if (wear > 0.001f) {
                const double p = tl[0].pos;
                const uint32_t blk = uint32_t(int64_t(p / (0.014 * sr)));
                const float hole = unit(hash32(blk)) < wear * 0.34f ? 1 - 0.9f * wear : 1.0f;
                holeG += (hole - holeG) * slow * 4;
                const float k = poleK(std::min(0.45f * sr, 18000.0f * fastExp2(-wear * 4.6f)), sr);
                wearLp[0] += k * (wl - wearLp[0]); wearLp[1] += k * (wr - wearLp[1]);
                const float lv = holeG * (1 - 0.25f * wear), mixw = std::min(1.0f, wear * 3);
                wl = lerp(wl, wearLp[0], mixw) * lv; wr = lerp(wr, wearLp[1], mixw) * lv;
            } else { wearLp[0] = wl; wearLp[1] = wr; holeG = 1; }
            // ---- BENT
            if (c.bent) {
                if (c.rot > 0) {                                      // data lines short at some addresses
                    const uint32_t h = hash32(uint32_t(int64_t(tl[0].pos / (0.02 * sr))) + 977u);
                    if (unit(h) < c.rot * 0.45f) {
                        const int bit = 1 << (8 + int(h & 3) + (c.rot > 0.6f ? 1 : 0));
                        wl = float(int(clampf(wl, -1, 1) * 8000) ^ bit) / 8000.0f * 0.8f;
                        wr = float(int(clampf(wr, -1, 1) * 8000) ^ (bit >> 1)) / 8000.0f * 0.8f;
                    }
                }
                if (c.starve > 0) {                                   // a flat battery: hum, sag and a dying gate
                    starvePh += 50 * isr; if (starvePh >= 1) starvePh -= 1;
                    const float a = std::fabs(wl) + std::fabs(wr);
                    const float open = a > c.starve * 0.09f ? 1.0f : 0.15f;
                    starveG += (open - starveG) * (open > starveG ? 0.02f : 0.0008f);
                    const float sag = starveG * (1 - c.starve * 0.35f * (0.5f + 0.5f * s(starvePh)));
                    wl = softClip(wl * (1 + 2 * c.starve)) * sag / (1 + 0.9f * c.starve); wr = softClip(wr * (1 + 2 * c.starve) + 0.06f * c.starve * a) * sag / (1 + 0.9f * c.starve);
                }
                if (c.crackle > 0) {
                    if (brng.next() < c.crackle * c.crackle * 40 * isr) crack = brng.bi();
                    crack *= 0.985f;
                    const float cut = std::fabs(crack) > 0.6f ? 0.2f : 1.0f;
                    wl = wl * cut + crack * c.crackle * 0.1f; wr = wr * cut - crack * c.crackle * 0.08f;
                }
                if (c.ram > 0) {
                    const float q = c.ram == 1 ? 512.0f : 24.0f;
                    wl = std::floor(wl * q + 0.5f) / q; wr = std::floor(wr * q + 0.5f) / q;
                }
            }
            // ---- Rate: the memory seen through fewer samples
            if (fog) {
                fogPh += fogInc;
                if (fogPh >= 1) { fogPh -= 1; fogA[0] = fogB[0]; fogA[1] = fogB[1]; fogB[0] = wl; fogB[1] = wr; }
                const float t = sat(fogPh * 2.5f);
                wl = lerp(fogA[0], fogB[0], t); wr = lerp(fogA[1], fogB[1], t);
            }
            // ---- Press, Clip, Tone
            const float e = 0.5f * (wl * wl + wr * wr);
            env += (e > env ? atkK : relK) * (e - env);
            pressG += pressStep;
            if (c.press > 0 || std::fabs(pressG - 1) > 1e-4f) { wl *= pressG; wr *= pressG; }
            if (c.clip > 0) { wl = softClip(wl * drive) * trim; wr = softClip(wr * drive) * trim; }
            if (c.tone != 0) {
                toneLp[0] += toneK * (wl - toneLp[0]); toneLp[1] += toneK * (wr - toneLp[1]);
                wl = toneLp[0] * lowG + (wl - toneLp[0]) * highG; wr = toneLp[1] * lowG + (wr - toneLp[1]) * highG;
            }
            wl = clean(wl); wr = clean(wr);
            // ---- the keeper: the wet never runs far ahead of what was played
            const float pk = 1.0f / (0.10f * sr);
            const float sk = std::min(1.0f, 9000.0f * isr);
            auto lift = [&](int k, float x) { shelf[k] += sk * (x - shelf[k]); return x + 0.6f * (x - shelf[k]); };
            const float al = lift(0, il), ar = lift(1, ir), bl = lift(2, wl), br = lift(3, wr);
            inPow += pk * (0.5f * (al * al + ar * ar) - inPow);
            wetPow += pk * (0.5f * (bl * bl + br * br) - wetPow);
            fastPow += 3.0f * pk * (0.5f * (bl * bl + br * br) - fastPow);
            if (std::fabs(il) + std::fabs(ir) > 0.002f) heard = int(sr * 0.03f); else if (heard > 0) heard--;
            // the reference is the average of what is being played (not its loudest moment); silence never moves it
            if (heard > 0) {
                if (heardCount < 0.5f * sr) { heardCount += 1; refPow = std::max(refPow, inPow); }      // the first half second
                else refPow += (inPow - refPow) * (isr / (inPow > refPow ? 1.0f : 2.5f));
            }
            float aim = refPow > 1e-7f && wetPow > refPow * 0.7f ? std::sqrt(refPow * 0.7f / wetPow) : 1.0f;
            const float ceil = refPow * (c.mode == 2 ? 0.65f : 0.85f);                        // a smeared spectrum swells more
            if (refPow > 1e-7f && fastPow * aim * aim > ceil) aim = std::sqrt(ceil / fastPow);     // swells are held too
            keep += (aim - keep) * (aim < keep ? 40.0f * isr : 1.5f * isr);
            wl = guard(wl * keep); wr = guard(wr * keep);
            lastWet[0] = wl; lastWet[1] = wr;
            outL[i] = wl; outR[i] = wr;
        }
    }

    // ---- the picture: column c of COLS, oldest left, newest right -------------------------------------------------------
    // frame = state * HEIGHTS + height; state 0 in the mist, 1 lit (live), 2 lit (caught), 3 the lamp
    int picture(int col) const {
        const int64_t cell = cellIdx - (COLS - 1 - col);
        const float peak = cell == cellIdx ? cellPeak : (cell < 0 || double(cell + 1) * cellLen < double(mem.validFrom) ? 0.0f : hist[cell & (HIST - 1)]);
        const int h = peak > 0.003f ? std::min(HEIGHTS - 1, 1 + int(std::sqrt(std::min(1.0f, peak * 1.3f)) * (HEIGHTS - 2))) : 0;
        const double a0 = double(cell) * cellLen, a1 = a0 + cellLen;
        const double end = double(mem.w) - cur.back, start = end - cur.len;
        const double head = end - cur.len + u;
        int state = 0;
        if (a1 > start && a0 < end) state = frozen ? 2 : 1;
        if (head >= a0 && head < a1) state = 3;
        else if (col == COLS - 1 && head >= a0) state = 3;
        return state * HEIGHTS + h;
    }
    double backSeconds() const { return cur.back / sr; }
};
}  // namespace fz
