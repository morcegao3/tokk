#pragma once
// Tokk kick engine. Plain C++, no JUCE: everything here runs in real time, sample by sample.
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace tokk
{
constexpr double kTau = 6.283185307179586;
constexpr double kSampleRate = 44100.0;   // loaded kicks are always converted to this rate
inline double clampd (double x, double a, double b) { return x < a ? a : x > b ? b : x; }
inline double midiHz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }
inline double hardClip (double x) { return x > 1 ? 1 : x < -1 ? -1 : 1.5 * x - 0.5 * x * x * x; }
inline double driveGain (double d) { return 1.0 + (d / 100.0) * (d / 100.0) * 45.0; }

struct Biquad
{
    enum Type { LowPass, HighPass, Peak, LowShelf, HighShelf };
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }
    void set (Type type, double f, double q, double db, double sr)
    {
        const double w = kTau * clampd (f, 10, sr * 0.45) / sr, c = std::cos (w), al = std::sin (w) / (2 * q), A = std::pow (10.0, db / 40);
        double n0, n1, n2, d0, d1, d2;
        if (type == Peak)          { n0 = 1 + al * A; n1 = -2 * c; n2 = 1 - al * A; d0 = 1 + al / A; d1 = n1; d2 = 1 - al / A; }
        else if (type == LowPass)  { n1 = 1 - c; n0 = n2 = n1 / 2; d0 = 1 + al; d1 = -2 * c; d2 = 1 - al; }
        else if (type == HighPass) { n1 = -(1 + c); n0 = n2 = -n1 / 2; d0 = 1 + al; d1 = -2 * c; d2 = 1 - al; }
        else
        {
            const double h = type == HighShelf ? -1 : 1, r = 2 * std::sqrt (A) * al, P = A + 1, M = (A - 1) * h;
            n0 = A * (P - M * c + r); n1 = 2 * A * (M - P * c) * 1.0; n2 = A * (P - M * c - r);
            d0 = P + M * c + r; d1 = -2 * (M + P * c); d2 = P + M * c - r;
        }
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }
    double run (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    double magDb (double f, double sr) const
    {
        const double w = kTau * f / sr, c = std::cos (w), s = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double n = std::pow (b0 + b1 * c + b2 * c2, 2) + std::pow (b1 * s + b2 * s2, 2), d = std::pow (1 + a1 * c + a2 * c2, 2) + std::pow (a1 * s + a2 * s2, 2);
        return 10 * std::log10 (n / d + 1e-12);
    }
};

inline double shape (int type, double x)
{
    switch (type)
    {
        case 0:  return std::tanh (x + 0.18) - 0.178;                                              // Tube
        case 1:  return hardClip (x);                                                              // Hard clip
        case 2:  return std::tanh (x);                                                             // Soft clip
        case 3:  return std::sin (4.2 * std::tanh (x * 0.4));                                      // Foldback
        case 4:  return x > 0 ? 1 - std::exp (-x * 1.6) : -0.75 * (1 - std::exp (x * 3));          // Fuzz
        default: return std::round (std::tanh (x) * 5) / 5;                                        // Bitcrush
    }
}

struct Params
{
    double punchLevel = 100, punchTune = 0, pogo = 0;
    double tailLevel = 100, tailStart = 70, length = 392, tailTune = 0, drop = 0;
    bool gateOn = true; double gateDepth = 0, gateRate = 4, gateWidth = 60, gateStep = 0;
    std::array<bool, 3> distOn { true, true, true };
    std::array<int, 3> distType { 0, 1, 2 };
    std::array<double, 3> drive { 48, 52, 42 }, freq { 140, 850, 2400 }, boost { 8, 11, 13 };
    double distMix = 0, tone = 62, clip = 0;
    bool eqOn = true;
    std::array<double, 4> eqFreq { 60, 300, 2000, 8000 }, eqGain { 0, 0, 0, 0 }, eqQ { 0.7, 1, 1, 0.7 };
};

