// Fogz shared parts: maths, filters and the memory (a stereo ring of 16-bit frames). No allocation outside constructors.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace fz {
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;

inline float clampf(float x, float lo, float hi) { return x < hi ? (x > lo ? x : lo) : hi; }   // NaN comes out as hi
inline float sat(float x) { return clampf(x, 0.0f, 1.0f); }
inline float lerp(float a, float b, float t) { return a + t * (b - a); }
inline float clean(float x) { return x > -16.0f && x < 16.0f ? x : 0.0f; }                     // NaN and nonsense become 0
inline float softClip(float x) {                                                               // slope 1 at 0, reaches 1 at 1.5
    x = clampf(x, -1.5f, 1.5f);
    return x - (4.0f / 27.0f) * x * x * x;
}
inline float guard(float x) {                                        // straight up to 0.88, then bends towards 0.99
    const float a = std::fabs(x);
    if (!(a > 0.88f)) return x == x ? x : 0.0f;
    const float o = a - 0.88f, y = 0.88f + 0.11f * o / (o + 0.11f);
    return x > 0 ? y : -y;
}
inline uint32_t hash32(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float unit(uint32_t h) { return float(h >> 8) * (1.0f / 16777216.0f); }                  // 0..1
struct Rng {
    uint32_t s = 0x2545f491;
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return unit(s); }                   // 0..1
    float bi() { return 2 * next() - 1; }
};
inline float fastLog2(float x) {                                     // x > 0, within 0.01
    union { float f; uint32_t i; } u{x};
    const int e = int((u.i >> 23) & 255) - 127;
    u.i = (u.i & 0x7fffff) | 0x3f800000;
    const float m = u.f;
    return float(e) + (-0.344845f * m + 2.024658f) * m - 1.674873f;
}
inline float fastExp2(float x) {                                     // within 0.02 %
    x = clampf(x, -60.0f, 60.0f);
    const float f = std::floor(x), r = x - f;
    union { uint32_t i; float f; } u{uint32_t(int(f) + 127) << 23};
    return u.f * (1.0f + r * (0.69556f + r * (0.22606f + r * 0.07838f)));
}
inline float atan2Turns(float y, float x) {                          // -0.5..0.5 turns, within 0.0002
    const float ax = std::fabs(x), ay = std::fabs(y), hi = ax > ay ? ax : ay, lo = ax > ay ? ay : ax;
    if (!(hi > 1e-30f)) return 0;
    const float z = lo / hi, z2 = z * z;
    float a = z * (0.15916f - z2 * (0.05137f - z2 * (0.02456f - z2 * 0.00740f)));
    if (z > 0.7f) a += (z - 0.7f) * 0.0004f;
    if (ay > ax) a = 0.25f - a;
    if (x < 0) a = 0.5f - a;
    return y < 0 ? -a : a;
}
struct Sine {                                                        // one table for every oscillator, window and rotor
    enum { N = 4096 };
    float t[N + 1];
    Sine() { for (int i = 0; i <= N; i++) t[i] = float(std::sin(2 * 3.14159265358979323846 * i / N)); }
    float operator()(float turns) const {
        turns -= std::floor(turns);
        const float x = turns * N;
        const int i = int(x) & (N - 1);
        return t[i] + (x - float(int(x))) * (t[i + 1] - t[i]);
    }
    float cos(float turns) const { return (*this)(turns + 0.25f); }
};
inline const Sine& sine() { static const Sine s; return s; }

struct OnePole {
    float z = 0;
    float lp(float x, float k) { z += k * (x - z); return z; }
    float hp(float x, float k) { return x - lp(x, k); }
};
inline float poleK(float hz, float sr) { return clampf(1.0f - std::exp(-kTwoPi * hz / sr), 0.0f, 1.0f); }
struct Svf {
    float a = 0, b = 0;
    void run(float g, float k, float x, float& lp, float& bp) {
        const float hp = (x - (g + k) * a - b) / (1.0f + g * (g + k));
        float v = g * hp; bp = v + a; a = v + bp;
        v = g * bp; lp = v + b; b = v + lp;
    }
};

// ---- the memory --------------------------------------------------------------------------------------------------------
// Positions are absolute frame counts (they never wrap); the ring index is the low bits. Frames older than validFrom or
// not yet written read as silence / the newest frame.
struct Memory {
    static constexpr int kBits = 21, kSize = 1 << kBits, kMask = kSize - 1;       // 2 097 152 frames: 43 s at 48 kHz, 8 MB
    static constexpr float kStore = 16000.0f;                                     // 6 dB of room over full scale
    std::vector<int16_t> data[2];
    int64_t w = 0, validFrom = 0;
    Memory() { for (auto& d : data) d.assign(kSize, 0); }
    void clear() { validFrom = w; }                                               // no big memset on the audio thread
    void write(float l, float r) {
        data[0][size_t(w & kMask)] = int16_t(clampf(l, -2.0f, 2.0f) * kStore);
        data[1][size_t(w & kMask)] = int16_t(clampf(r, -2.0f, 2.0f) * kStore);
        w++;
    }
    float at(int ch, int64_t i) const {
        if (i < validFrom || i < w - kSize + 4) return 0.0f;
        if (i >= w) i = w - 1;
        return float(data[ch][size_t(i & kMask)]) * (1.0f / kStore);
    }
    float read(int ch, double pos) const {                                        // 4-point Hermite
        const double f = std::floor(pos);
        const int64_t i = int64_t(f);
        const float t = float(pos - f);
        float a, b, c, d;
        if (i - 1 >= validFrom && i - 1 >= w - kSize + 4 && i + 2 < w) {
            const int16_t* p = data[ch].data();
            a = p[(i - 1) & kMask] * (1.0f / kStore); b = p[i & kMask] * (1.0f / kStore);
            c = p[(i + 1) & kMask] * (1.0f / kStore); d = p[(i + 2) & kMask] * (1.0f / kStore);
        } else { a = at(ch, i - 1); b = at(ch, i); c = at(ch, i + 1); d = at(ch, i + 2); }
        const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2 * c - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (b - c);
        return ((c3 * t + c2) * t + c1) * t + b;
    }
};
}  // namespace fz
