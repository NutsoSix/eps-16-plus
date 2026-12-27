#include "Factory.h"
#include <atomic>
#include <functional>

namespace eps
{
namespace
{
constexpr double kSr = 44100.0, kPi2 = 6.283185307179586;
using Buf = std::vector<double>;

struct Rng { uint32_t s = 22222; double operator()() { s = s * 1664525u + 1013904223u; return (double) (int32_t) s / 2147483648.0; } };
double hz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

std::shared_ptr<const Wave> finish (const Buf& b, double peak = 0.92)
{
    double m = 1e-9; for (double x : b) m = std::max (m, std::abs (x));
    auto w = std::make_shared<Wave>(); w->rate = kSr; w->pcm.resize (b.size());
    for (size_t i = 0; i < b.size(); ++i) w->pcm[i] = (int16_t) std::lround (b[i] / m * peak * 32767.0);
    return w;
}
struct Bq     // small state-variable filter: low, band, high
{
    double l = 0, b = 0;
    double run (double x, double fc, double q, int mode)
    {
        const double g = std::tan (kPi2 * 0.5 * std::min (fc, kSr * 0.45) / kSr), k = 1 / q, a = 1 / (1 + g * (g + k));
        const double v3 = x - l, v1 = a * b + g * a * v3, v2 = l + g * v1; b = 2 * v1 - b; l = 2 * v2 - l;
        return mode == 0 ? v2 : mode == 1 ? v1 : x - k * v1 - v2;
    }
};

// A partial: frequency, level, phase and its own decay (seconds to -60 dB, 0 = holds).
struct Partial { double f, a, ph, t60; };

// Attack part plus a loop of exactly one second: every held partial is moved to a whole number of
// cycles per second (at most half a hertz), so the loop closes without a seam.
struct Tone { Buf b; int loopStart = 0, loopEnd = 0; };
Tone additive (std::vector<Partial> ps, double attack, double pre, bool looped, double tail = 2.5)
{
    Tone t; const int pn = (int) (pre * kSr), n = pn + (int) (looped ? kSr : tail * kSr);
    t.b.assign ((size_t) n + 4, 0.0);
    for (auto p : ps)
    {
        if (p.f > 17500 || p.f < 15) continue;
        if (looped) p.f = std::max (1.0, std::round (p.f));
        double re = std::cos (p.ph), im = std::sin (p.ph); const double c = std::cos (kPi2 * p.f / kSr), s = std::sin (kPi2 * p.f / kSr);
        double e = p.a; const double dec = p.t60 > 0 ? std::pow (0.001, 1 / (p.t60 * kSr)) : 1.0;
        for (auto& x : t.b) { x += im * e; const double r = re * c - im * s; im = re * s + im * c; re = r; e *= dec; }
    }
    const int an = (int) (attack * kSr);
    for (int i = 0; i < an && i < n; ++i) { const double x = i / (double) an; t.b[(size_t) i] *= x * x * (3 - 2 * x); }
    if (looped) { t.loopStart = pn; t.loopEnd = pn + (int) kSr; }
    return t;
}
WaveSample zone (const Tone& t, int root, int lo, int hi, const char* name)
{
    WaveSample w; w.name = name; w.wave = finish (t.b); w.root = root; w.keyLo = lo; w.keyHi = hi;
    w.end = (int) w.wave->pcm.size(); w.loopStart = t.loopStart; w.loopEnd = t.loopEnd;
    w.loop = t.loopEnd > 0 ? loopFwd : loopOff;
    return w;
}
using Maker = std::function<Tone (double f, int root, Rng&)>;
std::shared_ptr<Instrument> keys (const std::string& name, const Maker& mk, const std::function<void (WaveSample&)>& fix, int first = 36, int last = 84, int step = 12)
{
    auto in = std::make_shared<Instrument>(); in->name = name; Rng r;
    for (int root = first; root <= last; root += step)
    {
        auto w = zone (mk (hz (root), root, r), root, root == first ? 0 : root - step / 2, root + step > last ? 127 : root + step / 2 - 1, name.c_str());
        fix (w); in->ws.push_back (w);
    }
    in->rowNotes = { 48, 51, 53, 55, 58, 60, 63, 65 };
    return in;
}
void amp (WaveSample& w, std::array<uint8_t, 5> hard, std::array<uint8_t, 5> time, double softness = 0.4)
{
    w.env[2].hard = hard; w.env[2].time = time;
    for (size_t i = 0; i < 5; ++i) w.env[2].soft[i] = (uint8_t) (hard[i] * (1 - softness));
}
void filt (WaveSample& w, int fc, int env, int kbd, std::array<uint8_t, 5> hard = { 127, 127, 90, 60, 40 }, std::array<uint8_t, 5> time = { 0, 18, 30, 40, 20 })
{
    w.filter = 2; w.fc1 = fc; w.fc2 = std::min (127, fc + 12); w.fc1Env = w.fc2Env = env; w.fc1Kbd = w.fc2Kbd = kbd;
    w.env[1].hard = hard; w.env[1].time = time; for (size_t i = 0; i < 5; ++i) w.env[1].soft[i] = (uint8_t) (hard[i] / 3);
}
std::vector<Partial> ensemble (double f, int voices, double cents, double tilt, Rng& r, double bright = 14000, int evenCut = 0)
{
    std::vector<Partial> p;
    for (int v = 0; v < voices; ++v)
    {
        const double d = voices > 1 ? (v / (double) (voices - 1) * 2 - 1) * cents + r() * cents * 0.3 : 0.0, fv = f * std::pow (2.0, d / 1200.0);
        for (int k = 1; k * fv < bright && k < 90; ++k)
            p.push_back ({ k * fv, std::pow ((double) k, -tilt) * (evenCut != 0 && k % 2 == 0 ? 0.12 : 1.0) / voices, r() * 3.14159, 0 });
    }
    return p;
}
double formant (double f, std::initializer_list<std::array<double, 3>> fs)
{
    double a = 0.012; for (auto& x : fs) a += x[2] * std::exp (-0.5 * std::pow ((f - x[0]) / x[1], 2.0)); return a;
}
Tone pluck (double f, double bright, double t60, double pick, Rng& r, double body = 0)     // struck string, damped partial by partial
{
    std::vector<Partial> p;
    for (int k = 1; k * f < 16000 && k < 100; ++k)
    {
        const double inh = std::sqrt (1 + 0.00012 * k * k), a = std::abs (std::sin (3.14159 * k * pick)) / std::pow ((double) k, bright);
        p.push_back ({ k * f * inh, a, r() * 0.5, t60 / (1 + 0.16 * k + 0.0004 * k * k) });
        if (body > 0) p.push_back ({ k * f * inh * 1.0009, a * 0.6, r() * 3, t60 * 1.3 / (1 + 0.12 * k) });
    }
    return additive (p, 0.0012, 0, false, std::min (4.0, t60 * 0.8));
}

// ---- drums ----
Buf blank (double s) { return Buf ((size_t) (s * kSr), 0.0); }
Buf kick (double f0, double f1, double sweep, double t60, double click, double dirt, Rng& r)
{
    Buf b = blank (t60 * 1.1); double ph = 0; Bq lp;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const double t = i / kSr, f = f1 + (f0 - f1) * std::exp (-t / sweep) + 160 * std::exp (-t / 0.004);
        ph += f / kSr; double x = std::sin (kPi2 * ph) * std::pow (0.001, t / t60);
        x += lp.run (r(), 3500, 0.8, 0) * click * std::exp (-t / 0.003);
        b[i] = std::tanh (x * (1 + dirt)) * std::min (1.0, (b.size() - i) / 600.0);
    }
    return b;
}
Buf snare (double f, double tone, double noise, double t60, double hp, double ring, Rng& r)
{
    Buf b = blank (t60 * 1.2); Bq h, bp, l; double p1 = 0, p2 = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const double t = i / kSr, bend = 1 + 0.6 * std::exp (-t / 0.012); p1 += f * bend / kSr; p2 += f * 1.593 * bend / kSr;
        const double n = r(); double x = (std::sin (kPi2 * p1) + 0.6 * std::sin (kPi2 * p2)) * tone * std::exp (-t / 0.055);
        x += (h.run (n, hp, 0.7, 2) * 0.7 + bp.run (n, 1900, 1.2, 1) * ring) * noise * (std::exp (-t / (t60 * 0.16)) * 0.75 + std::exp (-t / 0.012) * 0.6);
        b[i] = std::tanh (l.run (x, 13000, 0.7, 0) * 1.5) * std::min (1.0, (b.size() - i) / 500.0);
    }
    return b;
}
Buf metal (double t60, double hp, double base, double mix, Rng& r)          // six square waves and noise
{
    static const double ratio[6] { 2.0, 3.0, 4.16, 5.43, 6.79, 8.21 }; double ph[6] {};
    Buf b = blank (t60 * 1.05); Bq h, h2;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const double t = i / kSr; double x = 0;
        for (int k = 0; k < 6; ++k) { ph[k] += ratio[k] * base / kSr; ph[k] -= std::floor (ph[k]); x += ph[k] < 0.5 ? 1 : -1; }
        x = x / 6 * mix + r() * (1 - mix); x = h2.run (h.run (x, hp, 0.8, 2), hp * 0.9, 0.7, 2);
        b[i] = x * std::pow (0.001, t / t60) * std::min (1.0, (b.size() - i) / 400.0);
    }
    return b;
}
Buf clap (double t60, Rng& r)
{
    Buf b = blank (t60 * 1.2); Bq bp, h;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const double t = i / kSr; double e = 0; for (int k = 0; k < 4; ++k) { const double u = t - k * 0.0105; if (u >= 0) e = std::max (e, std::exp (-u / (k == 3 ? t60 * 0.17 : 0.004))); }
        const double n = r(); b[i] = (bp.run (n, 1250, 1.6, 1) + 0.35 * h.run (n, 2600, 0.7, 2)) * e;
    }
    return b;
}
Buf tom (double f, double t60, Rng& r) { auto b = kick (f * 1.7, f, 0.05, t60, 0.5, 0.2, r); return b; }
Buf blip (std::initializer_list<double> fs, double t60, double noise, Rng& r)
{
    Buf b = blank (t60 * 1.1); int k = 0;
    for (double f : fs) { ++k; for (size_t i = 0; i < b.size(); ++i) b[i] += std::sin (kPi2 * f * i / kSr) / k * std::pow (0.001, i / kSr / t60 * (1 + 0.2 * k)); }
    for (size_t i = 0; i < b.size(); ++i) b[i] += r() * noise * std::exp (-(double) i / kSr / 0.002);
    return b;
}
Buf shaker (double t60, double fc, Rng& r)
{
    Buf b = blank (t60 * 1.3); Bq h;
    for (size_t i = 0; i < b.size(); ++i) { const double t = i / kSr; b[i] = h.run (r(), fc, 1.2, 2) * std::min (1.0, t / 0.012) * std::exp (-std::max (0.0, t - 0.012) / (t60 * 0.18)); }
    return b;
}
Buf crunch (Buf b, int bits, int hold, double drive)        // older converters: fewer bits, lower clock
{
    double m = 1e-9; for (double x : b) m = std::max (m, std::abs (x)); const double q = std::pow (2.0, bits - 1); double h = 0;
    for (size_t i = 0; i < b.size(); ++i) { if (i % (size_t) hold == 0) h = std::round (std::tanh (b[i] / m * drive) * q) / q; b[i] = h; }
    return b;
}
Buf room (const Buf& in, double amount, double size, Rng& r)       // short early reflections printed into the sample
{
    Buf b (in.size() + (size_t) (size * kSr), 0.0); std::copy (in.begin(), in.end(), b.begin()); Bq lp; Buf wet (b.size(), 0.0);
    for (int k = 0; k < 60; ++k) { const double t = 0.004 + size * std::pow (std::abs (r()), 1.4); const size_t d = (size_t) (t * kSr); const double g = r() * std::exp (-3.5 * t / size); for (size_t i = 0; i < in.size() && i + d < b.size(); ++i) wet[i + d] += in[i] * g; }
    for (size_t i = 0; i < b.size(); ++i) b[i] += lp.run (wet[i], 5200, 0.7, 0) * amount;
    return b;
}
struct Hit { const char* name; int note; Buf b; int volume = 127, pan = 0, choke = 0; double gain = 1; };
std::shared_ptr<Instrument> kit (const std::string& name, std::vector<Hit> hits)
{
    auto in = std::make_shared<Instrument>(); in->name = name; in->kit = true;
    for (size_t i = 0; i < hits.size(); ++i)
    {
        auto& h = hits[i]; WaveSample w; w.name = h.name; w.wave = finish (h.b); w.root = h.note; w.keyLo = w.keyHi = h.note; w.end = (int) w.wave->pcm.size();
        w.volume = h.volume; w.pan = h.pan; w.choke = h.choke; w.gain = h.gain;
        w.env[2] = kEnvShapes[0].env; w.env[2].soft = { 30, 30, 30, 30, 30 }; w.env[2].time = { 0, 0, 0, 0, 40 }; w.env[2].mode = 0;
        if (i < 8) { in->rowNotes[i] = h.note; in->rowNames[i] = h.name; }
        in->ws.push_back (w);
    }
    return in;
}
std::vector<Hit> fullKit (int style)
{
    Rng r; r.s = 7000u + (uint32_t) style * 991u; std::vector<Hit> h;
    const bool e = style == 0, a = style == 1, c = style == 2;         // electro, room, crunch, tight
    h.push_back ({ "KICK", 36, e ? kick (130, 46, 0.045, 1.5, 0.2, 0.3, r) : a ? room (kick (170, 58, 0.03, 0.42, 1.2, 0.5, r), 0.5, 0.16, r) : c ? kick (210, 62, 0.022, 0.5, 1.6, 1.8, r) : kick (240, 52, 0.018, 0.34, 0.9, 0.8, r) });
    h.push_back ({ "SNARE", 38, e ? snare (182, 0.7, 0.8, 0.45, 1800, 0.2, r) : a ? room (snare (196, 0.9, 1.0, 0.42, 900, 0.8, r), 0.8, 0.22, r) : c ? room (snare (174, 1.0, 1.2, 0.36, 700, 1.1, r), 0.5, 0.12, r) : snare (228, 0.8, 1.0, 0.3, 1400, 0.5, r) });
    h.push_back ({ "CL HAT", 42, metal (e ? 0.09 : a ? 0.12 : 0.1, e ? 7600 : 6200, e ? 118 : 143, e ? 0.9 : 0.45, r), 118, 10, 1, 0.55 });
    h.push_back ({ "OP HAT", 46, metal (e ? 0.75 : 0.9, e ? 7200 : 6000, e ? 118 : 143, e ? 0.9 : 0.45, r), 118, 10, 1, 0.55 });
    h.push_back ({ "CLAP", 39, a ? room (clap (0.5, r), 0.6, 0.2, r) : clap (0.55, r), 127, -6, 0, 0.8 });
    h.push_back ({ "LO TOM", 41, tom (e ? 82 : 92, 0.7, r), 127, -20 });
    h.push_back ({ "HI TOM", 45, tom (e ? 140 : 156, 0.5, r), 127, 18 });
    h.push_back ({ "CRASH", 49, metal (2.6, 3600, 205, 0.3, r), 118, -14, 0, 0.6 });
    h.push_back ({ "RIM", 37, blip ({ 1700, 2480, 420 }, 0.05, 0.8, r), 127, 0, 0, 0.7 });
    h.push_back ({ "SNARE 2", 40, snare (240, 0.6, 1.1, 0.26, 2100, 0.3, r) });
    h.push_back ({ "MID TOM", 43, tom (118, 0.6, r), 127, 0 });
    h.push_back ({ "PEDAL HAT", 44, metal (0.06, 6400, 143, 0.5, r), 110, 10, 1, 0.5 });
    h.push_back ({ "RIDE", 51, metal (1.7, 5200, 262, 0.62, r), 118, 16, 0, 0.45 });
    h.push_back ({ "COWBELL", 56, blip ({ 562, 845, 1124, 1690 }, 0.35, 0.3, r), 118, 12, 0, 0.6 });
    h.push_back ({ "SHAKER", 54, shaker (0.14, 6000, r), 118, -20, 0, 0.5 });
    h.push_back ({ "CLAVE", 75, blip ({ 2490 }, 0.07, 0.1, r), 118, 14, 0, 0.6 });
    if (c) for (auto& x : h) x.b = crunch (x.b, 12, 2, 1.5);
    if (style == 3) for (auto& x : h) x.b = crunch (x.b, 13, 1, 1.1);
    return h;
}
std::vector<Hit> percussion()
{
    Rng r; r.s = 4711; std::vector<Hit> h;
    h.push_back ({ "LO CONGA", 36, blip ({ 176, 352, 494 }, 0.45, 0.7, r), 127, -14 }); h.push_back ({ "HI CONGA", 38, blip ({ 262, 530, 740 }, 0.32, 0.8, r), 127, 10 });
    h.push_back ({ "SLAP", 40, blip ({ 390, 1030, 1720 }, 0.12, 1.6, r), 127, 10 }); h.push_back ({ "SHAKER", 42, shaker (0.16, 6200, r), 118, -24, 0, 0.6 });
    h.push_back ({ "LO BONGO", 41, blip ({ 330, 660, 910 }, 0.2, 0.9, r), 127, 20 }); h.push_back ({ "HI BONGO", 43, blip ({ 470, 942, 1300 }, 0.16, 0.9, r), 127, 24 });
    h.push_back ({ "TIMBALE", 45, blip ({ 390, 611, 842, 1220 }, 0.45, 1.0, r), 127, -20 }); h.push_back ({ "COWBELL", 46, blip ({ 562, 845, 1124, 1690 }, 0.35, 0.3, r), 118, 0, 0, 0.7 });
    h.push_back ({ "LO AGOGO", 47, blip ({ 710, 1780, 2920 }, 0.4, 0.2, r), 118, 14, 0, 0.6 }); h.push_back ({ "HI AGOGO", 48, blip ({ 1060, 2660, 4380 }, 0.35, 0.2, r), 118, 14, 0, 0.6 });
    h.push_back ({ "TAMB", 49, metal (0.3, 6800, 330, 0.7, r), 118, -10, 0, 0.6 }); h.push_back ({ "CLAVE", 51, blip ({ 2490 }, 0.07, 0.1, r), 118, 0, 0, 0.7 });
    h.push_back ({ "TRIANGLE", 53, blip ({ 4120, 6780, 9340, 11210 }, 1.6, 0.1, r), 118, 16, 0, 0.4 }); h.push_back ({ "GUIRO", 55, shaker (0.3, 3600, r), 118, -16, 0, 0.5 });
    return h;
}

