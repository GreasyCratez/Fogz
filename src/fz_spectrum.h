// Fogz SPECTRUM: a phase vocoder that reads the memory at the play head.
//
// Every hop (a quarter frame) it takes the frame at the head (A) and the frame one hop earlier in the same material (B).
// A over B gives each bin's true phase step, so the head may stand still, walk or run backwards and every partial keeps
// its pitch. Reading the frames faster or slower (pitch) needs no bin shuffling. Peaks carry their neighbours' phases
// (identity phase locking), which keeps a stretched sound from turning watery.
//
// The work is cut into about 70 small jobs spread evenly over the hop, so no audio block ever does a whole transform.
// SPDX-License-Identifier: MIT
#pragma once
#include "fz_dsp.h"

namespace fz {
struct SpecCtl {
    float rate = 1;                      // pitch: how fast the frames are read
    float blur = 0, gate = 0, comb = 0, drift = 0, shift = 0;
    int key = 0, chord = 2;
};

struct Spectrum {
    static constexpr int kMaxN = 4096, kMaxB = kMaxN / 2 + 1, kRing = 2 * kMaxN;
    int n = 2048, hop = 512, bits = 11, bins = 1025;
    float sr = 44100;
    SpecCtl ctl, job_ctl;
    double headL = 0, headR = 0, job_L = 0, job_R = 0;         // head positions (absolute frames)
    // buffers
    std::vector<float> win, twRe, twIm, aRe, aIm, bRe, bIm, ola[2], mag[2], unitRe[2], unitIm[2], mOut[2], rRe[2], rIm[2], uRe[2], uIm[2], phRe[2], phIm[2], smear[2], seed;
    std::vector<int> rev, peaks;
    float maxMag[2] = {0, 0}, lfo = 0;
    int pos = 0, job = 0, jobs = 0, peakCount = 0, shapeFrom = 0;
    float credit = 0, perSample = 0.14f;
    Rng rng;
    float nearest[12] = {};              // semitones from each pitch class to the nearest chord tone
    int chordKey = -1, chordKind = -1;
    static constexpr int kLoad = 8, kBinJobs = 4, kShapeJobs = 8;
    static constexpr float kShapeCost = 3.5f;                   // a shaping job does about this many times the work of the rest

