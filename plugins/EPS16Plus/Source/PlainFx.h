// Effects for a machine without its ROM file: a plain hall, room, delay and chorus. These are this
// plugin's own; the Ensoniq programs only run from the user's ROM.
#pragma once
#include <array>
#include <cmath>
#include <vector>

namespace eps
{
class PlainFx
{
public:
    static constexpr int kCount = 4;
    static const char* name (int i) { static const char* const n[] = { "HALL (BUILT-IN)", "ROOM (BUILT-IN)", "STEREO DELAY (BUILT-IN)", "CHORUS+REVERB (BUILT-IN)" }; return n[i & 3]; }
    static const char* param (int i) { static const char* const n[] = { "MIX BUS1", "MIX BUS2", "MIX BUS3", "DECAY / FEEDBACK", "DAMPING", "TIME / RATE" }; return n[i % 6]; }
    static constexpr int kParams = 6;
    void prepare (double rate)
    {
        fs = rate; static const double ms[8] { 37.1, 41.9, 47.3, 53.9, 59.3, 67.1, 73.7, 83.1 };
        for (int i = 0; i < 8; ++i) { line[i].assign ((size_t) (ms[i] * 0.001 * fs) + 1, 0.0f); lp[i] = 0; idx[i] = 0; }
        dly[0].assign ((size_t) (fs * 2.1), 0.0f); dly[1] = dly[0]; w = 0; ph = 0;
    }
    void process (int type, const float* in, const int* v, float& l, float& r)
    {
        float dl = 0, dr = 0, sl = 0, sr = 0;
        for (int b = 0; b < 3; ++b) { const float x = (float) v[b] / 127.0f, wet = std::sqrt (x), dry = std::sqrt (1 - x); dl += in[b * 2] * dry; dr += in[b * 2 + 1] * dry; sl += in[b * 2] * wet; sr += in[b * 2 + 1] * wet; }
        const float fb = (float) v[3] / 127.0f, damp = 0.05f + 0.8f * (float) v[4] / 127.0f; const int n = (int) dly[0].size();
        if (type == 2)
        {
            const int d = std::max (1, (int) (fs * (0.02 + 1.0 * v[5] / 127.0)));
            const float a = dly[0][(size_t) ((w - d + n) % n)], b = dly[1][(size_t) ((w - d + n) % n)];
            lp[0] += (1 - damp) * (a - lp[0]); lp[1] += (1 - damp) * (b - lp[1]);
            dly[0][(size_t) w] = sl + lp[1] * fb * 0.95f; dly[1][(size_t) w] = sr + lp[0] * fb * 0.95f; w = (w + 1) % n;
            l = dl + a; r = dr + b; return;
        }
        if (type == 3)
        {
            ph += (0.1 + 4.0 * v[5] / 127.0) / fs; if (ph >= 1) ph -= 1;
            dly[0][(size_t) w] = sl; dly[1][(size_t) w] = sr;
            const auto tap = [&] (int c, double p) { double d = fs * (0.012 + 0.004 * std::sin (6.2831853 * p)); double q = w - d; if (q < 0) q += n; const int i = (int) q; const float f = (float) (q - i); return dly[c][(size_t) i] * (1 - f) + dly[c][(size_t) ((i + 1) % n)] * f; };
            sl = 0.7f * (sl + tap (0, ph)); sr = 0.7f * (sr + tap (1, ph + 0.25)); w = (w + 1) % n;
            dl += sl * 0.8f; dr += sr * 0.8f; sl *= 0.4f; sr *= 0.4f;
        }
        const float g = (type == 1 ? 0.55f : 0.72f) + fb * (type == 1 ? 0.33f : 0.265f); float o[8], sum = 0;
        for (int i = 0; i < 8; ++i) { const float x = line[i][(size_t) idx[i]]; lp[i] += (1 - damp) * (x - lp[i]); o[i] = lp[i]; sum += o[i]; }
        for (int i = 0; i < 8; ++i) { line[i][(size_t) idx[i]] = ((i & 1) ? sr : sl) * 0.5f + g * (o[i] - 0.25f * sum); if (++idx[i] >= (int) line[i].size()) idx[i] = 0; }
        l = dl + 0.6f * (o[0] + o[2] - o[4] + o[6]); r = dr + 0.6f * (o[1] + o[3] - o[5] + o[7]);
    }
private:
    double fs = 44100, ph = 0; std::vector<float> line[8], dly[2]; float lp[8] {}; int idx[8] {}, w = 0;
};
}
