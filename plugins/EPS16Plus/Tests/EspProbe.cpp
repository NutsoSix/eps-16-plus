// Runs every ROM effect: impulse/noise in, level and decay out.  EspProbe upper.u28 lower.u27 [wavdir]
#include "../Source/Esp.h"
#include <cstdio>
#include <fstream>
#include <iterator>
static std::vector<uint8_t> rd (const char* f) { std::ifstream s (f, std::ios::binary); return { std::istreambuf_iterator<char> (s), {} }; }
int main (int c, char** v)
{
    if (c < 3) return 2;
    eps::EffectRom rom;
    if (! rom.load (rd (v[1]), rd (v[2]))) { puts ("ROM not recognised"); return 1; }
    int bad = 0;
   #pragma omp parallel for schedule(dynamic) reduction(+:bad)
    for (int pi = 0; pi < (int) rom.programs.size(); ++pi)
    {
        auto& p = rom.programs[(size_t) pi]; std::string out; char ln[400];
        auto pf = [&] (const char* f, auto... a) { snprintf (ln, sizeof ln, f, a...); out += ln; };
        pf ("%-22s %.0f Hz %d voices, %zu params\n", p.name.c_str(), p.rate, p.voices, p.params.size());
        for (size_t var = 0; var < 4; ++var)
        {
            eps::EspEffect fx; fx.load (p);
            for (size_t i = 0; i < p.params.size(); ++i) fx.set (i, p.variations[var][i]);
            const int n = (int) (p.rate * 6); std::vector<double> e (24); double peak = 0, inE = 0, L = 0, R = 0;
            unsigned rng = 1;
            for (int i = 0; i < n; ++i)
            {
                float in[6] {}; if (i < (int) (p.rate * 0.05)) { rng = rng * 1664525u + 1013904223u; in[0] = in[1] = (float) ((int) rng) / 2147483648.0f * 0.5f; inE += in[0] * in[0] * 2; }
                float l, r; fx.process (in, l, r); e[(size_t) (i * 24LL / n)] += l * l + r * r; L += l * l; R += r * r; peak = std::max (peak, (double) std::max (std::abs (l), std::abs (r)));
            }
            const double end = 10 * std::log10 (e[23] / e[0] + 1e-15);
            const bool fail = ! (peak > 0.01) || peak > 1.5 || end > -3.0; bad += fail;
            pf ("   %-22s peak %.3f gain %6.1f dB  L/R %5.1f  0.25-.5s %6.1f  1s %6.1f  2s %6.1f  end %6.1f dB %s\n", var < p.variationNames.size() ? p.variationNames[var].c_str() : "?", peak,
                    10 * std::log10 ((L + R) / inE + 1e-15), 10 * std::log10 (L / (R + 1e-15) + 1e-15), 10 * std::log10 (e[1] / e[0] + 1e-15), 10 * std::log10 (e[4] / e[0] + 1e-15), 10 * std::log10 (e[8] / e[0] + 1e-15), end, fail ? "<<<" : "");
        }
       #pragma omp critical
        fputs (out.c_str(), stdout);
    }
    printf ("%d problems\n", bad);
    return bad != 0;
}
