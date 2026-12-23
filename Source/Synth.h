#pragma once
// Builds a whole kick, offline, from five layers. Each layer is synthesised or plays a sample.
#include <complex>
#include "KickEngine.h"

namespace tokk
{
enum Layer { Punch, Tok, Click, Tail, Texture, kLayers };

struct SynthDef { const char* id; const char* name; double lo, hi; bool log; const char* unit; int layer; };
// the 29 numbers of the punch and tail synths, in the order used by Seeds.h
inline constexpr SynthDef kSynth[29] {
    { "a1", "Snap", 1200, 7000, true, " Hz", Punch }, { "t1", "Snap time", 1.5, 7, true, " ms", Punch }, { "a2", "Sweep", 250, 1800, true, " Hz", Punch }, { "t2", "Sweep time", 9, 30, true, " ms", Punch }, { "a3", "Body", 50, 260, true, " Hz", Punch }, { "t3", "Body time", 22, 70, true, " ms", Punch },
    { "php", "Low cut", 60, 420, true, " Hz", Punch }, { "pdr", "Drive", 1, 40, true, "", Punch }, { "rf", "Tok freq", 450, 1300, true, " Hz", Punch }, { "rg", "Tok", 0, 20, false, " dB", Punch }, { "pn", "Noise", 0.01, 1.2, true, "", Punch }, { "ptm", "Decay", 25, 110, true, " ms", Punch }, { "phs", "Bright", -14, 14, false, " dB", Punch }, { "plv", "Level", 0.35, 1.2, false, "", -1 }, { "plo", "Thump", 0, 1, false, "", Punch },
    { "ca", "Crunch", 0.02, 2.5, true, "", Tail }, { "cd", "Crunch time", 50, 500, true, " ms", Tail }, { "chp", "Crunch low", 150, 900, true, " Hz", Tail }, { "clp", "Crunch high", 2500, 14000, true, " Hz", Tail }, { "tdr", "Drive", 1, 12, true, "", Tail }, { "asy", "Bias", 0, 0.5, false, "", Tail }, { "bf", "Growl freq", 280, 1100, true, " Hz", Tail }, { "bg", "Growl", -6, 16, false, " dB", Tail }, { "ths", "Bright", -26, 4, false, " dB", Tail },
    { "tst", "Start", 80, 128, false, " ms", -1 }, { "trs", "Attack", 4, 22, true, " ms", Tail }, { "tlv", "Level", 0.5, 1.1, false, "", -1 }, { "fdr", "Glue", 0.6, 2.5, true, "", -1 }, { "hfd", "Fade", 60, 900, true, " ms", Tail } };
inline double synthValue (int i, double u) { const auto& d = kSynth[i]; return d.log ? d.lo * std::pow (d.hi / d.lo, u) : d.lo + (d.hi - d.lo) * u; }

struct LayerState { bool on = true; double level = 1, tune = 0, from = 0, low = 20, high = 20000; std::shared_ptr<const Kick> sample; };

struct Model
{
    std::array<double, 29> s {};                    // real values, see kSynth
    std::array<LayerState, kLayers> layer;
    double tokPitch = 190, tokDecay = 35, tokSnap = 50, clickFreq = 4000, clickDecay = 3, texDecay = 200, texLow = 900;
    double start = 105, length = 392, drop = 0, bpm = 150;
    std::array<double, 5> volume { 1, 1, 1, 1, 1 }, pitch { 0, 0, 0, 0, 0 };   // drawn over the tail
    bool gateOn = true; double gateDepth = 0, gateRate = 4, gateWidth = 0.6, gateStep = 0;
    std::array<bool, 3> distOn { true, true, true }; std::array<int, 3> distType { 0, 1, 2 };
    std::array<double, 3> drive { 30, 35, 30 }, freq { 140, 850, 2400 }, boost { 6, 8, 8 };
    double distMix = 0, distTone = 0.62, ott = 0, width = 0.3;
    BusParams bus;
};
struct Rendered { std::vector<float> l, r; double hz = 0; };

namespace detail
{
inline void fft (std::vector<std::complex<double>>& a, bool inverse)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[i], a[j]); }
    for (size_t L = 2; L <= n; L <<= 1)
    {
        std::vector<std::complex<double>> w (L / 2); for (size_t k = 0; k < L / 2; ++k) w[k] = std::polar (1.0, (inverse ? kTau : -kTau) * (double) k / (double) L);
        for (size_t i = 0; i < n; i += L) for (size_t k = 0; k < L / 2; ++k) { const auto u = a[i + k], v = a[i + k + L / 2] * w[k]; a[i + k] = u + v; a[i + k + L / 2] = u - v; }
    }
}
inline std::vector<double> convolve (const std::vector<double>& x, const std::vector<double>& h)
{
    size_t N = 1; while (N < x.size() + h.size()) N <<= 1; std::vector<std::complex<double>> a (N); for (size_t i = 0; i < x.size(); ++i) a[i].real (x[i]); for (size_t i = 0; i < h.size(); ++i) a[i].imag (h[i]);
    fft (a, false); std::vector<std::complex<double>> c (N);
    for (size_t i = 0; i < N; ++i) { const auto p = a[i], q = std::conj (a[(N - i) & (N - 1)]); const std::complex<double> X = (p + q) * 0.5, H = (p - q) * std::complex<double> (0, -0.5); c[i] = X * H; }
    fft (c, true); std::vector<double> y (x.size()); for (size_t i = 0; i < y.size(); ++i) y[i] = c[i].real() / (double) N; return y;
}
struct Noise { unsigned s; explicit Noise (unsigned seed) : s (seed) {} double uni() { s = s * 1664525u + 1013904223u; return ((double) s + 0.5) / 4294967296.0; } double operator()() { return std::sqrt (-2 * std::log (uni())) * std::cos (kTau * uni()); } };
struct Env { double a, y = 0; Env (double hz, double sr) : a (1 - std::exp (-kTau * hz / sr)) {} double run (double x) { return y += (x - y) * a; } };
inline double curve (const std::array<double, 5>& c, double k) { const double p = clampd (k, 0, 1) * 4; const auto i = (size_t) std::min (3.0, std::floor (p)); return c[i] + (c[i + 1] - c[i]) * (p - (double) i); }