// ---- analysis of a loaded kick -------------------------------------------------------------
// Fundamental of the tail by autocorrelation, measured late so the pitch has settled. 0 = not found.
inline double detectPitch (const std::vector<float>& src)
{
    const int dec = 8, a = (int) std::min (src.size() * 0.48, kSampleRate * 0.2);
    const int n = std::min (((int) src.size() - a) / dec, 2048);
    if (n < 300) return 0;
    Biquad l1, l2, h; l1.set (Biquad::LowPass, 170, 0.7, 0, kSampleRate); l2 = l1; h.set (Biquad::HighPass, 28, 0.7, 0, kSampleRate);
    std::vector<double> y ((size_t) n, 0.0);
    for (int i = 0; i < a + n * dec; ++i)
    {
        const double v = h.run (l2.run (l1.run (src[(size_t) i])));
        if (i >= a) y[(size_t) ((i - a) / dec)] += v / dec;
    }
    const double r = kSampleRate / dec; const int lo = (int) (r / 260), hi = std::min ((int) (r / 28), n / 2);
    std::vector<double> c ((size_t) hi + 2, 0.0); double best = 0;
    for (int L = lo; L <= hi; ++L)
    {
        double s = 0, e = 0, g = 0;
        for (int i = 0; i + L < n; ++i) { const double p = y[(size_t) i], q = y[(size_t) (i + L)]; s += p * q; e += p * p; g += q * q; }
        c[(size_t) L] = s / std::sqrt (e * g + 1e-12); best = std::max (best, c[(size_t) L]);
    }
    if (best < 0.6) return 0;
    for (int L = lo + 1; L < hi; ++L)
    {
        const double p = c[(size_t) L - 1], q = c[(size_t) L], s = c[(size_t) L + 1];
        if (q > best * 0.93 && q >= p && q >= s) { const double d = p - 2 * q + s; return r / (L + (d != 0 ? 0.5 * (p - s) / d : 0)); }
    }
    return 0;
}

// Where the tail starts, in ms: the first point where cycles already last as long as the final note.
inline double findTailStart (const std::vector<float>& x, double hz)
{
    if (hz <= 0) return 70;
    Biquad a, b; a.set (Biquad::LowPass, hz * 2.2, 0.7, 0, kSampleRate); b = a;
    std::vector<double> z; double last = 0;
    for (size_t i = 0; i < std::min (x.size(), (size_t) (kSampleRate * 0.5)); ++i)
    {
        const double y = b.run (a.run (x[i]));
        if (last < 0 && y >= 0) z.push_back ((double) i - y / (y - last));
        last = y;
    }
    const double T = kSampleRate / hz;
    for (size_t i = 0; i + 2 < z.size(); ++i)
        if (z[i] > kSampleRate * 0.03 && std::abs (z[i + 1] - z[i] - T) < T * 0.14 && std::abs (z[i + 2] - z[i + 1] - T) < T * 0.14)
            return std::round (clampd (z[i] / kSampleRate * 1000, 35, 180));
    return 70;
}

// A loaded kick, immutable once built, so the audio thread can read it without locks.
struct Kick
{
    std::vector<float> l, r, mono;
    double hz = 0, start = 70;
    std::vector<double> env;                    // RMS every 10 ms, to find where the tail fades out
    static constexpr int kWin = 441;

    void analyse()
    {
        mono.resize (l.size()); for (size_t i = 0; i < l.size(); ++i) mono[i] = 0.5f * (l[i] + r[i]);
        env.clear(); for (size_t i = 0; i + kWin <= mono.size(); i += kWin) { double s = 0; for (size_t j = 0; j < kWin; ++j) s += mono[i + j] * mono[i + j]; env.push_back (std::sqrt (s / kWin)); }
        hz = detectPitch (mono); start = findTailStart (mono, hz);
    }
    // end of the usable tail, in samples; three-window average rides over the wave's own cycles
    double tailEnd (double from) const
    {
        const int a = (int) (from / kWin), n = (int) env.size(); if (a >= n - 3) return std::max (0.0, (double) l.size() - 2);
        auto e = [this] (int i) { return env[(size_t) i] + env[(size_t) i + 1] + env[(size_t) i + 2]; };
        double ref = 1e-6; for (int i = a; i + 2 < n; ++i) ref = std::max (ref, e (i));
        int k = n - 3; while (k > a && e (k) < ref * 0.5) --k;
        return std::min ((double) l.size() - 2, (double) (k + 3) * kWin);
    }
    static double read (const std::vector<float>& v, double pos)
    {
        const auto i = (long long) std::floor (pos); if (i < 0 || i + 1 >= (long long) v.size()) return 0;
        return v[(size_t) i] + (v[(size_t) i + 1] - v[(size_t) i]) * (pos - (double) i);
    }
};

