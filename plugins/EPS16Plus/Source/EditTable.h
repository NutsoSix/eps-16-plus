// The ten edit pages (the number keys of the machine) and their fields. The display on the
// keyboard and the EDIT page of the screen both work from this list.
#pragma once
#include "PluginProcessor.h"

namespace edittable
{
struct Field { juce::String name; int lo, hi; std::function<int (EpsProcessor&)> get; std::function<void (EpsProcessor&, int)> set; std::function<juce::String (int)> text; int def = 0; };
struct Page { const char* name; std::vector<Field> fields; };

inline const eps::WaveSample* wave (EpsProcessor& p) { const int t = p.track() - 1; const auto i = p.instrument (t); return i != nullptr && p.waveIndex (t) < (int) i->ws.size() ? &i->ws[(size_t) p.waveIndex (t)] : nullptr; }
inline void editWave (EpsProcessor& p, const char* key, const std::function<void (eps::WaveSample&)>& f) { const int t = p.track() - 1, w = p.waveIndex (t); p.edit (t, [&] (eps::Instrument& i) { if (w >= (int) i.ws.size()) return false; f (i.ws[(size_t) w]); return true; }, key); }
inline juce::String noteName (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 4); }

inline const std::vector<Page>& pages()
{
    using namespace eps; using juce::String;
    static const std::vector<Page> all = []
    {
        const auto num = [] (int v) { return String (v); }; const auto sgn = [] (int v) { return (v > 0 ? "+" : "") + String (v); };
        const auto W = [=] (const char* n, int lo, int hi, int WaveSample::* m, std::function<String (int)> tx = {}) { return Field { n, lo, hi, [m] (EpsProcessor& p) { auto* w = wave (p); return w != nullptr ? w->*m : 0; }, [m, n] (EpsProcessor& p, int v) { editWave (p, n, [&] (WaveSample& w) { w.*m = v; }); }, tx ? tx : lo < 0 ? std::function<String (int)> (sgn) : std::function<String (int)> (num) }; };
        const auto names = [] (const char* const* a, int n) { return [a, n] (int v) { return String (a[juce::jlimit (0, n - 1, v)]); }; };
        const auto E = [=] (size_t e, const char* n, int hi, std::function<uint8_t& (Env&)> r) { return Field { n, 0, hi, [=] (EpsProcessor& p) { auto* w = wave (p); if (w == nullptr) return 0; Env c = w->env[e]; return (int) r (c); }, [=] (EpsProcessor& p, int v) { editWave (p, n, [&] (WaveSample& w) { r (w.env[e]) = (uint8_t) v; }); }, num }; };
        const auto envPage = [=] (size_t e, const char* title)
        {
            Page p { title, {} }; static const char* const ln[] { "INITIAL LEVEL", "PEAK LEVEL", "BREAK 1 LEVEL", "BREAK 2 LEVEL", "SUSTAIN LEVEL" }; static const char* const tn[] { "ATTACK TIME", "DECAY 1 TIME", "DECAY 2 TIME", "DECAY 3 TIME", "RELEASE TIME" }; static const char* const sn[] { "INITIAL SOFT", "PEAK SOFT", "BREAK 1 SOFT", "BREAK 2 SOFT", "SUSTAIN SOFT" };
            for (size_t i = 0; i < 5; ++i) p.fields.push_back (E (e, tn[i], 99, [i] (Env& x) -> uint8_t& { return x.time[i]; })); for (size_t i = 0; i < 5; ++i) p.fields.push_back (E (e, ln[i], 127, [i] (Env& x) -> uint8_t& { return x.hard[i]; })); for (size_t i = 0; i < 5; ++i) p.fields.push_back (E (e, sn[i], 127, [i] (Env& x) -> uint8_t& { return x.soft[i]; }));
            const auto I = [=] (const char* n, int lo, int hi, int Env::* m, std::function<String (int)> tx) { return Field { n, lo, hi, [=] (EpsProcessor& q) { auto* w = wave (q); return w != nullptr ? w->env[e].*m : 0; }, [=] (EpsProcessor& q, int v) { editWave (q, n, [&] (WaveSample& w) { w.env[e].*m = v; }); }, tx }; };
            p.fields.push_back (I ("ENV MODE", 0, 2, &Env::mode, names (kEnvModes, 3))); p.fields.push_back (I ("KBD TIME SCALE", -99, 99, &Env::kbdTime, sgn)); p.fields.push_back (I ("VEL ATTACK", 0, 99, &Env::velAttack, num)); return p;
        };
        const auto L = [=] (const char* n, int lo, int hi, std::function<int& (Instrument&, int)> r, std::function<String (int)> tx) { return Field { n, lo, hi, [=] (EpsProcessor& p) { auto* w = wave (p); if (w == nullptr) return 0; Instrument c = *p.instrument (p.track() - 1); return r (c, w->layer); }, [=] (EpsProcessor& p, int v) { auto* w = wave (p); if (w == nullptr) return; const int l = w->layer; p.edit (p.track() - 1, [&] (Instrument& i) { r (i, l) = v; return true; }, n); }, tx }; };
        const auto T = [=] (const char* n, const char* id, int lo, int hi, float scale, std::function<String (int)> tx) { return Field { n, lo, hi, [=] (EpsProcessor& p) { return juce::roundToInt (p.raw (EpsProcessor::tid (id, p.track() - 1)) * scale); }, [=] (EpsProcessor& p, int v) { p.set (EpsProcessor::tid (id, p.track() - 1), (float) v / scale); }, tx }; };
        const auto mod = names (kModNames, mSources); const auto db = [] (int v) { return String (v / 10.0, 1) + " dB"; };
        Field fine { "FINE TUNE", -100, 100, [] (EpsProcessor& p) { auto* w = wave (p); return w != nullptr ? juce::roundToInt (w->fine * 100) : 0; }, [] (EpsProcessor& p, int v) { editWave (p, "fine", [&] (WaveSample& w) { w.fine = v / 100.0; }); }, [sgn] (int v) { return sgn (v) + " CT"; } };
        Field patch { "LAYER IN PATCH", 0, 15, [] (EpsProcessor& p) { auto* w = wave (p); if (w == nullptr) return 0; const auto i = p.instrument (p.track() - 1); int m = 0; for (size_t k = 0; k < 4; ++k) m |= (i->patch[k] >> w->layer & 1) << k; return m; },
            [] (EpsProcessor& p, int v) { auto* w = wave (p); if (w == nullptr) return; const int l = w->layer; p.edit (p.track() - 1, [&] (Instrument& i) { for (size_t k = 0; k < 4; ++k) i.patch[k] = (uint8_t) ((i.patch[k] & ~(1 << l)) | ((v >> k & 1) << l)); return true; }, "patch"); }, [] (int v) { String s; static const char* const n[] { "00 ", "*0 ", "0* ", "**" }; for (int k = 0; k < 4; ++k) if (v >> k & 1) s << n[k]; return s.isEmpty() ? String ("NEVER") : s; } };
        return std::vector<Page> {
            envPage (0, "ENV1"), envPage (1, "ENV2"), envPage (2, "ENV3"),
            { "PITCH", { W ("ROOT KEY", 0, 127, &WaveSample::root, noteName), fine, W ("ENV1 AMOUNT", -127, 127, &WaveSample::pitchEnv), W ("LFO AMOUNT", -127, 127, &WaveSample::pitchLfo), W ("MOD SOURCE", 0, mSources - 1, &WaveSample::pitchSrc, mod), W ("MOD AMOUNT", -127, 127, &WaveSample::pitchAmt), W ("RANDOM AMOUNT", 0, 127, &WaveSample::pitchRandom), L ("BEND RANGE", 0, 24, [] (Instrument& i, int) -> int& { return i.bend; }, num) } },
            { "FILTER", { W ("FILTER MODE", 0, 3, &WaveSample::filter, names (kFilterNames, 4)), W ("F1 CUTOFF", 0, 127, &WaveSample::fc1), W ("F2 CUTOFF", 0, 127, &WaveSample::fc2), W ("F1 ENV2 AMOUNT", -127, 127, &WaveSample::fc1Env), W ("F2 ENV2 AMOUNT", -127, 127, &WaveSample::fc2Env), W ("F1 KEYBOARD", -127, 127, &WaveSample::fc1Kbd), W ("F2 KEYBOARD", -127, 127, &WaveSample::fc2Kbd), W ("MOD SOURCE", 0, mSources - 1, &WaveSample::fcSrc, mod), W ("MOD AMOUNT", -127, 127, &WaveSample::fcAmt), W ("RESONANCE +", 0, 100, &WaveSample::reso), W ("DRIVE +", 0, 100, &WaveSample::drive) } },
            { "AMP", { W ("VOLUME", 0, 127, &WaveSample::volume), W ("PAN", -64, 64, &WaveSample::pan), W ("MOD SOURCE", 0, mSources - 1, &WaveSample::ampSrc, mod), W ("MOD AMOUNT", -127, 127, &WaveSample::ampAmt), W ("KEY RANGE LO", 0, 127, &WaveSample::keyLo, noteName), W ("KEY RANGE HI", 0, 127, &WaveSample::keyHi, noteName), W ("VELOCITY LO", 0, 127, &WaveSample::velLo), W ("VELOCITY HI", 0, 127, &WaveSample::velHi), W ("CHOKE GROUP", 0, 16, &WaveSample::choke, [] (int v) { return v == 0 ? String ("OFF") : String (v); }) } },
            { "LFO", { W ("LFO WAVE", 0, 6, &WaveSample::lfoWave, names (kLfoNames, 7)), W ("LFO SPEED", 0, 99, &WaveSample::lfoRate), W ("LFO DEPTH", 0, 127, &WaveSample::lfoDepth), W ("LFO DELAY", 0, 99, &WaveSample::lfoDelay), W ("DEPTH MOD", 0, mSources - 1, &WaveSample::lfoSrc, mod) } },
            { "WAVE", { W ("LOOP MODE", 0, loopModes - 1, &WaveSample::loop, names (kLoopNames, loopModes)), W ("SAMPLE START", 0, 1 << 24, &WaveSample::start), W ("SAMPLE END", 0, 1 << 24, &WaveSample::end), W ("LOOP START", 0, 1 << 24, &WaveSample::loopStart), W ("LOOP END", 0, 1 << 24, &WaveSample::loopEnd) } },
            { "LAYER", { W ("IN LAYER", 0, kLayers - 1, &WaveSample::layer, [] (int v) { return String (v + 1); }), patch, L ("LAYER VEL LO", 0, 127, [] (Instrument& i, int l) -> int& { return i.layers[(size_t) l].velLo; }, num), L ("LAYER VEL HI", 0, 127, [] (Instrument& i, int l) -> int& { return i.layers[(size_t) l].velHi; }, num), L ("GLIDE TIME", 0, 99, [] (Instrument& i, int l) -> int& { return i.layers[(size_t) l].glide; }, num) } },
            { "TRACK", { T ("MIX", "vol", -600, 60, 10, db), T ("PAN", "pan", -100, 100, 100, sgn), T ("MUTE", "mute", 0, 1, 1, [] (int v) { return String (v ? "ON" : "OFF"); }), T ("EFFECT BUS", "bus", 0, 3, 1, [] (int v) { return v == 0 ? String ("DRY") : "BUS" + String (v); }), T ("TUNE", "tune", -2400, 2400, 100, [] (int v) { return String (v / 100.0, 2); }) } } };
    }();
    return all;
}
// sets a field and keeps start <= loop start < loop end <= end
inline void apply (EpsProcessor& p, const Field& f, int v)
{
    v = juce::jlimit (f.lo, f.hi, v); if (v == f.get (p)) return;
    f.set (p, v);
    if (f.hi == 1 << 24 || f.name == "LOOP MODE") editWave (p, f.name.toRawUTF8(), [&] (eps::WaveSample& w) { const int n = w.wave != nullptr ? (int) w.wave->pcm.size() : 2; w.start = juce::jlimit (0, n - 2, w.start); w.end = juce::jlimit (w.start + 2, n, w.end); w.loopEnd = juce::jlimit (w.start + 2, w.end, w.loopEnd); w.loopStart = juce::jlimit (w.start, w.loopEnd - 2, w.loopStart); });
}
}