// compressor in three bands, up and down
inline void ott (std::vector<double>& x, double amount)
{
    const double sr = kSampleRate; Biquad l1, l2, h1, h2; l1.set (Biquad::LowPass, 130, 0.7, 0, sr); l2 = l1; h1.set (Biquad::HighPass, 2400, 0.7, 0, sr); h2 = h1; Env e[3] { { 28, sr }, { 28, sr }, { 28, sr } }; const double th[3] { -9, -20, -27 };
    for (auto& v : x) { double b[3]; b[0] = l2.run (l1.run (v)); b[2] = h2.run (h1.run (v)); b[1] = v - b[0] - b[2]; v = 0; for (int i = 0; i < 3; ++i) { const double d = 10 * std::log10 (std::max (1e-9, e[i].run (b[i] * b[i]))); v += b[i] * std::pow (10.0, clampd ((th[i] - d) * 0.6, -14, 12) * amount / 20); } }
}
} // namespace detail

inline Rendered render (const Model& m, double midiNote)
{
    using namespace detail;
    constexpr int OS = 4; const double sr = kSampleRate, S = sr * OS, dur = m.length / 1000, f0 = midiHz (midiNote); const int n = (int) (dur * sr), N = n * OS;
    auto P = [&] (int i) { return m.s[(size_t) i]; }; auto bq = [&] (Biquad::Type t, double f, double q, double db, double rate) { Biquad b; b.set (t, f, q, db, rate); return b; };
    std::vector<double> L ((size_t) N, 0.0), R ((size_t) N, 0.0); const double ts = m.start / 1000;
    auto punchGate = [&] (double t) { return clampd ((ts + 0.006 - t) / 0.012, 0, 1); };
    const auto &lp = m.layer[Punch], &lt = m.layer[Tail]; const bool synthPunch = lp.on && ! lp.sample, synthTail = lt.on && ! lt.sample;

    // the punch sweep; the synth tail's crunch grows out of it too, so it is always computed when either needs it
    std::vector<double> excite; double phaseAtStart = 0;
    if (synthPunch || synthTail)
    {
        excite.assign ((size_t) n, 0.0); Noise noise (4711); double held = 0, ph = 0;
        auto h1 = bq (Biquad::HighPass, P (6), 0.7, 0, S), r1 = bq (Biquad::Peak, P (8), 3, P (9), S), h2 = bq (Biquad::HighPass, P (6) * 0.8, 0.7, 0, S), r2 = bq (Biquad::Peak, P (8), 2.5, P (9) * 0.35, S), hs = bq (Biquad::HighShelf, 2500, 0.7, P (12), S), low = bq (Biquad::LowPass, 260, 0.7, 0, S);
        const double tune = std::pow (2.0, lp.tune / 12);
        for (int i = 0; i < N; ++i)
        {
            const double t = i / S, ms = t * 1000; if (i % OS == 0) held = noise();
            ph += (f0 + (P (0) * std::exp (-ms / P (1)) + P (2) * std::exp (-ms / P (3)) + P (4) * std::exp (-ms / P (5))) * tune) / S; if (t <= ts) phaseAtStart = ph;
            const double sw = std::sin (kTau * ph), env = std::exp (-ms / P (11)), x = (sw + held * 0.35 * P (10)) * env; if (i % OS == 0) excite[(size_t) (i / OS)] = x;
            if (! synthPunch) continue;
            const double q = hs.run (r2.run (h2.run (std::tanh (r1.run (h1.run (x)) * P (7))))) * std::sqrt (env), lo = low.run (std::tanh (sw * 1.5)) * clampd ((ms - 22) / 25, 0, 1) * P (14);
            const double y = (q * 0.55 + lo) * punchGate (t) * P (13) * lp.level; L[(size_t) i] += y; R[(size_t) i] += y;
        }
    }

    // ---- tail, kept apart so curves, gate and distortion only touch it
    std::vector<double> tl[2] { std::vector<double> ((size_t) N, 0.0), std::vector<double> ((size_t) N, 0.0) };
    const double gRate = m.bpm / 60 * m.gateRate, gd = m.gateOn ? m.gateDepth : 0;
    auto bend = [&] (double t) { const double k = (t - ts) / std::max (0.05, dur - ts), gx = t * gRate; return std::pow (2.0, (curve (m.pitch, k) - m.drop * k * k * k + (gd > 0 && ((int) gx & 1) ? m.gateStep : 0)) / 12); };
    if (synthTail)
    {
        std::vector<double> ir ((size_t) (P (16) * 2.5 / 1000 * sr)); Noise noise (991); double e = 0; for (size_t i = 0; i < ir.size(); ++i) { ir[i] = noise() * std::exp (-(double) i / sr * 3000 / P (16) / 1.4); e += ir[i] * ir[i]; }
        e = 1 / std::sqrt (e); if (ir.size() > (size_t) n) ir.resize ((size_t) n); for (auto& v : ir) v *= e; const auto cr = convolve (excite, ir);
        auto ch = bq (Biquad::HighPass, P (17), 0.7, 0, S), cl = bq (Biquad::LowPass, P (18), 0.7, 0, S), hh = bq (Biquad::HighPass, 200, 0.6, 0, S), bump = bq (Biquad::Peak, P (21), 1.2, P (22), S), hs = bq (Biquad::HighShelf, 2200, 0.7, P (23), S), ll = bq (Biquad::LowPass, 200, 0.6, 0, S);
        double ph = phaseAtStart - ts * f0; const double bias = std::tanh (P (20)), tune = std::pow (2.0, lt.tune / 12);
        for (int i = 0; i < N; ++i)
        {
            const double t = i / S, late = std::max (0.0, (t - ts) * 1000); const auto j = (size_t) (i / OS); const double u = (double) (i % OS) / OS, c0 = cr[j], c1 = j + 1 < cr.size() ? cr[j + 1] : 0;
            ph += f0 * (t > ts ? bend (t) * tune : 1.0) / S; const double c = cl.run (ch.run (c0 + (c1 - c0) * u)), y = std::tanh ((std::sin (kTau * ph) + c * P (15)) * P (19) + P (20)) - bias;
            const double hi = hs.run (bump.run (hh.run (y))), lo = ll.run (y), out = (lo + hi * (0.25 + 0.75 * std::exp (-late / P (28)))) * (1 - std::exp (-late / P (25))) * P (26) * lt.level;
            tl[0][(size_t) i] = tl[1][(size_t) i] = out;
        }
    }
    else if (lt.on)
    {
        const auto& k = *lt.sample; double rate = k.hz > 0 ? f0 / k.hz : std::pow (2.0, (midiNote - 29) / 12); if (k.hz > 0) { while (rate > 1.4143) rate /= 2; while (rate < 0.7071) rate *= 2; } rate *= std::pow (2.0, lt.tune / 12);
        const double at = lt.from / 1000 * sr, per = k.hz > 0 ? sr / k.hz : 1000, end = k.tailEnd (at), xf = std::min (per, 900.0), cycles = std::floor (((end - at) * 0.6 - xf) / per), loop = cycles > 0 ? cycles * per : 0; double pos = at;
        for (int i = (int) (ts * S); i < N; ++i)
        {
            const double t = i / S; double a = Kick::read (k.l, pos), b = Kick::read (k.r, pos);
            if (loop > 0 && pos > end - xf) { const double u = (pos - (end - xf)) / xf; a = a * (1 - u) + Kick::read (k.l, pos - loop) * u; b = b * (1 - u) + Kick::read (k.r, pos - loop) * u; }
            pos += rate * bend (t) / OS; if (loop > 0) while (pos >= end) pos -= loop; const double g = clampd ((t - ts) / 0.004, 0, 1) * k.gain * lt.level; tl[0][(size_t) i] = a * g; tl[1][(size_t) i] = b * g;
        }
    }
    if (lt.on)
    {
        const double mix = m.distMix;
        for (auto& x : tl)
        {
            Biquad e[3], dc1 = bq (Biquad::HighPass, 28, 0.7, 0, S), dc2 = dc1, tone = bq (Biquad::LowPass, 1500 * std::pow (2.0, m.distTone * 3.3), 0.7, 0, S), hc = bq (Biquad::HighPass, lt.low, 0.7, 0, S), lc = bq (Biquad::LowPass, lt.high, 0.7, 0, S); const double q[3] { 0.9, 1.3, 0.8 }, base[3] { 1, 0.4, 0.42 }; double g[3], ea = 1e-9, eb = 1e-9, gv = 1; for (int i = 0; i < 3; ++i) { e[i].set (Biquad::Peak, m.freq[(size_t) i], q[i], m.boost[(size_t) i], S); g[i] = driveGain (m.drive[(size_t) i]) * base[i]; }
            std::vector<double> wet; if (mix > 0) wet.resize (x.size());
            if (lt.low > 21) for (auto& v : x) v = hc.run (v); if (lt.high < 19000) for (auto& v : x) v = lc.run (v);
            if (mix > 0) { for (size_t i = 0; i < x.size(); ++i) { double v = x[i]; if (m.distOn[0]) v = shape (m.distType[0], e[0].run (v) * g[0]); v = dc1.run (v); if (m.distOn[1]) v = shape (m.distType[1], e[1].run (v) * g[1]); v = dc2.run (v); if (m.distOn[2]) v = shape (m.distType[2], e[2].run (v) * g[2]); wet[i] = v = tone.run (v); ea += x[i] * x[i]; eb += v * v; } const double k = std::sqrt (ea / eb); for (size_t i = 0; i < x.size(); ++i) x[i] = x[i] * (1 - mix) + wet[i] * k * mix; }
            for (int i = 0; i < N; ++i) { const double t = i / S, gx = t * gRate; if (gd > 0) gv += ((t > ts && gx - std::floor (gx) > m.gateWidth ? 1 - gd : 1) - gv) * 0.005; x[(size_t) i] *= gv * curve (m.volume, (t - ts) / std::max (0.05, dur - ts)); }
        }
        for (size_t i = 0; i < L.size(); ++i) { L[i] += tl[0][i]; R[i] += tl[1][i]; }
    }

    // ---- samples of the other layers, and the small synths
    for (int id : { (int) Punch, (int) Tok, (int) Click, (int) Texture })
    {
        const auto& a = m.layer[(size_t) id]; if (! a.on || (id == Punch && ! a.sample)) continue;
        Biquad f[4]; f[0] = f[1] = bq (Biquad::HighPass, a.low, 0.7, 0, S); f[2] = f[3] = bq (Biquad::LowPass, a.high, 0.7, 0, S); const bool lo = a.low > 21, hi = a.high < 19000; const double rate = std::pow (2.0, a.tune / 12) / OS; double pos = a.from / 1000 * sr, ph = 0, held = 0, g2 = 1; Noise noise (77 + (unsigned) id);
        auto n1 = bq (Biquad::HighPass, 900, 0.7, 0, S), n2 = bq (Biquad::Peak, 2100, 0.9, 7, S), ck = bq (Biquad::Peak, m.clickFreq, 1.2, 12, S), ck2 = bq (Biquad::HighPass, m.clickFreq * 0.4, 0.7, 0, S), th = bq (Biquad::HighPass, m.texLow, 0.7, 0, S);
        for (int i = 0; i < N; ++i)
        {
            const double t = i / S, ms = t * 1000; double x, y;
            if (a.sample) { x = Kick::read (a.sample->l, pos) * a.sample->gain; y = Kick::read (a.sample->r, pos) * a.sample->gain; pos += rate; if (pos > (double) a.sample->l.size()) break; }
            else
            {
                if (i % OS == 0) held = noise();
                if (id == Tok) { ph += m.tokPitch * std::pow (2.0, a.tune / 12) * (1 + 0.7 * std::exp (-ms / 6)) / S; const double b = std::sin (kTau * ph) * std::exp (-ms / m.tokDecay) + 0.6 * std::sin (kTau * ph * 1.82) * std::exp (-ms / m.tokDecay * 1.4), w = n2.run (n1.run (held)) * std::exp (-ms / m.tokDecay * 1.15) * m.tokSnap / 50; x = std::tanh ((b + w * 0.4) * 1.1) * 0.5; }
                else if (id == Click) x = ck2.run (ck.run (held)) * std::exp (-ms / m.clickDecay) * 0.25;
                else x = th.run (held) * std::exp (-std::max (0.0, ms - m.start * 0.5) / m.texDecay) * clampd (ms / m.start, 0, 1) * 0.12;
                y = x;
            }
            if (lo) { x = f[0].run (x); y = f[1].run (y); } if (hi) { x = f[2].run (x); y = f[3].run (y); }
            if (id == Punch) g2 = clampd ((ts + 0.01 - t) / 0.012, 0, 1);
            L[(size_t) i] += x * a.level * g2; R[(size_t) i] += y * a.level * g2;
        }
    }

    // ---- glue, back to normal rate, OTT, EQ, clip, width
    std::vector<double> out[2]; const double glue = P (27);
    for (int c = 0; c < 2; ++c)
    {
        auto& x = c ? R : L; auto a1 = bq (Biquad::LowPass, sr * 0.44, 0.54, 0, S), a2 = bq (Biquad::LowPass, sr * 0.44, 1.31, 0, S); auto& o = out[c]; o.resize ((size_t) n);
        for (int i = 0; i < N; ++i) { const double v = a2.run (a1.run (std::tanh (x[(size_t) i] * glue))); if (i % OS == OS - 1) o[(size_t) (i / OS)] = v; }
        if (m.ott > 0) ott (o, m.ott);
    }
    auto peak = [&] { double p = 1e-9; for (auto& o : out) for (double v : o) p = std::max (p, std::abs (v)); return p; };
    if (m.width > 0 && ! lt.sample)
    {
        auto h1 = bq (Biquad::HighPass, 350, 0.7, 0, sr); std::vector<double> hi (out[0].size()), d (180); for (size_t i = 0; i < hi.size(); ++i) hi[i] = h1.run (out[0][i]); Noise a (5); double e = 0; for (size_t i = 0; i < d.size(); ++i) { d[i] = a() * std::exp (-(double) i / 60); e += d[i] * d[i]; } for (auto& v : d) v *= m.width * 0.7 / std::sqrt (e);
        for (size_t i = 0; i < hi.size(); ++i) { double s = 0; for (size_t k = 0; k < d.size() && k <= i; ++k) s += hi[i - k] * d[k]; out[0][i] += s; out[1][i] -= s; }
    }
    Rendered y; y.hz = f0; double g = 1 / peak(); for (int c = 0; c < 2; ++c) { auto& v = c ? y.r : y.l; v.resize ((size_t) n); for (size_t i = 0; i < v.size(); ++i) v[i] = (float) (out[c][i] * g); }
    Bus bus; bus.process (y.l.data(), y.r.data(), n, m.bus, sr); double pk = 1e-9; for (size_t i = 0; i < y.l.size(); ++i) pk = std::max ({ pk, (double) std::abs (y.l[i]), (double) std::abs (y.r[i]) }); g = 0.97 / pk;
    for (size_t i = 0; i < y.l.size(); ++i) { const auto f = (float) (g * clampd ((dur - (double) i / sr) / 0.012, 0, 1)); y.l[i] *= f; y.r[i] *= f; }
    return y;
}
} // namespace tokk