// ---- one playing kick ------------------------------------------------------------------------
class Voice
{
public:
    void start (std::shared_ptr<const Kick> k, int midiNote, double velocityGain, double sampleRate, const Params& p)
    {
        kick = std::move (k); note = midiNote; vel = velocityGain; sr = sampleRate; t = 0; fade = 1; fadeStep = 0; gv = 1; levA = levB = 0;
        gap = p.tailStart / 1000; const double at = gap * kSampleRate;
        rate = kick->hz > 0 ? midiHz (note) / kick->hz : std::pow (2.0, (note - 29) / 12.0);
        if (kick->hz > 0) { while (rate > 1.4143) rate /= 2; while (rate < 0.7071) rate *= 2; }   // nearest octave
        const double per = kick->hz > 0 ? kSampleRate / kick->hz : 1000;
        end = kick->tailEnd (at); xf = std::min (per, 900.0);
        const double cycles = std::floor (((end - at) * 0.6 - xf) / per); loop = cycles > 0 ? cycles * per : 0;
        posP = 0; posT = at - kFade * kSampleRate;
        for (auto& c : ch) c.reset();
        prev = { 0, 0 };
    }
    bool active() const { return kick != nullptr; }
    void stop() { kick.reset(); }
    void choke() { if (active() && fadeStep == 0) fadeStep = 1.0 / (0.004 * sr); }
    bool choking() const { return fadeStep > 0; }
    double timeMs() const { return t * 1000; }
    int getNote() const { return note; }

    // adds to l/r
    void render (float* l, float* r, int n, const Params& p, double bpm)
    {
        if (! active()) return;
        const double S = sr * 4, mix = p.distMix / 100, dur = p.length / 1000, gRate = bpm / 60 * p.gateRate, gd = p.gateOn ? p.gateDepth / 100 : 0;
        const double rP = std::pow (2.0, p.punchTune / 12), rT = rate * std::pow (2.0, p.tailTune / 12), step = std::pow (2.0, p.gateStep / 12), inc = kSampleRate / sr;
        const double pl = p.punchLevel / 100 * vel, tl = p.tailLevel / 100 * vel, smooth = 1 - std::exp (-1 / (0.0011 * sr)), lev = 1 - std::exp (-1 / (0.05 * sr));
        std::array<double, 3> g {}; for (size_t i = 0; i < 3; ++i) g[i] = driveGain (p.drive[i]) * (i == 0 ? 1.0 : i == 1 ? 0.4 : 0.42);
        if (mix > 0) for (auto& c : ch) c.set (p, S, sr);

        for (int i = 0; i < n; ++i)
        {
            if (t > dur || fade <= 0) { stop(); return; }
            const double k = clampd ((t - gap) / std::max (0.05, dur - gap), 0, 1), gx = t * gRate; const bool inTail = gd > 0 && t > gap; const int cut = (int) gx;
            double a[2] { 0, 0 }, b[2] { 0, 0 };
            if (t < gap + kFade)
            {
                const double w = clampd ((gap - t) / kFade, 0, 1); a[0] = Kick::read (kick->l, posP) * w; a[1] = Kick::read (kick->r, posP) * w;
                posP += rP * (1 + p.pogo / 100 * 3 * std::exp (-t / 0.008)) * inc;
            }
            if (t >= gap - kFade)
            {
                b[0] = Kick::read (kick->l, posT); b[1] = Kick::read (kick->r, posT);
                if (loop > 0 && posT > end - xf)      // tail too short for this note: repeat whole cycles, crossfaded
                {
                    const double u = (posT - (end - xf)) / xf;
                    b[0] = b[0] * (1 - u) + Kick::read (kick->l, posT - loop) * u; b[1] = b[1] * (1 - u) + Kick::read (kick->r, posT - loop) * u;
                }
                posT += rT * (inTail && (cut & 1) ? step : 1.0) * (p.drop > 0 ? std::pow (2.0, -p.drop * k * k * k / 12) : 1.0) * inc;
                if (loop > 0) while (posT >= end) posT -= loop;
            }
            gv += ((inTail && gx - cut > p.gateWidth / 100 ? 1 - gd : 1.0) - gv) * smooth;
            const double wt = clampd ((t - gap + kFade) / kFade, 0, 1) * gv; b[0] *= wt; b[1] *= wt;

            if (mix > 0)   // parallel distortion, tail only, kept at the level of the clean signal
            {
                double w[2];
                for (size_t c = 0; c < 2; ++c) { w[c] = ch[c].run (prev[c], b[c], p, g); prev[c] = b[c]; }
                levA += (b[0] * b[0] + b[1] * b[1] - levA) * lev; levB += (w[0] * w[0] + w[1] * w[1] - levB) * lev;
                const double m = std::min (4.0, std::sqrt ((levA + 1e-9) / (levB + 1e-9)));
                for (int c = 0; c < 2; ++c) b[c] = b[c] * (1 - mix) + w[c] * m * mix;
            }
            const double out = clampd ((dur - t) / 0.015, 0, 1) * fade;
            l[i] += (float) ((a[0] * pl + b[0] * tl) * out); r[i] += (float) ((a[1] * pl + b[1] * tl) * out);
            t += 1 / sr; fade -= fadeStep;
        }
    }

private:
    static constexpr double kFade = 0.004;
    struct Channel
    {
        std::array<Biquad, 3> eq; Biquad dc1, dc2, tone, aa1, aa2;
        void reset() { for (auto& e : eq) e.reset(); for (auto* b : { &dc1, &dc2, &tone, &aa1, &aa2 }) b->reset(); }
        void set (const Params& p, double S, double sr)
        {
            const double q[3] { 0.9, 1.3, 0.8 };
            for (size_t i = 0; i < 3; ++i) eq[i].set (Biquad::Peak, p.freq[i], q[i], p.distOn[i] ? p.boost[i] : 0, S);
            dc1.set (Biquad::HighPass, 28, 0.7, 0, S); dc2.set (Biquad::HighPass, 28, 0.7, 0, S);
            tone.set (Biquad::LowPass, 1500 * std::pow (2.0, p.tone / 100 * 3.3), 0.7, 0, S);
            aa1.set (Biquad::LowPass, sr * 0.42, 0.54, 0, S); aa2.set (Biquad::LowPass, sr * 0.42, 1.31, 0, S);
        }
        double run (double from, double to, const Params& p, const std::array<double, 3>& g)
        {
            double v = 0;
            for (int o = 1; o <= 4; ++o)          // 4x oversampling
            {
                v = from + (to - from) * o / 4;
                if (p.distOn[0]) v = shape (p.distType[0], eq[0].run (v) * g[0]);
                v = dc1.run (v);
                if (p.distOn[1]) v = shape (p.distType[1], eq[1].run (v) * g[1]);
                v = dc2.run (v);
                if (p.distOn[2]) v = shape (p.distType[2], eq[2].run (v) * g[2]);
                v = aa2.run (aa1.run (tone.run (v)));
            }
            return v;
        }
    };
    std::shared_ptr<const Kick> kick;
    std::array<Channel, 2> ch; std::array<double, 2> prev { 0, 0 };
    double sr = 44100, t = 0, gap = 0.07, rate = 1, end = 0, xf = 0, loop = 0, posP = 0, posT = 0, gv = 1, vel = 1, fade = 1, fadeStep = 0, levA = 0, levB = 0;
    int note = 29;
};