struct Entry { const char* name; std::function<std::shared_ptr<Instrument>()> make; };
const std::vector<Entry>& bank()
{
    static const std::vector<Entry> list {
        { "DRUMS 01", [] { return kit ("DRUMS 01", fullKit (2)); } },
        { "DRUMS 02 808ISH", [] { return kit ("DRUMS 02 808ISH", fullKit (0)); } },
        { "DRUMS 03 ROOM", [] { return kit ("DRUMS 03 ROOM", fullKit (1)); } },
        { "DRUMS 04 TIGHT", [] { return kit ("DRUMS 04 TIGHT", fullKit (3)); } },
        { "PERCUSSION", [] { return kit ("PERCUSSION", percussion()); } },
        { "UPRIGHT BASS", [] { return keys ("UPRIGHT BASS", [] (double f, int, Rng& r) { return pluck (f, 1.45, 3.2, 0.18, r, 1); }, [] (WaveSample& w) { amp (w, { 127, 127, 110, 80, 0 }, { 0, 20, 45, 55, 22 }); filt (w, 70, 34, 30); }, 28, 64); } },
        { "SYNTH BASS", [] { return keys ("SYNTH BASS", [] (double f, int, Rng& r) { auto p = ensemble (f, 2, 5, 1.0, r, 9000); p.push_back ({ f / 2, 0.5, 0, 0 }); return additive (p, 0.002, 0.05, true); }, [] (WaveSample& w) { amp (w, { 127, 127, 115, 105, 100 }, { 0, 12, 30, 40, 14 }); filt (w, 34, 72, 36, { 127, 127, 60, 26, 14 }, { 0, 14, 26, 36, 18 }); w.reso = 38; }, 24, 60); } },
        { "FM BASS", [] { return keys ("FM BASS", [] (double f, int, Rng&) { Tone t; t.b = Buf ((size_t) (kSr * 2.2)); for (size_t i = 0; i < t.b.size(); ++i) { const double s = i / kSr; t.b[i] = std::sin (kPi2 * f * s + (3.4 * std::exp (-s / 0.09) + 0.8 * std::exp (-s / 0.8)) * std::sin (kPi2 * f * 2 * s) + 1.2 * std::exp (-s / 0.03) * std::sin (kPi2 * f * 7 * s)) * std::exp (-s / 0.9) * std::min (1.0, s / 0.001); } return t; }, [] (WaveSample& w) { amp (w, { 127, 127, 120, 110, 100 }, { 0, 20, 40, 50, 16 }); }, 24, 60); } },
        { "808 SUB", [] { return keys ("808 SUB", [] (double f, int, Rng&) { Tone t; t.b = Buf ((size_t) (kSr * 3.5)); double ph = 0; for (size_t i = 0; i < t.b.size(); ++i) { const double s = i / kSr; ph += f * (1 + 1.6 * std::exp (-s / 0.012)) / kSr; t.b[i] = std::tanh (std::sin (kPi2 * ph) * 1.7) * std::exp (-s / 1.2); } return t; }, [] (WaveSample& w) { amp (w, { 127, 127, 127, 127, 127 }, { 0, 0, 0, 0, 26 }, 0.25); }, 24, 60); } },
        { "GRAND PIANO", [] { return keys ("GRAND PIANO", [] (double f, int root, Rng& r) { return pluck (f, 1.15 + (root - 36) * 0.011, 9.0 - (root - 36) * 0.09, 0.121, r, 1); }, [] (WaveSample& w) { amp (w, { 127, 127, 122, 110, 0 }, { 0, 30, 60, 78, 20 }, 0.5); filt (w, 84, 40, 24, { 127, 120, 90, 60, 40 }, { 0, 24, 50, 60, 20 }); }, 28, 100, 9); } },
        { "ELECTRIC PIANO", [] { return keys ("ELECTRIC PIANO", [] (double f, int, Rng&) { return additive ({ { f, 1, 0, 5 }, { 2 * f, 0.32, 0, 3 }, { 3 * f, 0.07, 0, 2 }, { 4 * f, 0.05, 0, 1.2 }, { 7.05 * f, 0.18, 0, 0.35 }, { 14.2 * f, 0.09, 0, 0.12 } }, 0.001, 0, false, 3.5); }, [] (WaveSample& w) { amp (w, { 127, 127, 118, 104, 0 }, { 0, 30, 60, 78, 22 }, 0.5); w.lfoWave = 1; w.lfoRate = 36; w.pitchLfo = 4; }); } },
        { "CLAV", [] { return keys ("CLAV", [] (double f, int, Rng& r) { return pluck (f, 0.62, 2.0, 0.07, r); }, [] (WaveSample& w) { amp (w, { 127, 127, 110, 80, 0 }, { 0, 20, 45, 50, 6 }); filt (w, 78, 40, 20); w.reso = 15; }); } },
        { "ORGAN 888", [] { return keys ("ORGAN 888", [] (double f, int, Rng& r) { std::vector<Partial> p; const double d[] { 0.5, 1, 1.5, 2, 3, 4, 5, 6, 8 }, l[] { 1, 1, 1, 0.5, 0.2, 0.28, 0.1, 0.1, 0.2 }; for (int i = 0; i < 9; ++i) p.push_back ({ f * d[i], l[i], r() * 3, 0 }); for (int i = 0; i < 6; ++i) p.push_back ({ f * (4 + i * 2.7), 0.35, r() * 3, 0.03 }); return additive (p, 0.002, 0.2, true); }, [] (WaveSample& w) { amp (w, { 120, 120, 120, 120, 120 }, { 0, 0, 0, 0, 4 }, 0.1); w.lfoWave = 1; w.lfoRate = 42; w.pitchLfo = 10; }); } },
        { "STRINGS", [] { return keys ("STRINGS", [] (double f, int, Rng& r) { return additive (ensemble (f, 7, 13, 1.05, r, 13000), 0.07, 0.15, true); }, [] (WaveSample& w) { amp (w, { 0, 127, 118, 112, 108 }, { 14, 30, 40, 40, 38 }); filt (w, 82, 24, 26, { 40, 127, 100, 90, 80 }, { 24, 40, 40, 40, 30 }); w.lfoWave = 1; w.lfoRate = 38; w.pitchLfo = 10; w.lfoDepth = 6; w.lfoDelay = 35; }); } },
        { "SLOW STRINGS", [] { return keys ("SLOW STRINGS", [] (double f, int, Rng& r) { return additive (ensemble (f, 8, 18, 1.2, r, 9000), 0.15, 0.2, true); }, [] (WaveSample& w) { w.env[2] = kEnvShapes[3].env; w.env[2].soft[0] = w.env[2].hard[0] = 0; w.env[2].time = { 34, 40, 40, 40, 52 }; filt (w, 66, 30, 26, { 20, 127, 110, 100, 90 }, { 50, 50, 40, 40, 40 }); }); } },
        { "CHOIR AAH", [] { return keys ("CHOIR AAH", [] (double f, int, Rng& r) { auto p = ensemble (f, 6, 15, 0.7, r, 6500); for (auto& x : p) x.a *= formant (x.f, { { 760, 130, 1 }, { 1180, 150, 0.6 }, { 2700, 260, 0.28 }, { 3500, 300, 0.12 } }); return additive (p, 0.09, 0.15, true); }, [] (WaveSample& w) { amp (w, { 0, 127, 120, 116, 112 }, { 30, 30, 40, 40, 42 }); w.lfoWave = 1; w.lfoRate = 36; w.pitchLfo = 10; w.lfoDepth = 10; w.lfoDelay = 40; }, 36, 84, 6); } },
        { "VOX OOH", [] { return keys ("VOX OOH", [] (double f, int, Rng& r) { auto p = ensemble (f, 5, 11, 0.9, r, 5000); for (auto& x : p) x.a *= formant (x.f, { { 360, 90, 1 }, { 820, 120, 0.35 }, { 2500, 240, 0.08 } }); return additive (p, 0.1, 0.15, true); }, [] (WaveSample& w) { amp (w, { 0, 127, 120, 116, 112 }, { 34, 30, 40, 40, 44 }); }, 36, 84, 6); } },
        { "BRASS SECTION", [] { return keys ("BRASS SECTION", [] (double f, int, Rng& r) { return additive (ensemble (f, 4, 9, 0.82, r, 12000), 0.02, 0.1, true); }, [] (WaveSample& w) { amp (w, { 40, 127, 118, 112, 108 }, { 9, 24, 40, 40, 16 }); w.env[1] = kEnvShapes[9].env; w.filter = 2; w.fc1 = 48; w.fc2 = 62; w.fc1Env = w.fc2Env = 66; w.fc1Kbd = w.fc2Kbd = 20; w.env[0].hard = { 0, 0, 0, 0, 0 }; w.lfoWave = 1; w.lfoRate = 38; w.pitchLfo = 10; }); } },
        { "ORCH HIT", [] { return keys ("ORCH HIT", [] (double f, int, Rng& r) { std::vector<Partial> p; for (double m : { 0.5, 1.0, 1.1892, 1.4983, 2.0, 2.9966, 4.0 }) { auto q = ensemble (f * m, 3, 14, 0.95, r, 11000); for (auto& x : q) { x.a *= 0.5; x.t60 = 1.1 + 1.2 / (1 + x.f / 900); } p.insert (p.end(), q.begin(), q.end()); } for (int i = 0; i < 60; ++i) p.push_back ({ 300 + 90.0 * i * (1 + 0.1 * r()), 0.12, r() * 3, 0.12 }); return additive (p, 0.003, 0, false, 1.4); }, [] (WaveSample& w) { amp (w, { 127, 127, 127, 127, 127 }, { 0, 0, 0, 0, 30 }); }, 36, 72, 12); } },
        { "FLUTE", [] { return keys ("FLUTE", [] (double f, int, Rng& r) { std::vector<Partial> p { { f, 1, 0, 0 }, { 2 * f, 0.28, 1, 0 }, { 3 * f, 0.09, 2, 0 }, { 4 * f, 0.03, 0, 0 } }; for (int i = 0; i < 160; ++i) p.push_back ({ f * (0.6 + 4.4 * std::abs (r())), 0.012, r() * 3, 0 }); for (int i = 0; i < 40; ++i) p.push_back ({ 900 + 4000 * std::abs (r()), 0.05, r() * 3, 0.1 }); return additive (p, 0.03, 0.15, true); }, [] (WaveSample& w) { amp (w, { 30, 127, 116, 110, 106 }, { 10, 26, 40, 40, 14 }); w.lfoWave = 1; w.lfoRate = 37; w.pitchLfo = 14; w.lfoDepth = 14; w.lfoDelay = 38; }, 60, 96); } },
        { "VIBES", [] { return keys ("VIBES", [] (double f, int, Rng&) { return additive ({ { f, 1, 0, 6 }, { 4 * f, 0.3, 0, 1.6 }, { 9.9 * f, 0.12, 0, 0.25 } }, 0.001, 0, false, 3.5); }, [] (WaveSample& w) { amp (w, { 127, 127, 118, 100, 0 }, { 0, 30, 60, 78, 40 }); w.lfoWave = 1; w.lfoRate = 34; w.lfoDepth = 40; w.ampSrc = mLfo; w.ampAmt = 14; }, 48, 84); } },
        { "MARIMBA", [] { return keys ("MARIMBA", [] (double f, int, Rng& r) { return additive ({ { f, 1, 0, 1.3 }, { 3.93 * f, 0.4, 0, 0.35 }, { 9.6 * f, 0.18, 0, 0.09 }, { 1400 + 200 * r(), 0.1, 0, 0.04 } }, 0.0008, 0, false, 1.4); }, [] (WaveSample& w) { amp (w, { 127, 127, 127, 127, 127 }, { 0, 0, 0, 0, 34 }); }, 48, 84); } },
        { "TINE BELLS", [] { return keys ("TINE BELLS", [] (double f, int, Rng& r) { std::vector<Partial> p; const double q[] { 1, 2.003, 2.76, 4.07, 5.4, 6.8, 8.93 }, a[] { 1, 0.4, 0.55, 0.3, 0.3, 0.16, 0.12 }; for (int i = 0; i < 7; ++i) { p.push_back ({ f * q[i], a[i], r(), 5.5 / (1 + i * 0.7) }); p.push_back ({ f * q[i] * 1.0013, a[i] * 0.5, r(), 5.5 / (1 + i * 0.6) }); } return additive (p, 0.0008, 0, false, 3.6); }, [] (WaveSample& w) { amp (w, { 127, 127, 118, 100, 0 }, { 0, 30, 60, 78, 46 }); }, 48, 96); } },
        { "NYLON GUITAR", [] { return keys ("NYLON GUITAR", [] (double f, int, Rng& r) { return pluck (f, 1.25, 3.4, 0.22, r); }, [] (WaveSample& w) { amp (w, { 127, 127, 118, 96, 0 }, { 0, 26, 50, 64, 16 }); filt (w, 86, 30, 20); }, 40, 84, 8); } },
        { "KOTO PLUCK", [] { return keys ("KOTO PLUCK", [] (double f, int, Rng& r) { return pluck (f, 0.85, 2.6, 0.09, r); }, [] (WaveSample& w) { amp (w, { 127, 127, 118, 96, 0 }, { 0, 26, 50, 64, 24 }); w.env[0].hard = w.env[0].soft = { 30, 0, 0, 0, 0 }; w.env[0].time = { 3, 0, 0, 0, 0 }; w.pitchEnv = 20; }, 48, 84, 8); } },
        { "SAW LEAD", [] { return keys ("SAW LEAD", [] (double f, int, Rng& r) { return additive (ensemble (f, 3, 8, 1.0, r, 16000), 0.002, 0.05, true); }, [] (WaveSample& w) { amp (w, { 127, 127, 118, 112, 110 }, { 0, 20, 40, 40, 14 }); filt (w, 70, 40, 30); w.reso = 28; w.lfoWave = 1; w.lfoRate = 40; w.pitchLfo = 20; }); } },
        { "SQUARE LEAD", [] { return keys ("SQUARE LEAD", [] (double f, int, Rng& r) { auto p = ensemble (f, 1, 0, 1.0, r, 15000, 1); return additive (p, 0.002, 0.05, true); }, [] (WaveSample& w) { amp (w, { 127, 127, 118, 112, 110 }, { 0, 20, 40, 40, 12 }); filt (w, 64, 36, 30); w.lfoWave = 1; w.lfoRate = 40; w.pitchLfo = 20; }); } },
        { "WARM PAD", [] { return keys ("WARM PAD", [] (double f, int, Rng& r) { auto p = ensemble (f, 6, 16, 1.3, r, 7000); auto q = ensemble (f / 2, 2, 7, 1.6, r, 2500); p.insert (p.end(), q.begin(), q.end()); return additive (p, 0.2, 0.2, true); }, [] (WaveSample& w) { amp (w, { 0, 127, 122, 118, 116 }, { 30, 30, 40, 40, 56 }); filt (w, 56, 40, 24, { 10, 127, 100, 80, 70 }, { 56, 60, 60, 40, 50 }); w.reso = 14; }); } },
        { "TRANSWAVE SWEEP", [] { return keys ("TRANSWAVE SWEEP", [] (double f, int, Rng&) {
              Tone t; const int n = (int) (kSr * 3); t.b.assign ((size_t) n + 4, 0.0); f = std::round (f * 1.0);     // a formant moving over a pulse, up and back
              for (int k = 1; k * f < 15000 && k < 100; ++k) { double re = 1, im = 0; const double c = std::cos (kPi2 * k * f / kSr), s = std::sin (kPi2 * k * f / kSr);
                  double g = 0; for (int i = 0; i < n + 4; ++i) { if (i % 32 == 0) { const double m = 0.5 - 0.5 * std::cos (kPi2 * i / n), fc = 300 * std::pow (18.0, m), d = std::log2 (k * f / fc); g = std::exp (-d * d * 3) + 0.1 / k; } t.b[(size_t) i] += im * g; const double r = re * c - im * s; im = re * s + im * c; re = r; } }
              t.loopStart = 0; t.loopEnd = n; return t; }, [] (WaveSample& w) { amp (w, { 0, 127, 120, 116, 114 }, { 16, 30, 40, 40, 46 }); w.lfoWave = 0; }); } },
        { "SQUARE ONE INIT", [] { return keys ("SQUARE ONE INIT", [] (double f, int, Rng& r) { return additive (ensemble (f, 1, 0, 1.0, r, 16000, 1), 0.001, 0.02, true); }, [] (WaveSample& w) { amp (w, { 127, 127, 127, 127, 127 }, { 0, 0, 0, 0, 4 }); }); } },
    };
    return list;
}
}

