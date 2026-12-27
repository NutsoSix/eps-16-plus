// EngineTests [upper lower] [--wav dir]: the machine without a host.
#include "../Source/Engine.h"
#include "../Source/Factory.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <thread>
#include <new>
using namespace eps;
static thread_local bool gAudio = false; static std::atomic<int> gAllocs { 0 };
void* operator new (size_t n) { if (gAudio) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { if (gAudio) ++gAllocs; std::free (p); }
void operator delete (void* p, size_t) noexcept { if (gAudio) ++gAllocs; std::free (p); }
static std::vector<uint8_t> rd (const char* f) { std::ifstream s (f, std::ios::binary); return { std::istreambuf_iterator<char> (s), {} }; }
static std::atomic<int> bad { 0 }, good { 0 };
static void check (bool ok, const std::string& w) { ++(ok ? good : bad); if (! ok) printf ("FAIL %s\n", w.c_str()); }

struct Rig
{
    Engine e; Params p; std::vector<float> l, r; double fs; int block;
    Rig (std::shared_ptr<const EffectRom> rom, double rate = 48000, int b = 256) : fs (rate), block (b)
    { e.setEffects (rom); e.prepare (rate, b); p.hostSync = false; auto bk = std::make_shared<SeqBank> (factorySequences()); e.setBank (bk);
      if (rom) for (size_t i = 0; i < rom->programs[1].params.size(); ++i) p.fxValue[i] = rom->programs[1].variations[0][i]; else p.fxValue = { 40, 40, 0, 60, 40, 60 }; }
    void run (double secs, std::vector<Midi> m = {}, const std::vector<float>* in = nullptr)
    {
        int left = (int) (secs * fs), first = 1, done = 0; l.clear(); r.clear(); l.resize ((size_t) left); r.resize ((size_t) left); std::vector<float> z ((size_t) block);
        while (left > 0)
        {
            const int n = std::min (block, left); const float* i2[2] { z.data(), z.data() };
            if (in && done + n <= (int) in->size()) i2[0] = i2[1] = in->data() + done;
            gAudio = true; e.process (i2, l.data() + done, r.data() + done, nullptr, n, m.data(), first ? (int) m.size() : 0, p); gAudio = false; first = 0; done += n; left -= n;
        }
    }
    double rms (double a, double b) { double s = 0; int n = 0; for (int i = (int) (a * fs); i < (int) (b * fs) && i < (int) l.size(); ++i, ++n) s += l[(size_t) i] * l[(size_t) i] + r[(size_t) i] * r[(size_t) i]; return std::sqrt (s / std::max (1, 2 * n)); }
    double peak() { double m = 0; for (float x : l) m = std::max (m, (double) std::abs (x)); for (float x : r) m = std::max (m, (double) std::abs (x)); return m; }
    double pitch (double a, double b) { // autocorrelation
        const int s = (int) (a * fs), n = (int) ((b - a) * fs) / 2; double best = 0; int lag = 0; std::vector<double> c ((size_t) n); for (int k = (int) (fs / 1200); k < n && k < fs / 50; ++k) { double x = 0, y = 1e-12, z = 1e-12; for (int i = 0; i < n; i += 2) { const double u = l[(size_t) (s + i)], v = l[(size_t) (s + i + k)]; x += u * v; y += u * u; z += v * v; } c[(size_t) k] = x / std::sqrt (y * z); if (c[(size_t) k] > best) best = c[(size_t) k]; }
        for (int k = (int) (fs / 1200) + 1; k + 1 < n && k < fs / 50 - 1; ++k) if (c[(size_t) k] > best * 0.97 && c[(size_t) k] >= c[(size_t) k - 1] && c[(size_t) k] >= c[(size_t) k + 1]) { lag = k; const double q0 = c[(size_t) k - 1], q1 = c[(size_t) k], q2 = c[(size_t) k + 1]; return fs / (lag + 0.5 * (q0 - q2) / (q0 - 2 * q1 + q2)); }
        return 0; }
    void wav (const std::string& f) { std::ofstream o (f, std::ios::binary); const uint32_t n = (uint32_t) l.size() * 4, sr = (uint32_t) fs; auto u32 = [&] (uint32_t v) { o.write ((char*) &v, 4); }; auto u16 = [&] (uint16_t v) { o.write ((char*) &v, 2); };
        o << "RIFF"; u32 (36 + n); o << "WAVEfmt "; u32 (16); u16 (1); u16 (2); u32 (sr); u32 (sr * 4); u16 (4); u16 (16); o << "data"; u32 (n); for (size_t i = 0; i < l.size(); ++i) { u16 ((uint16_t) (int16_t) (l[i] * 32767)); u16 ((uint16_t) (int16_t) (r[i] * 32767)); } }
};
int main (int c, char** v)
{
    std::shared_ptr<EffectRom> rom; std::string wav; if (c >= 3) { rom = std::make_shared<EffectRom>(); if (! rom->load (rd (v[1]), rd (v[2]))) { puts ("bad ROM"); return 1; } } if (c >= 5) wav = v[4];
    std::vector<std::shared_ptr<const Instrument>> all (factoryNames().size()); std::vector<double> secs (all.size());
    { std::atomic<int> k { 0 }; std::vector<std::thread> th; for (int t = 0; t < 5; ++t) th.emplace_back ([&] { for (int i; (i = k++) < (int) all.size();) { auto a = std::chrono::steady_clock::now(); all[(size_t) i] = makeFactory (factoryNames()[(size_t) i]); secs[(size_t) i] = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); } }); for (auto& t : th) t.join(); }
    // every sound, both engines: plays, in tune, stops, stays inside full scale
    { std::atomic<int> k { 0 }; std::vector<std::thread> th; std::vector<std::string> rows (all.size() * 2);
      for (int t = 0; t < 5; ++t) th.emplace_back ([&] { for (int j; (j = k++) < (int) all.size() * 2;) {
        const int i = j / 2; const bool hd = j % 2; auto& in = all[(size_t) i]; Rig g (rom); g.p.hd = hd; g.p.fxOn = false; g.e.setInstrument (0, in); const int note = in->kit ? in->rowNotes[0] : 57;
        g.run (1.0, { { 0, 0x90, (uint8_t) note, 100 } }); const double body = g.rms (0.02, 1.0), pk = g.peak(), f = in->kit ? 0 : g.pitch (0.35, 0.55); if (! wav.empty()) g.wav (wav + "/" + (hd ? "hd_" : "eps_") + std::to_string (i) + ".wav");
        g.run (6.0, { { 0, 0x80, (uint8_t) note, 0 } }); const double tail = g.rms (5.5, 6.0); const double want = 220.0; double ct = f > 0 ? 1200 * std::log2 (f / want) : 0; ct -= std::round (ct / 1200) * 1200;
        char b[200]; snprintf (b, sizeof b, "  %-18s %s rms %.3f peak %.3f tune %+5.1f ct  tail %.5f  made in %.2f s", in->name.c_str(), hd ? "HD " : "EPS", body, pk, ct, tail, secs[(size_t) i]); rows[(size_t) j] = b;
        check (body > 0.012, in->name + " silent"); check (pk < 0.999, in->name + " clips"); check (tail < 0.0005, in->name + " does not stop"); check (in->kit || in->name == "ORCH HIT" || in->name == "TINE BELLS" || std::abs (ct) < 12, in->name + " out of tune"); } }); for (auto& t : th) t.join(); for (auto& s : rows) puts (s.c_str()); }
    auto load = [&] (Rig& g) { const int pick[] { 0, 5, 10, 13, 17, 15, 25, 4 }; for (int t = 0; t < 8; ++t) g.e.setInstrument (t, all[(size_t) pick[t]]); };
    { Rig g (rom); load (g); g.p.play = true; g.run (4.0); check (g.rms (0, 4) > 0.03, "one PLAY switch starts the sequencer"); check (g.e.running, "running"); if (! wav.empty()) g.wav (wav + "/seq_hd.wav"); g.p.play = false; g.run (8.0); check (! g.e.running, "same switch stops it"); check (g.rms (7.5, 8) < 0.001, "silence after stop"); }
    { Rig g (rom, 44100, 64); load (g); g.p.hd = false; g.p.play = true; auto a = std::chrono::steady_clock::now(); g.run (8.0); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); printf ("  EPS mode, sequence + effect: %.1f %% of one core\n", s / 8 * 100); check (g.rms (0, 4) > 0.03, "EPS engine plays"); check (std::abs (g.e.rateNow - (rom ? 44642.86 : 29761.9)) < 1, "effect sets the machine's clock"); if (! wav.empty()) g.wav (wav + "/seq_eps.wav"); }
    { Rig g (rom); load (g); g.p.selected = 3; std::vector<Midi> m; for (int i = 0; i < 60; ++i) m.push_back ({ 0, 0x90, (uint8_t) (30 + i), 90 }); auto a = std::chrono::steady_clock::now(); g.run (4.0, m); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count(); printf ("  HD mode, %d voices: %.1f %% of one core\n", (int) g.e.voicesNow, s / 4 * 100); check (g.e.voicesNow == 60, "60 voices held"); }
    { Rig g (rom); load (g); g.p.hd = false; g.p.selected = 3; std::vector<Midi> m; for (int i = 0; i < 60; ++i) m.push_back ({ 0, 0x90, (uint8_t) (30 + i), 90 }); g.run (0.5, m); check (g.e.voicesNow == (rom ? 13 : 20), "hardware voice count"); }
    { Rig g (rom); load (g); g.p.play = g.p.record = true; g.p.fxOn = false; g.p.selected = 6; g.run (0.4); g.run (0.2, { { 0, 0x90, 60, 111 } }); g.run (0.1, { { 0, 0x80, 60, 0 } }); Engine::Recorded r; const bool got = g.e.popRecorded (r); check (got && r.e.note == 60 && r.e.track == 6 && r.e.vel == 111 && r.e.tick % 24 == 0, "recording a key"); printf ("  recorded at tick %d, %d long\n", r.e.tick, r.e.length); }
    { Rig g (rom); load (g); g.p.fxOn = false; g.p.hostSync = true; g.p.hostPlaying = true; g.p.hostPpq = 2.5; g.p.hostBpm = 100; g.run (256 / 48000.0); check (std::abs (g.e.tickPos - 240.85) < 1.5, "locks to the host position"); }
    { Rig g (rom); load (g); g.e.armSample(); std::vector<float> in (48000, 0.0f); for (int i = 4800; i < 24000; ++i) in[(size_t) i] = 0.5f * (float) std::sin (i * 0.05); g.run (1.0, {}, &in); g.e.stopSample(); check (g.e.sampleState == Engine::sDone && g.e.recLen > 43000 && g.e.recLen < 43300, "sampling starts at the threshold"); }
    for (double fs : { 22050.0, 96000.0, 192000.0 }) for (int b : { 1, 33, 1024 }) for (int hd = 0; hd < 2; ++hd) { if (b == 1 && fs > 100000) continue; Rig g (rom, fs, b); load (g); g.p.hd = hd != 0; g.p.play = true; g.run (0.5); check (g.rms (0, 0.5) > 0.02 && g.peak() < 1.0, "rate " + std::to_string (fs) + " block " + std::to_string (b) + " rms " + std::to_string (g.rms (0, 0.5)) + " peak " + std::to_string (g.peak())); }
    if (rom) { std::atomic<int> k { 0 }; std::vector<std::thread> th; for (int t = 0; t < 5; ++t) th.emplace_back ([&] { for (int f; (f = k++) < 13;) { Rig g (rom); load (g); g.p.fx = f; g.p.play = true; for (size_t i = 0; i < rom->programs[(size_t) f].params.size(); ++i) g.p.fxValue[i] = rom->programs[(size_t) f].variations[0][i]; g.run (2.0); check (g.rms (0.2, 2) > 0.01 && g.peak() < 1.0, "effect in the engine: " + rom->programs[(size_t) f].name); if (! wav.empty()) g.wav (wav + "/fx_" + std::to_string (f) + ".wav"); g.p.play = false; g.run (9.0); if (f != 3 && f != 4) check (g.rms (8.5, 9) < 0.004, "effect goes quiet: " + rom->programs[(size_t) f].name + " " + std::to_string (g.rms (8.5, 9))); } }); for (auto& t : th) t.join(); }
    { Rig g (rom); load (g); g.p.play = true; g.run (0.3); auto e = std::make_shared<Instrument> (*all[0]); e->ws[0].volume = 90; g.e.setInstrument (0, e); g.run (0.3); g.e.setInstrument (0, all[3]); g.run (0.3); g.e.panic(); g.p.play = false; g.run (0.1); check (g.e.voicesNow == 0, "panic"); }
    check (gAllocs == 0, "memory use on the audio thread: " + std::to_string (gAllocs));
    printf ("%d passed, %d failed\n", (int) good, (int) bad); return bad != 0;
}