// ---- output EQ and clip, shared by all voices ----------------------------------------------------
class Bus
{
public:
    static void setBand (Biquad& b, int i, const Params& p, double sr)
    {
        const Biquad::Type type[4] { Biquad::LowShelf, Biquad::Peak, Biquad::Peak, Biquad::HighShelf }; const auto k = (size_t) i;
        b.set (type[i], p.eqFreq[k], p.eqQ[k], p.eqGain[k], sr);
    }
    void reset() { for (auto& c : bands) for (auto& b : c) b.reset(); }
    void process (float* l, float* r, int n, const Params& p, double sr)
    {
        const double c = p.clip / 100; float* chan[2] { l, r };
        for (size_t k = 0; k < 2; ++k)
        {
            if (p.eqOn) for (int b = 0; b < 4; ++b)
            {
                auto& f = bands[k][(size_t) b]; if (std::abs (p.eqGain[(size_t) b]) < 0.01) { f.reset(); continue; }
                setBand (f, b, p, sr); for (int i = 0; i < n; ++i) chan[k][i] = (float) f.run (chan[k][i]);
            }
            for (int i = 0; i < n; ++i) { const double v = chan[k][i]; chan[k][i] = (float) ((c > 0 ? hardClip (v * (1 + c * 2) * 0.667) * c + v * (1 - c) : v) * 0.97); }
        }
    }
private:
    std::array<std::array<Biquad, 4>, 2> bands;
};
} // namespace tokk
