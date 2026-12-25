// Fogz probe: measures the engine on the PC. Prints PASS / FAIL lines and writes WAVs.
//   probe seam | speed | still | stretch | pitch | beat | null | fuzz | cpu | programs [first count] | bent | dice | demos
#define GC_PLUGIN_ENTRY(X)
#include "../src/Fogz.cpp"
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
typedef std::vector<float> Buf;
static int fails = 0;
#define CHECK(ok, ...) do { bool o_ = (ok); if (!o_) fails++; std::printf("%s ", o_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static void writeWav(const std::string& path, const Buf& l, const Buf& r, int sr) {
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return;
    uint32_t n = uint32_t(l.size() * 4), v; uint16_t w; auto u = [&](uint32_t x) { v = x; std::fwrite(&v, 4, 1, f); }; auto h = [&](int x) { w = uint16_t(x); std::fwrite(&w, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u(36 + n); std::fwrite("WAVEfmt ", 1, 8, f); u(16); h(1); h(2); u(uint32_t(sr)); u(uint32_t(sr * 4)); h(4); h(16); std::fwrite("data", 1, 4, f); u(n);
    for (size_t i = 0; i < l.size(); i++) { h(int16_t(clampf(l[i], -1, 1) * 32767)); h(int16_t(clampf(r[i], -1, 1) * 32767)); }
    std::fclose(f);
}
struct Host {
    std::unique_ptr<Fogz> p{new Fogz}; int sr; double pos = 0, bpm = 120; uint32_t r = 5; bool play = true; double worst = 0, total = 0, heard = 0; std::vector<double> times;
    explicit Host(int rate) : sr(rate) { p->prepare(rate, 512); }
    int id(const char* s) { for (int i = 0; i < Count; i++) if (p->param(i).id == s) return i; std::printf("FAIL no parameter %s\n", s); fails++; return 0; }
    void set(const char* s, float v) { p->set(id(s), v); }
    void program(int k) { const auto& pr = factoryBank[k]; for (int i = 0; i < kSound; i++) p->set(i, p->param(i).def); for (int i = 0; i < pr.count; i++) p->set(pr.values[i].id, pr.values[i].value); p->reset(); }
    void bare() { set("mix", 100); set("window", 30); set("age", 0); set("wow", 0); set("flutter", 0); set("gwidth", 0); set("gspray", 0); set("sblur", 0); set("sync", 0); set("glide", 0); }
    void run(const Buf& inL, const Buf& inR, Buf& L, Buf& R, int block = 128) {
        L.assign(inL.size(), 0); R = L;
        for (size_t at = 0; at < inL.size();) {
            const int n = int(std::min(size_t(block > 0 ? block : 1 + (r = r * 1664525u + 1013904223u) % 512), inL.size() - at));
            const float* in[2] = {&inL[at], &inR[at]}; float* out[2] = {&L[at], &R[at]};
            mpc::ProcessContext c; c.inputs = in; c.outputs = out; c.numInputs = 2; c.numOutputs = 2; c.numFrames = n; c.sampleRate = sr;
            c.transport.valid = c.transport.tempoValid = c.transport.ppqValid = true; c.transport.playing = play; c.transport.bpm = bpm; c.transport.ppqPos = pos;
            c.transport.barStartPpq = std::floor(pos / 4) * 4;
            mpc::ScopedDenormalsOff off; const auto a = std::chrono::steady_clock::now(); p->process(c); const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count();
            total += t; heard += double(n) / sr; worst = std::max(worst, t * sr / n); times.push_back(t * sr / n); pos += n * bpm / (60.0 * sr); at += size_t(n);
        }
    }
    Buf go(const Buf& in) { Buf L, R; run(in, in, L, R); return L; }
    Buf go(size_t n) { return go(Buf(n, 0.0f)); }
};
static Buf sineBuf(double hz, double secs, int sr, double a = 0.4) { Buf o(size_t(secs * sr)); for (size_t i = 0; i < o.size(); i++) o[i] = float(a * std::sin(2 * 3.14159265358979 * hz * i / sr)); return o; }
static Buf chord(double secs, int sr) { Buf o(size_t(secs * sr), 0); for (double f : {146.8, 220.0, 277.2, 329.6, 440.0}) for (size_t i = 0; i < o.size(); i++) { const double ph = std::fmod(f * i / sr, 1.0); o[i] += float(0.07 * (2 * ph - 1) * (0.6 + 0.4 * std::exp(-std::fmod(double(i) / sr, 0.5) * 5))); } float lp = 0; for (float& x : o) { lp += 0.4f * (x - lp); x = lp; } return o; }
static Buf noise(double secs, int sr, float a = 0.2f) { Buf o(size_t(secs * sr)); Rng r; for (float& x : o) x = r.bi() * a; return o; }
static double rmsDb(const Buf& a, size_t from, size_t to) { double e = 0; for (size_t i = from; i < to; i++) e += double(a[i]) * a[i]; return 10 * std::log10(e / double(to - from) + 1e-12); }
static double peakOf(const Buf& a, size_t from = 0) { double p = 0; for (size_t i = from; i < a.size(); i++) p = std::max(p, double(std::fabs(a[i]))); return p; }
// the largest sample step over the largest step of a clean sine of the same level and top frequency: a click reads far over 1
static double jump(const Buf& a, size_t from) { double d = 0; for (size_t i = from + 1; i < a.size(); i++) d = std::max(d, double(std::fabs(a[i] - a[i - 1]))); return d; }
static double pitchHz(const Buf& a, int sr, size_t from, double lo, double hi) {   // autocorrelation with parabolic peak
    const int n = std::min<int>(int(a.size() - from) - int(sr / lo) - 2, sr / 2); const int l0 = std::max(2, int(sr / hi)), l1 = int(sr / lo) + 1;
    std::vector<double> r(size_t(l1 + 2), 0); for (int l = l0 - 1; l <= l1 + 1; l++) { double s = 0, e = 1e-12; for (int i = 0; i < n; i++) { s += double(a[from + i]) * a[from + i + l]; e += double(a[from + i + l]) * a[from + i + l]; } r[size_t(l)] = s / std::sqrt(e); }
    double top = -1e9; for (int l = l0; l <= l1; l++) top = std::max(top, r[size_t(l)]);
    for (int l = l0; l <= l1; l++) if (r[size_t(l)] > 0.93 * top && r[size_t(l)] >= r[size_t(l - 1)] && r[size_t(l)] >= r[size_t(l + 1)]) { const double x = r[size_t(l - 1)], y = r[size_t(l)], z = r[size_t(l + 1)], d = x - 2 * y + z; return sr / (l + (std::fabs(d) > 1e-12 ? 0.5 * (x - z) / d : 0)); }
    return 0;
}
static double cents(double a, double b) { return 1200 * std::log2(a / b); }
static float rawSpeed(float s) { return (s < 0 ? -50 : 50) * std::sqrt(std::fabs(s)); }

// 1. the seam: a sine in a loop of any length, frozen, at any speed. The largest step against the sine's own.
static void seam() {
    const int sr = 44100;
    for (int mode : {0, 1, 2}) {
        double worstAll = 0; std::string where;
        for (double len : {0.0, 12.0, 25.0, 40.0, 60.0, 80.0, 100.0}) for (float sp : {0.5f, 1.0f, -1.0f, 2.0f, 4.0f, -4.0f}) {
            if (mode && (std::fabs(sp) > 2 || sp < -1)) continue;
            Host h(sr); h.bare(); h.set("mode", float(mode)); h.set("speed", rawSpeed(sp)); h.set("length", float(len)); h.go(sineBuf(311.0, 6.0, sr));
            h.set("freeze", 1); Buf o = h.go(sineBuf(311.0, 0.3, sr, 0.0)); o = h.go(size_t(sr * 3));
            const double own = 0.4 * 2 * 3.14159265 * 311.0 * std::max(1.0, mode == 0 ? double(std::fabs(sp)) : 1.0) / sr;
            const double j = jump(o, 100) / own; if (j > worstAll) { worstAll = j; where = "len " + std::to_string(int(len)) + " speed " + std::to_string(sp); }
        }
        CHECK(worstAll < (mode == 0 ? 1.8 : 2.0), "seam, mode %d: largest step %.2f x a clean sine's (%s)", mode, worstAll, where.c_str());
    }
    // turning Start and Length while it plays, and going in and out of Freeze
    for (int mode : {0, 1, 2}) {
        Host h(sr); h.bare(); h.set("mode", float(mode)); h.set("speed", rawSpeed(0.5f)); double worst = 0; Rng g;
        size_t t = 0; auto feed = [&](size_t n) { Buf b(n); for (float& x : b) x = float(0.4 * std::sin(2 * 3.14159265358979 * 311.0 * double(t++) / sr)); return b; }; h.go(feed(size_t(sr) * 6));
        for (int i = 0; i < 120; i++) {
            if (i % 3 == 0) h.set("start", 50 + 50 * g.next()); if (i % 7 == 0) h.set("length", 20 + 60 * g.next()); if (i % 17 == 0) h.set("freeze", float(i / 17 % 2)); if (i % 23 == 0) h.set("speed", rawSpeed(g.bi() * 2));
            Buf o = h.go(feed(size_t(sr / 20))); worst = std::max(worst, jump(o, 0));
        }
        const double own = 0.4 * 2 * 3.14159265 * 311.0 * 2 / sr; CHECK(worst / own < 2.2, "knobs moving, mode %d: largest step %.2f x a clean sine at 2x", mode, worst / own);
    }
}
static void speedTest() {
    const int sr = 44100; std::string line; double worst = 0;
    for (float sp : {0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 4.0f, -0.5f, -1.0f, -2.0f}) {
        Host h(sr); h.bare(); h.set("mode", 0); h.set("speed", rawSpeed(sp)); h.set("length", 75); h.go(sineBuf(220, 12, sr)); h.set("freeze", 1); h.go(size_t(sr / 4)); Buf o = h.go(size_t(sr));
        const double f = 220 * std::fabs(sp), c = cents(pitchHz(o, sr, sr / 5, f * 0.8, f * 1.25), f); worst = std::max(worst, std::fabs(c)); char b[32]; std::snprintf(b, 32, " %+.2fx:%+.1f", sp, c); line += b;
    }
    CHECK(worst < 5, "tape speed, cents off:%s", line.c_str());
}
static void still() {
    const int sr = 44100;
    for (int mode : {1, 2}) for (int src = 0; src < 2; src++) {
        Host h(sr); h.bare(); h.set("mode", float(mode)); h.set("speed", 0); h.set("gspray", 8); h.set("sblur", 10); Buf in = src ? chord(6, sr) : sineBuf(220, 6, sr); h.go(in); h.set("freeze", 1); h.go(size_t(sr));
        Buf o = h.go(size_t(sr) * 60); double lo = 99, hi = -99; for (int s = 0; s < 60; s++) { const double d = rmsDb(o, size_t(s) * sr, size_t(s + 1) * sr); lo = std::min(lo, d); hi = std::max(hi, d); }
        CHECK(lo > -30 && hi - lo < (mode == 1 ? 2.5 : 1.0), "0.00x for 60 s, mode %d, %s: %.1f to %.1f dB a second", mode, src ? "chord" : "sine", lo, hi);
    }
}
static void stretch() {
    const int sr = 44100;
    for (float sp : {0.1f, 0.5f, -0.5f}) {
        Host h(sr); h.bare(); h.set("mode", 2); h.set("speed", rawSpeed(sp)); h.set("length", 80); h.go(sineBuf(440, 8, sr)); h.set("freeze", 1); h.go(size_t(sr / 2)); Buf o = h.go(size_t(sr * 4));
        double lo = 99, hi = -99; for (size_t at = 0; at + 1024 < o.size(); at += 512) { const double d = rmsDb(o, at, at + 1024); lo = std::min(lo, d); hi = std::max(hi, d); }
        CHECK(hi - lo < 1.0 && std::fabs(cents(pitchHz(o, sr, sr, 350, 550), 440)) < 3, "stretch %+.2fx: level ripple %.2f dB, pitch %+.1f cents", sp, hi - lo, cents(pitchHz(o, sr, sr, 350, 550), 440));
    }
}
static void pitchTest() {
    const int sr = 44100;
    for (int mode : {1, 2}) {
        std::string line; double worst = 0;
        for (int st : {-12, -7, 0, 5, 7, 12, 19}) {
            Host h(sr); h.bare(); h.set("mode", float(mode)); h.set("speed", mode == 1 ? 0 : rawSpeed(0.5f)); h.set(mode == 1 ? "gpitch" : "spitch", float(st)); h.set("gsize", 350); h.set("gdens", 40); h.set("length", 75);
            h.go(sineBuf(220, 8, sr)); h.set("freeze", 1); h.go(size_t(sr / 2)); Buf o = h.go(size_t(sr * 2));
            const double f = 220 * std::pow(2.0, st / 12.0);
            double best = 0, at = 0; for (double c = -60; c <= 60; c += 1) { const double hz = f * std::pow(2, c / 1200); double re = 0, im = 0; const size_t n = sr; for (size_t i = 0; i < n; i++) { const double w = 0.5 - 0.5 * std::cos(6.283185307 * i / n), t = 6.283185307 * hz * i / sr; re += w * o[sr / 2 + i] * std::cos(t); im += w * o[sr / 2 + i] * std::sin(t); } if (re * re + im * im > best) { best = re * re + im * im; at = c; } }
            worst = std::max(worst, std::fabs(at)); char b[24]; std::snprintf(b, 24, " %+d:%+.0f", st, at); line += b;
        }
        CHECK(worst <= (mode == 1 ? 6 : 4), "pitch, mode %d, cents off:%s", mode, line.c_str());
    }
    { Host h(sr); h.bare(); h.set("mode", 2); h.set("scomb", 100); h.set("chord", 0); h.set("key", 9); h.set("speed", rawSpeed(0.5f)); h.go(sineBuf(233.1, 6, sr)); h.set("freeze", 1); h.go(size_t(sr / 2)); Buf o = h.go(size_t(sr));
      const double f = pitchHz(o, sr, sr / 4, 180, 300); CHECK(std::fabs(cents(f, 220)) < 12, "comb at 100, A octaves: Bb (233 Hz) is pulled to %.1f Hz", f); }
}
// Catch and Freeze against the beat: clicks on every beat, caught mid-bar; where do they come back?
static void beat() {
    const int sr = 44100; const double spb = sr * 60.0 / 120;
    for (int csize : {0, 2, 3}) {
        Host h(sr); h.bare(); h.set("mode", 0); h.set("speed", rawSpeed(1)); h.set("csize", float(csize)); h.set("window", 1); h.set("sync", 1);
        const size_t lead = size_t(spb * 17.37); Buf in(lead, 0); for (size_t i = 0; i < lead; i++) { const double k = std::fmod(double(i), spb); if (k < 40) in[i] = 0.8f * float(std::sin(k * 0.3)) * (1 - float(k) / 40); }
        h.go(in); h.set("catch", 1); Buf o = h.go(size_t(spb * 16));
        double worst = 0; int count = 0;
        for (int b = 18; b < 32; b++) { const double at = b * spb - double(lead); size_t first = 0; for (size_t i = size_t(at - 300); i < size_t(at + 300); i++) if (std::fabs(o[i]) > 0.05f) { first = i; break; } if (first) { count++; worst = std::max(worst, std::fabs(double(first) - at - 1)); } else worst = 999; }
        CHECK(count == 14 && worst / sr * 1000 < 1.0, "catch size %d: %d of 14 beats found, worst %.3f ms off the grid", csize, count, worst / sr * 1000);
    }
    { Host h(sr); h.bare(); h.set("mode", 0); h.set("speed", rawSpeed(1)); h.set("sync", 1); h.set("length", 57.14f); h.set("window", 1); Buf in(size_t(spb * 16), 0); for (size_t i = 0; i < in.size(); i++) { const double k = std::fmod(double(i), spb); if (k < 40) in[i] = 0.8f * float(std::sin(k * 0.3)); }
      h.go(in); h.set("freeze", 1); Buf o = h.go(size_t(spb * 40)); std::vector<size_t> at; for (size_t i = size_t(spb * 4); i < o.size(); i++) if (std::fabs(o[i]) > 0.1f && (at.empty() || i - at.back() > size_t(spb / 2))) at.push_back(i);
      double worst = 0; for (size_t i = 1; i < at.size(); i++) worst = std::max(worst, std::fabs(double(at[i] - at[i - 1]) - spb)); CHECK(at.size() > 30 && worst / sr * 1000 < 1.0, "frozen synced bar over 9 passes: %zu beats, spacing within %.3f ms", at.size(), worst / sr * 1000); }
}
static void nullTest() {
    const int sr = 44100; Host h(sr); Buf in = noise(3, sr, 0.9f), r = in, L, R; for (float& x : r) x *= -0.7f; h.set("mix", 0); h.p->reset(); h.run(in, r, L, R, 0);
    double e = 0; for (size_t i = 0; i < in.size(); i++) e = std::max(e, double(std::fabs(L[i] - in[i]) + std::fabs(R[i] - r[i]))); CHECK(e == 0, "Mix 0 is the input, bit for bit (worst difference %g)", e);
    for (int mode : {0, 1, 2}) {                                     // mono in, wet: how much a mono sum loses
        Host m(sr); m.set("mix", 100); m.set("mode", float(mode)); Buf c = chord(8, sr), a, b; m.run(c, c, a, b); Buf s(a.size()); for (size_t i = 0; i < a.size(); i++) s[i] = 0.5f * (a[i] + b[i]);
        const double st = 10 * std::log10((std::pow(10, rmsDb(a, sr * 2, a.size()) / 10) + std::pow(10, rmsDb(b, sr * 2, b.size()) / 10)) / 2); const double loss = st - rmsDb(s, sr * 2, s.size());
        CHECK(loss < 3.0, "mono sum, mode %d at default width: %.2f dB down", mode, loss);
    }
    { Host m(sr); m.bare(); m.set("freeze", 1); Buf c = chord(3, sr); Buf o = m.go(c); CHECK(rmsDb(o, sr * 2, o.size()) > -40, "Freeze on from the start: it listens until there is something to hold (%.1f dB)", rmsDb(o, sr * 2, o.size())); }
    { Host m(sr); m.bare(); m.set("mode", 0); m.set("speed", rawSpeed(1)); m.set("length", 70); m.go(chord(8, sr)); m.set("freeze", 1); m.set("erode", 100); Buf a = m.go(size_t(sr * 8)); m.go(size_t(sr) * 100); Buf b = m.go(size_t(sr * 8)); m.set("restore", 1); Buf c = m.go(size_t(sr * 8));
      const double x = rmsDb(a, 0, a.size()), y = rmsDb(b, 0, b.size()), z = rmsDb(c, 0, c.size()); CHECK(y < x - 2 && y > x - 14 && z > y + 2, "Erode: fresh %.1f, after two minutes %.1f, Restore %.1f dB", x, y, z); }
}
static void fuzz() {
    uint32_t r = 77; auto u = [&] { r = r * 1664525u + 1013904223u; return float(r >> 8) / 16777216.0f; };
    bool ok = true; double pk = 0, cpu = 0;
    for (int t = 0; t < 48; t++) {
        const int rates[] = {44100, 48000, 96000, 22050}; const int sr = rates[t % 4]; Host h(sr); h.play = t % 3 != 0; h.bpm = 40 + 250 * u(); const size_t n = size_t(sr); Buf in = chord(1, sr), L, R;
        if (t % 5 == 1) for (size_t i = 0; i < n; i++) in[i] = 2.0f * (u() - 0.5f);
        if (t % 5 == 2) for (size_t i = 0; i < n; i++) in[i] = i % 1000 < 10 ? NAN : i % 777 < 3 ? INFINITY : 30 * in[i];
        if (t % 5 == 3) for (size_t i = 0; i < n; i++) in[i] = 0.9f * (i * 60 / sr % 2 ? 1 : -1);
        for (int k = 0; k < 6; k++) { for (int i = 0; i < kSound; i++) if (u() < 0.4f) { const auto& d = h.p->param(i); const float e = u(); h.p->set(i, d.toPlain(e < 0.15f ? 0.0f : e > 0.85f ? 1.0f : u())); } h.set("volume", 0); if (t % 7 == 0 && k == 3) h.p->reset(); h.run(in, in, L, R, 0);
            for (size_t i = 0; i < L.size(); i++) { if (h.p->get(kmix) <= 0) break; ok = ok && std::isfinite(L[i]) && std::isfinite(R[i]); pk = std::max(pk, double(std::fabs(L[i]))); } }
        cpu = std::max(cpu, h.total / h.heard * 44100 / sr);
    }
    CHECK(ok && pk < 1.0, "fuzz: 288 random settings with noise, NaN, clipping and squares, blocks 1..512: finite, peak %.2f, dearest %.1f %%", pk, 100 * cpu);
    // feedback: the leak bend with everything up, 60 s
    for (int mode : {0, 1, 2}) { Host h(44100); h.set("mode", float(mode)); h.set("mix", 100); h.set("bent", 1); h.set("b_leak", 100); h.set("clip", 60); h.go(chord(5, 44100)); Buf o = h.go(size_t(44100) * 60);
        CHECK(peakOf(o) < 1.0 && std::isfinite(o.back()), "Leak at 100 for 60 s of silence, mode %d: peak %.2f, last second %.1f dB", mode, peakOf(o), rmsDb(o, o.size() - 44100, o.size())); }
}
static void cpu() {
    // other programs run on this PC, so each block is timed five times over (the work is the same every time) and the
    // quickest of the five counts: that leaves the plugin's own cost of that block, spikes included
    for (int sr : {44100, 96000}) for (int block : {32, 128}) for (int mode : {0, 1, 2}) {
        std::vector<double> least; Buf in = chord(6, sr);
        for (int pass = 0; pass < 5; pass++) {
            Host h(sr); h.set("mode", float(mode)); h.set("mix", 100); h.set("gdens", 100); h.set("gsize", 300); h.set("scomb", 100); h.set("sblur", 50); h.set("sdrift", 50); h.set("noise", 40); h.set("slip", 50); h.set("press", 40); h.set("rate", 60);
            Buf L, R; h.run(in, in, L, R, block); h.times.clear(); h.run(in, in, L, R, block);
            if (least.empty()) least = h.times; else for (size_t i = 0; i < least.size(); i++) least[i] = std::min(least[i], h.times[i]);
        }
        double mean = 0; for (double t : least) mean += t; mean /= double(least.size());
        std::sort(least.begin(), least.end()); const double med = 100 * least[least.size() / 2], p99 = 100 * least[least.size() * 99 / 100], top = 100 * least.back();
        std::printf("INFO cpu %d Hz, block %3d, mode %d: mean %.2f %%, median block %.2f %%, 99th %.2f %%, dearest %.1f %%\n", sr, block, mode, 100 * mean, med, p99, top);
        if (sr == 44100) CHECK(100 * mean < 3 && top < 12, "cpu mode %d block %d: mean %.2f %%, dearest block %.1f %%", mode, block, 100 * mean, top);
    }
}
static double kdb(const Buf& a, const Buf& b, int sr, size_t from) {
    double e = 0; for (const Buf* x : {&a, &b}) { Svf h; OnePole lo; const float g = std::tan(kPi * 38 / sr); const float k = 1 - std::exp(-6.2832f * 1500 / sr); for (size_t i = 0; i < x->size(); i++) { float l, bp; const float v = (*x)[i]; h.run(g, 2.0f, v, l, bp); const float y = v - 2.0f * bp - l; const float z = y + 0.58f * (y - lo.lp(y, k)); if (i >= from) e += double(z) * z; } } return 10 * std::log10(e / double(a.size() - from) + 1e-12);
}
static void programs(int first, int count) {
    const int sr = 44100; const Buf in = chord(12, sr);
    const int total = int(sizeof factoryBank / sizeof factoryBank[0]);
    for (int k = first; k < std::min(total, first + count); k++) {
        Host h(sr); h.program(k); Buf L, R; h.run(in, in, L, R);
        const double d = kdb(L, R, sr, sr * 4) - kdb(in, in, sr, sr * 4), pk = std::max(peakOf(L), peakOf(R));
        Buf a, b; h.set("freeze", 1); h.run(Buf(sr * 4, 0), Buf(sr * 4, 0), a, b); const double fz = rmsDb(a, sr, a.size());
        bool ok = true; for (float x : L) ok = ok && std::isfinite(x);
        CHECK(ok && pk < 0.9 && d > -5 && d < 3, "%2d %-24s level %+5.1f dB  peak %.2f  frozen %6.1f dB  cpu %.2f %%", k, factoryBank[k].name, d, pk, fz, 100 * h.total / h.heard);
    }
}
static void bent() {
    const int sr = 44100; const Buf in = chord(4, sr);
    for (int mode : {0, 1, 2}) {
        Buf a, ar, b, br; { Host h(sr); h.set("mode", float(mode)); h.run(in, in, a, ar); }
        { Host h(sr); h.set("mode", float(mode)); for (const char* s : {"b_jump", "b_xtal", "b_rot", "b_leak", "b_starve", "b_crackle"}) h.set(s, 100); h.set("b_ram", 2); h.run(in, in, b, br); }
        double e = 0; for (size_t i = 0; i < a.size(); i++) e = std::max(e, double(std::fabs(a[i] - b[i]) + std::fabs(ar[i] - br[i]))); CHECK(e == 0, "Bend Off, all bends up, mode %d: bit for bit the same (%g)", mode, e);
        for (const char* s : {"b_jump", "b_xtal", "b_rot", "b_leak", "b_starve", "b_crackle", "b_ram"}) {
            Host h(sr); h.set("mode", float(mode)); h.set("bent", 1); h.set(s, std::string(s) == "b_ram" ? 2 : 80); Buf l, r; h.run(in, in, l, r); double diff = 0, pk = 0; for (size_t i = 0; i < l.size(); i++) { diff += std::fabs(l[i] - a[i]); pk = std::max(pk, double(std::fabs(l[i]))); }
            CHECK(diff / l.size() > 1e-4 && pk < 1.0, "%-9s is heard, mode %d: mean change %.4f, peak %.2f", s, mode, diff / l.size(), pk);
        }
    }
}
static void diceTest() {
    const int sr = 44100; Host h(sr); h.set("lkloop", 1); h.set("lkout", 1); h.go(chord(1, sr));
    float before[kSound]; for (int i = 0; i < kSound; i++) before[i] = h.p->get(i); h.set("dice", 1); h.go(chord(1, sr));
    int changed = 0; bool locked = true; for (int i = 0; i < kSound; i++) if (std::fabs(h.p->get(i) - before[i]) > 1e-3f) { changed++; }
    for (int i : {kstart, klength, kslip, kwindow, krate, kpress, kerode, ktone, kclip, kmix, kvolume}) locked = locked && std::fabs(h.p->get(i) - before[i]) < 1e-3f;
    CHECK(changed > 10 && locked && h.p->get(kdice) < 0.5f, "Dice with LOOP and OUT locked: %d changed, locked ones kept, key back up", changed);
}
// wet alone against the input, on steady, drum-like and loud-then-quiet playing, long-term (K-weighted)
static void wetTest() {
    const int sr = 44100; const Buf pad = chord(16, sr); Buf hits(sr * 16, 0), dyn = pad; Rng r;
    for (size_t i = 0; i < hits.size(); i++) { const size_t k = i % (sr / 2); if (k < 6000) hits[i] = r.bi() * 0.6f * std::exp(-float(k) / 900); }
    for (size_t i = 0; i < dyn.size(); i++) if ((i / (sr * 2)) % 4) dyn[i] *= 0.2f;       // 2 s loud, 6 s at -14 dB
    const Buf* in[3] = {&pad, &hits, &dyn}; const char* name[3] = {"pad", "hits", "dynamic"};
    for (int s = 0; s < 3; s++) {
        double worst = -99, sum = 0; const char* who = "";
        const int total = int(sizeof factoryBank / sizeof factoryBank[0]);
        for (int k = 0; k < total; k++) {
            Host h(sr); h.program(k); h.set("mix", 100); h.set("volume", 0); Buf L, R; h.run(*in[s], *in[s], L, R);
            const double d = kdb(L, R, sr, sr * 4) - kdb(*in[s], *in[s], sr, sr * 4); sum += d; if (d > worst) { worst = d; who = factoryBank[k].name; }
        }
        CHECK(worst < 0.5, "wet alone, %-7s: average %+.1f dB, loudest %+.1f dB (%s)", name[s], sum / total, worst, who);
    }
}
static void demos() {
    const int sr = 44100; Buf in = chord(16, sr); Buf hit(sr * 16, 0); Rng r; for (size_t i = 0; i < hit.size(); i++) { const size_t k = i % (sr / 2); if (k < 2500) hit[i] = r.bi() * 0.3f * std::exp(-float(k) / 500); }
    for (size_t i = 0; i < in.size(); i++) in[i] += hit[i];
    struct D { const char* name; int prog; const char* prog2; };
    int k = 0; for (const char* name : {"Morning Fog", "Glass Choir", "Old Reel", "Hold The Valley"}) {
        for (int j = 0; j < int(sizeof factoryBank / sizeof factoryBank[0]); j++) if (std::string(factoryBank[j].name) == name) {
            Host h(sr); h.program(j); Buf L, R, L2, R2; Buf a(in.begin(), in.begin() + sr * 8), b(in.begin() + sr * 8, in.end()); h.run(a, a, L, R); if (k == 3) { h.set("catch", 1); b.assign(sr * 8, 0); } h.run(b, b, L2, R2); L.insert(L.end(), L2.begin(), L2.end()); R.insert(R.end(), R2.begin(), R2.end());
            writeWav("build/demos/" + std::to_string(k + 1) + " " + name + ".wav", L, R, sr); k++;
        }
    }
    CHECK(k == 4, "%d demo WAVs", k);
}
int main(int n, char** a) {
    const std::string w = n > 1 ? a[1] : "seam";
    if (w == "seam") seam(); if (w == "speed") speedTest(); if (w == "still") still(); if (w == "stretch") stretch(); if (w == "pitch") pitchTest();
    if (w == "beat") beat(); if (w == "null") nullTest(); if (w == "fuzz") fuzz(); if (w == "cpu") cpu(); if (w == "bent") bent(); if (w == "dice") diceTest(); if (w == "demos") demos(); if (w == "wet") wetTest();
    if (w == "programs") programs(n > 2 ? std::atoi(a[2]) : 0, n > 3 ? std::atoi(a[3]) : 999);
    std::printf("%s: %d failed\n", w.c_str(), fails); return fails ? 1 : 0;
}
