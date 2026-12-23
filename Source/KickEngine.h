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

struct BusParams
{
    double clip = 0; bool eqOn = true;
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
    if (hz <= 0) return 110;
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
        if (z[i] > kSampleRate * 0.08 && std::abs (z[i + 1] - z[i] - T) < T * 0.14 && std::abs (z[i + 2] - z[i + 1] - T) < T * 0.14)
            return std::round (clampd (z[i] / kSampleRate * 1000, 80, 180));
    return 110;
}

// A loaded kick, immutable once built, so the audio thread can read it without locks.
struct Kick
{
    std::vector<float> l, r, mono;
    double hz = 0, start = 110, gain = 1;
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

// ---- output EQ and clip, shared by all voices ----------------------------------------------------
class Bus
{
public:
    static void setBand (Biquad& b, int i, const BusParams& p, double sr)
    {
        const Biquad::Type type[4] { Biquad::LowShelf, Biquad::Peak, Biquad::Peak, Biquad::HighShelf }; const auto k = (size_t) i;
        b.set (type[i], p.eqFreq[k], p.eqQ[k], p.eqGain[k], sr);
    }
    void reset() { for (auto& c : bands) for (auto& b : c) b.reset(); }
    void process (float* l, float* r, int n, const BusParams& p, double sr)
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
