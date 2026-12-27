// Streaming windowed-sinc sample-rate converter, any ratio, several channels at once.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace eps
{
class Src
{
public:
    static constexpr int kTaps = 32, kPhases = 256;
    void alloc (int channels, int maxPush)          // the only part that takes memory
    {
        kernel.assign ((size_t) ((kPhases + 1) * kTaps), 0.0f);
        buf.assign ((size_t) channels, std::vector<float> ((size_t) (maxPush * 2 + 4096), 0.0f));
        fill = kTaps; pos = 0;
    }
    void set (double inRate, double outRate)
    {
        step = inRate / outRate;
        const double fc = std::min (1.0, outRate / inRate) * 0.94;
        for (int p = 0; p <= kPhases; ++p)
        {
            double sum = 0; float* k = &kernel[(size_t) (p * kTaps)];
            for (int i = 0; i < kTaps; ++i)
            {
                const double x = i - (kTaps / 2 - 1) - p / (double) kPhases, a = std::clamp (x / (kTaps / 2), -1.0, 1.0);
                const double w = 0.42 + 0.5 * std::cos (3.14159265358979 * a) + 0.08 * std::cos (6.28318530717959 * a);
                const double v = (std::abs (x) < 1e-9 ? 1.0 : std::sin (3.14159265358979 * x * fc) / (3.14159265358979 * x * fc)) * w;
                k[i] = (float) v; sum += v;
            }
            for (int i = 0; i < kTaps; ++i) k[i] /= (float) sum;
        }
        reset();
    }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); fill = kTaps; pos = 0; }
    int need (int nOut) const { return std::max (0, (int) std::floor (pos + step * (nOut - 1)) + kTaps + 1 - fill); }
    int avail() const { const double room = fill - kTaps - 1 - pos; return room < 0 ? 0 : (int) std::floor (room / step) + 1; }
    void push (const float* const* in, int n)
    {
        for (size_t c = 0; c < buf.size(); ++c) if (n > 0) std::memcpy (buf[c].data() + fill, in[c], sizeof (float) * (size_t) n);
        fill += n;
    }
    void pull (float* const* out, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const int ip = (int) pos; const double fr = (pos - ip) * kPhases; const int p = (int) fr; const float f = (float) (fr - p);
            const float* a = &kernel[(size_t) (p * kTaps)]; const float* b = a + kTaps;
            for (size_t c = 0; c < buf.size(); ++c)
            {
                const float* d = buf[c].data() + ip; float x = 0, y = 0;
                for (int j = 0; j < kTaps; ++j) { x += a[j] * d[j]; y += b[j] * d[j]; }
                out[c][i] = x + (y - x) * f;
            }
            pos += step;
        }
        const int drop = std::min ((int) pos, fill);
        if (drop > 0)
        {
            for (auto& b : buf) std::memmove (b.data(), b.data() + drop, sizeof (float) * (size_t) (fill - drop));
            fill -= drop; pos -= drop;
        }
    }
private:
    std::vector<std::vector<float>> buf; std::vector<float> kernel; int fill = 0; double pos = 0, step = 1;
};
}