uint32_t nextUid() { static std::atomic<uint32_t> n { 1 }; return n++; }

const std::vector<std::string>& factoryNames()
{
    static const std::vector<std::string> n = [] { std::vector<std::string> v; for (auto& e : bank()) v.push_back (e.name); return v; }();
    return n;
}
std::shared_ptr<const Instrument> makeFactory (const std::string& name)
{
    for (auto& e : bank()) if (name == e.name) { auto i = e.make(); i->uid = nextUid(); i->source = name; 
        static const std::pair<const char*, double> level[] { { "SYNTH BASS", 1.7 }, { "SAW LEAD", 1.3 }, { "TRANSWAVE SWEEP", 1.9 }, { "CLAV", 1.0 }, { "WARM PAD", 1.2 }, { "SLOW STRINGS", 1.0 }, { "UPRIGHT BASS", 0.9 }, { "ORGAN 888", 0.42 }, { "CHOIR AAH", 0.8 }, { "BRASS SECTION", 0.75 } };
        double g = i->kit ? 1.0 : 0.6; for (auto& l : level) if (name == l.first) g = l.second;
        for (auto& w : i->ws) w.gain *= g;
        for (size_t k = 0; k < i->ws.size(); ++k) const_cast<Wave&> (*i->ws[k].wave).origin = "F:" + name + ":" + std::to_string (k);     // still ours alone here
        return i;
    }
    return nullptr;
}
std::shared_ptr<Instrument> instrumentFromWave (const std::string& name, std::shared_ptr<const Wave> w, int root)
{
    auto i = std::make_shared<Instrument>(); i->name = name; i->uid = nextUid();
    WaveSample s; s.name = name; s.wave = std::move (w); s.root = root; s.end = s.loopEnd = (int) s.wave->pcm.size(); s.env[2].time = { 0, 0, 0, 0, 12 };
    i->ws.push_back (s); i->rowNotes = { 60, 62, 63, 65, 67, 69, 70, 72 };
    return i;
}
SeqBank factorySequences()
{
    SeqBank b; const int s = kPpq / 4;
    for (int i = 0; i < kSequences; ++i) b.seq[(size_t) i].name = "SEQUENCE " + std::string (i + 1 < 10 ? "0" : "") + std::to_string (i + 1);
    const auto hits = [&] (Sequence& q, int trk, int note, const char* pat) { for (int i = 0; pat[i] != 0; ++i) if (pat[i] != '.') q.events.push_back ({ i * s, s / 2, (uint8_t) trk, (uint8_t) note, (uint8_t) (pat[i] == 'X' ? 120 : pat[i] == 'o' ? 62 : 92) }); };
    const auto line = [&] (Sequence& q, int trk, std::initializer_list<std::array<int, 3>> n, int vel) { for (auto& x : n) q.events.push_back ({ x[0] * s, x[2] * s - 6, (uint8_t) trk, (uint8_t) x[1], (uint8_t) vel }); };
    auto& a = b.seq[0]; a.name = "BOOM BAP"; a.bars = 2;
    hits (a, 0, 36, "X......x..X.....X..x...x..X....."); hits (a, 0, 38, "....X.......X..o....X..o....X..."); hits (a, 0, 42, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x..."); hits (a, 0, 46, "..............................x.");
    line (a, 1, { { 0, 36, 3 }, { 7, 36, 2 }, { 10, 39, 3 }, { 16, 36, 3 }, { 19, 34, 2 }, { 23, 34, 2 }, { 26, 31, 4 } }, 105);
    line (a, 2, { { 0, 60, 6 }, { 0, 63, 6 }, { 0, 67, 6 }, { 0, 70, 6 }, { 10, 60, 4 }, { 10, 63, 4 }, { 10, 67, 4 }, { 16, 58, 6 }, { 16, 62, 6 }, { 16, 65, 6 }, { 26, 55, 5 }, { 26, 58, 5 }, { 26, 62, 5 } }, 80);
    auto& c = b.seq[1]; c.name = "NEW JACK"; c.bars = 1;
    hits (c, 0, 36, "X..x..x...X..x.."); hits (c, 0, 38, "....X.......X..o"); hits (c, 0, 42, "xoxoxoxoxoxoxoxo"); hits (c, 0, 39, "....x.......x...");
    line (c, 1, { { 0, 36, 2 }, { 3, 36, 1 }, { 6, 39, 2 }, { 10, 41, 2 }, { 13, 43, 2 } }, 110);
    auto& d = b.seq[2]; d.name = "FOUR FLOOR"; d.bars = 1;
    hits (d, 0, 36, "X...X...X...X..."); hits (d, 0, 39, "....x.......x..."); hits (d, 0, 46, "..x...x...x...x."); hits (d, 0, 42, "x..xx..xx..xx..x");
    line (d, 1, { { 2, 36, 1 }, { 6, 36, 1 }, { 10, 36, 1 }, { 14, 34, 1 } }, 110);
    for (auto& q : b.seq) q.sort();
    b.song = { { 0, 2 }, { 1, 2 } };
    return b;
}
}