    Spectrum() {
        win.assign(kMaxN, 0); twRe.assign(kMaxN, 0); twIm.assign(kMaxN, 0); rev.assign(kMaxN, 0); peaks.assign(kMaxB, 0); seed.assign(kMaxB, 0);
        for (auto* v : {&aRe, &aIm, &bRe, &bIm}) v->assign(kMaxN, 0);
        for (int c = 0; c < 2; c++) {
            ola[c].assign(kRing, 0);
            for (auto* v : {&mag[c], &unitRe[c], &unitIm[c], &mOut[c], &rRe[c], &rIm[c], &uRe[c], &uIm[c], &phRe[c], &phIm[c], &smear[c]}) v->assign(kMaxB, 0);
        }
        for (int k = 0; k < kMaxB; k++) seed[size_t(k)] = unit(hash32(uint32_t(k) * 2654435761u + 7));
        prepare(44100);
    }
    void prepare(float rate) {
        sr = rate;
        n = rate > 60000 ? 4096 : 2048; bits = rate > 60000 ? 12 : 11; hop = n / 4; bins = n / 2 + 1;
        for (int i = 0; i < n; i++) win[size_t(i)] = 0.5f - 0.5f * float(std::cos(2 * 3.14159265358979 * i / n));
        for (int half = 1; half < n; half *= 2) for (int k = 0; k < half; k++) { const double a = 3.14159265358979 * k / half; twRe[size_t(half + k)] = float(std::cos(a)); twIm[size_t(half + k)] = -float(std::sin(a)); }
        for (int i = 0; i < n; i++) { int r = 0; for (int b = 0; b < bits; b++) r |= ((i >> b) & 1) << (bits - 1 - b); rev[size_t(i)] = r; }
        jobs = 2 * kLoad + 2 * (1 + bits) + kBinJobs + kShapeJobs + 2 + 1 + (1 + bits) + 4;
        shapeFrom = 2 * kLoad + 2 * (1 + bits) + kBinJobs;
        perSample = (float(jobs) + kShapeJobs * (kShapeCost - 1) + 4) / float(hop);
        clear();
    }
    void clear() {
        for (int c = 0; c < 2; c++) {
            std::fill(ola[c].begin(), ola[c].end(), 0.0f); std::fill(smear[c].begin(), smear[c].end(), 0.0f);
            std::fill(phRe[c].begin(), phRe[c].end(), 1.0f); std::fill(phIm[c].begin(), phIm[c].end(), 0.0f);
            maxMag[c] = 0;
        }
        pos = 0; job = jobs; credit = 0;
    }
    // one output frame; the caller sets headL / headR / ctl before each call
    void tick(const Memory& m, float& l, float& r) {
        const int at = pos & (kRing - 1);
        l = ola[0][size_t(at)]; r = ola[1][size_t(at)]; ola[0][size_t(at)] = ola[1][size_t(at)] = 0;
        if ((pos & (hop - 1)) == 0) {
            while (job < jobs) run(m, job++);                      // never skipped: finish what is left
            job = 0; credit = 0; job_ctl = ctl; job_L = headL; job_R = headR;
        }
        credit += perSample;
        while (job < jobs) {
            const float cost = job >= shapeFrom && job < shapeFrom + kShapeJobs ? kShapeCost : 1.0f;
            if (credit < cost) break;
            run(m, job++); credit -= cost;
        }
        pos++;
    }

private:
    void load(const Memory& m, int part, bool second) {
        const float p = job_ctl.rate;
        float* re = second ? bRe.data() : aRe.data();
        float* im = second ? bIm.data() : aIm.data();
        const double back = second ? double(p) * hop : 0.0;
        double cl = job_L, cr = job_R;                             // keep the whole frame inside what has been written
        const double half = 0.5 * n * p, hi = double(m.w) - half - 4;
        cl = std::floor(std::min(cl, hi) + 0.5); cr = std::floor(std::min(cr, hi) + 0.5);    // half a sample is nothing to a vocoder
        const int from = part * (n / kLoad), to = from + n / kLoad;
        for (int c = 0; c < 2; c++) {
            const double at = c ? cr : cl;
            float* out = c ? im : re;
            const int64_t first = int64_t(at + double(p) * (from - n / 2) - back) - 2, last = int64_t(at + double(p) * (to - n / 2) - back) + 3;
            if (first < m.validFrom || first < m.w - Memory::kSize + 4 || last >= m.w) {          // near an edge: the careful way
                for (int i = from; i < to; i++) out[i] = m.read(c, at + double(p) * (i - n / 2) - back) * win[size_t(i)];
                continue;
            }
            const int16_t* d = m.data[c].data();
            const double off = at - back - double(p) * (n / 2);
            if (p == 1.0f) {                                                                       // plain pitch: no interpolation
                const int64_t o = int64_t(off);
                for (int i = from; i < to; i++) out[i] = d[(o + i) & Memory::kMask] * (1.0f / Memory::kStore) * win[size_t(i)];
                continue;
            }
            const int64_t whole = int64_t(std::floor(off));
            float x = float(off - double(whole)) + p * from;
            for (int i = from; i < to; i++, x += p) {
                const int xi = int(x); const float t = x - float(xi);
                const int64_t k = whole + xi;
                const float a = d[(k - 1) & Memory::kMask], b = d[k & Memory::kMask], e = d[(k + 1) & Memory::kMask], f = d[(k + 2) & Memory::kMask];
                const float c1 = 0.5f * (e - a), c2 = a - 2.5f * b + 2 * e - 0.5f * f, c3 = 0.5f * (f - a) + 1.5f * (b - e);
                out[i] = (((c3 * t + c2) * t + c1) * t + b) * (1.0f / Memory::kStore) * win[size_t(i)];
            }
        }
    }
    void bitrev(float* re, float* im) {
        for (int i = 0; i < n; i++) { const int j = rev[size_t(i)]; if (j > i) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
    }
    void stage(float* re, float* im, int s, float sign) {          // s = 0 .. bits-1
        if (s == 0) {
            for (int i = 0; i < n; i += 2) { const float tr = re[i + 1], ti = im[i + 1]; re[i + 1] = re[i] - tr; im[i + 1] = im[i] - ti; re[i] += tr; im[i] += ti; }
            return;
        }
        const int half = 1 << s;
        const float* cr = twRe.data() + half; const float* ci = twIm.data() + half;       // this stage's own run
        for (int base = 0; base < n; base += half * 2) {
            float* lr = re + base; float* li = im + base; float* hr = lr + half; float* hi = li + half;
            for (int k = 0; k < half; k++) {
                const float wr = cr[k], wi = ci[k] * sign;
                const float tr = hr[k] * wr - hi[k] * wi, ti = hr[k] * wi + hi[k] * wr;
                hr[k] = lr[k] - tr; hi[k] = li[k] - ti; lr[k] += tr; li[k] += ti;
            }
        }
    }
    // bins k of both channels out of the packed transforms; the step over one hop goes to rRe/rIm (a unit rotor)
    void analyse(int part) {
        const int from = part * bins / kBinJobs, to = (part + 1) * bins / kBinJobs;
        for (int k = from; k < to; k++) {
            const int m = (n - k) & (n - 1);
            const float al[2] = {0.5f * (aRe[size_t(k)] + aRe[size_t(m)]), 0.5f * (aIm[size_t(k)] - aIm[size_t(m)])};
            const float ar[2] = {0.5f * (aIm[size_t(k)] + aIm[size_t(m)]), 0.5f * (aRe[size_t(m)] - aRe[size_t(k)])};
            const float bl[2] = {0.5f * (bRe[size_t(k)] + bRe[size_t(m)]), 0.5f * (bIm[size_t(k)] - bIm[size_t(m)])};
            const float br[2] = {0.5f * (bIm[size_t(k)] + bIm[size_t(m)]), 0.5f * (bRe[size_t(m)] - bRe[size_t(k)])};
            for (int c = 0; c < 2; c++) {
                const float* a = c ? ar : al; const float* b = c ? br : bl;
                const float g = std::sqrt(a[0] * a[0] + a[1] * a[1]);
                mag[c][size_t(k)] = g;
                const float ig = g > 1e-12f ? 1.0f / g : 0.0f;
                unitRe[c][size_t(k)] = a[0] * ig; unitIm[c][size_t(k)] = a[1] * ig;
                float dr = a[0] * b[0] + a[1] * b[1], di = a[1] * b[0] - a[0] * b[1];
                const float d = std::sqrt(dr * dr + di * di);
                if (d > 1e-20f) { dr /= d; di /= d; } else { const int q = k & 3; dr = q == 0 ? 1.0f : q == 2 ? -1.0f : 0.0f; di = q == 1 ? 1.0f : q == 3 ? -1.0f : 0.0f; }
                rRe[c][size_t(k)] = dr; rIm[c][size_t(k)] = di;
            }
        }
    }
    void chordTable() {
        if (job_ctl.key == chordKey && job_ctl.chord == chordKind) return;
        chordKey = job_ctl.key; chordKind = job_ctl.chord;
        static const int sets[10] = {0x001, 0x081, 0x091, 0x089, 0x0A1, 0x891, 0x489, 0x095, 0x295, 0x6AD};
        const int set = sets[std::max(0, std::min(9, chordKind))];
        for (int pc = 0; pc < 12; pc++) {
            float best = 12;
            for (int t = 0; t < 12; t++) {
                if (!(set >> t & 1)) continue;
                int d = (t + chordKey - pc + 24) % 12; if (d > 6) d -= 12;
                if (std::fabs(float(d)) < std::fabs(best)) best = float(d);
            }
            nearest[pc] = best;
        }
    }
    // gate, blur, comb, drift and shift: from mag / rotor into mOut, uRe (analysis phase) and the rotor in place
    void shape(int part, int c) {
        const float binHz = sr / n, gate = job_ctl.gate, comb = job_ctl.comb, drift = job_ctl.drift, shift = job_ctl.shift, blur = job_ctl.blur;
        const bool move = comb > 0.001f || drift > 0.001f || std::fabs(shift) > 0.5f;
        const float thr = maxMag[c] * gate * gate * gate * 0.6f;
        const Sine& s = sine();
        const float keep = blur <= 0 ? 0.0f : 0.97f * std::sqrt(blur);
        const float turnsPerHz = float(hop) / sr;
        if (part == 0) {
            std::fill(mOut[c].begin(), mOut[c].begin() + bins, 0.0f);
            std::fill(oTop[c], oTop[c] + 1, 0.0f);
            for (int k = 0; k < bins; k++) { uRe[c][size_t(k)] = unitRe[c][size_t(k)]; uIm[c][size_t(k)] = unitIm[c][size_t(k)]; phStep(c, k) = {rRe[c][size_t(k)], rIm[c][size_t(k)]}; best[c][size_t(k)] = 0; }
        }
        const int from = part * bins / kShapeJobs, to = (part + 1) * bins / kShapeJobs;
        const float faint = maxMag[c] * 0.0015f;                    // bins far under the loudest keep their own step
        for (int k = from; k < to; k++) {
            float g = mag[c][size_t(k)];
            oTop[c][0] = std::max(oTop[c][0], g);
            if (gate > 0.001f && g < thr) { const float q = g / (thr + 1e-12f); g *= q * q * q; }
            if (keep > 0) { g = std::max(g * (1 - keep), 0.0f) + keep * smear[c][size_t(k)]; }
            smear[c][size_t(k)] = g;
            int j = k;
            float dr = rRe[c][size_t(k)], di = rIm[c][size_t(k)];
            const bool heard = g > faint;
            if (move && heard && k > 0 && k * binHz > 40.0f && k < bins - 1) {
                // the bin's true frequency: what is left of its step after the bin's own (k quarter turns a hop)
                const int q = k & 3;
                const float er = q == 0 ? dr : q == 1 ? di : q == 2 ? -dr : -di, ei = q == 0 ? di : q == 1 ? -dr : q == 2 ? -di : dr;
                const float f0 = std::max(20.0f, (k + atan2Turns(ei, er) * float(n) / float(hop)) * binHz);
                float f = f0;
                if (comb > 0.001f) {
                    const float semis = 12.0f * fastLog2(f / 16.3516f);
                    const float round = std::floor(semis + 0.5f);
                    const int pc = ((int(round) % 12) + 12) % 12;
                    const float want = round + nearest[pc];
                    f *= fastExp2(comb * (want - semis) / 12.0f);
                }
                if (drift > 0.001f) f *= 1.0f + drift * drift * 0.06f * s(lfo * (0.3f + seed[size_t(k)]) + seed[size_t(k)] * 7.0f);
                f += shift;
                f = clampf(f, 20.0f, 0.48f * sr);
                j = std::max(1, std::min(bins - 2, int(f / binHz + 0.5f)));
                const float turns = (f - f0) * turnsPerHz, cr = s.cos(turns), ci = s(turns);
                const float t = dr * cr - di * ci; di = dr * ci + di * cr; dr = t;
            }
            if (blur > 0.001f && heard) {
                const float turns = rng.bi() * 0.22f * blur * blur, cr = s.cos(turns), ci = s(turns);
                const float t = dr * cr - di * ci; di = dr * ci + di * cr; dr = t;
            }
            if (g > best[c][size_t(j)]) { best[c][size_t(j)] = g; phStep(c, j) = {dr, di}; uRe[c][size_t(j)] = unitRe[c][size_t(k)]; uIm[c][size_t(j)] = unitIm[c][size_t(k)]; }
            mOut[c][size_t(j)] += g;
        }
        if (part == kShapeJobs - 1) maxMag[c] = std::max(oTop[c][0], maxMag[c] * 0.9f);
    }
    // peaks take their own phase step; the bins around a peak keep their analysis phase relative to it
    void lock(int c) {
        const float* g = mOut[c].data();
        peakCount = 0;
        for (int k = 2; k < bins - 2; k++)
            if (g[k] > g[k - 1] && g[k] >= g[k + 1] && g[k] > g[k - 2] && g[k] >= g[k + 2]) peaks[size_t(peakCount++)] = k;
        if (!peakCount) peaks[size_t(peakCount++)] = 1;
        int from = 0;
        for (int i = 0; i < peakCount; i++) {
            const int p = peaks[size_t(i)];
            const int to = i + 1 < peakCount ? (p + peaks[size_t(i + 1)]) / 2 + 1 : bins;
            const Rot d = phStep(c, p);
            float pr = phRe[c][size_t(p)] * d.r - phIm[c][size_t(p)] * d.i, pi = phRe[c][size_t(p)] * d.i + phIm[c][size_t(p)] * d.r;
            const float l = std::sqrt(pr * pr + pi * pi);
            if (l > 1e-9f) { pr /= l; pi /= l; } else { pr = 1; pi = 0; }
            // z = phase of the peak relative to its analysis phase
            const float zr = pr * uRe[c][size_t(p)] + pi * uIm[c][size_t(p)], zi = pi * uRe[c][size_t(p)] - pr * uIm[c][size_t(p)];
            for (int k = from; k < to; k++) {
                const float ur = uRe[c][size_t(k)], ui = uIm[c][size_t(k)];
                const bool have = ur != 0 || ui != 0;
                phRe[c][size_t(k)] = have ? ur * zr - ui * zi : pr;
                phIm[c][size_t(k)] = have ? ur * zi + ui * zr : pi;
            }
            phRe[c][size_t(p)] = pr; phIm[c][size_t(p)] = pi;
            from = to;
        }
    }
    void pack() {                                                  // left in the real part, right in the imaginary
        for (int k = 0; k < bins; k++) {
            const float lr = mOut[0][size_t(k)] * phRe[0][size_t(k)], li = (k == 0 || k == bins - 1) ? 0.0f : mOut[0][size_t(k)] * phIm[0][size_t(k)];
            const float rr = mOut[1][size_t(k)] * phRe[1][size_t(k)], ri = (k == 0 || k == bins - 1) ? 0.0f : mOut[1][size_t(k)] * phIm[1][size_t(k)];
            aRe[size_t(k)] = lr - ri; aIm[size_t(k)] = li + rr;
            if (k > 0 && k < bins - 1) { aRe[size_t(n - k)] = lr + ri; aIm[size_t(n - k)] = rr - li; }
        }
    }
    void add(int part) {
        const float g = 1.0f / (float(n) * 1.5f);
        const int start = (pos & ~(hop - 1)) + hop;                // the next hop
        const int from = part * (n / 4), to = from + n / 4;
        for (int i = from; i < to; i++) {
            const size_t at = size_t((start + i) & (kRing - 1));
            ola[0][at] += aRe[size_t(i)] * win[size_t(i)] * g;
            ola[1][at] += aIm[size_t(i)] * win[size_t(i)] * g;
        }
    }
    void run(const Memory& m, int j) {
        if (j < kLoad) { load(m, j, false); return; } j -= kLoad;
        if (j < kLoad) { load(m, j, true); return; } j -= kLoad;
        for (int which = 0; which < 2; which++) {
            float* re = which ? bRe.data() : aRe.data(); float* im = which ? bIm.data() : aIm.data();
            if (j == 0) { bitrev(re, im); return; } j--;
            if (j < bits) { stage(re, im, j, 1.0f); return; } j -= bits;
        }
        if (j < kBinJobs) { if (j == 0) { chordTable(); lfo += float(hop) / sr * 0.13f; if (lfo > 1000) lfo -= 1000; } analyse(j); return; } j -= kBinJobs;
        if (j < kShapeJobs) { shape(j, 0); shape(j, 1); return; } j -= kShapeJobs;
        if (j < 2) { lock(j); return; } j -= 2;
        if (j == 0) { pack(); return; } j--;
        if (j == 0) { bitrev(aRe.data(), aIm.data()); return; } j--;
        if (j < bits) { stage(aRe.data(), aIm.data(), j, -1.0f); return; } j -= bits;
        add(j);
    }
    struct Rot { float r, i; };
    Rot& phStep(int c, int k) { return steps[c][size_t(k)]; }
public:
    std::vector<Rot> steps[2] = {std::vector<Rot>(kMaxB), std::vector<Rot>(kMaxB)};
    std::vector<float> best[2] = {std::vector<float>(kMaxB), std::vector<float>(kMaxB)};
    float oTop[2][1] = {{0}, {0}};
};
}  // namespace fz
