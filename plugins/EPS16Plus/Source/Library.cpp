#include "Library.h"
#include <future>
#include <map>
#include <mutex>

namespace eps
{
namespace
{
std::mutex& cacheLock() { static std::mutex m; return m; }
std::map<std::string, InstPtr>& cache() { static std::map<std::string, InstPtr> c; return c; }
constexpr int kMaxFrames = 48000 * 60 * 5;

std::shared_ptr<const Wave> toWave (const juce::AudioBuffer<float>& b, int ch, double rate)
{
    auto w = std::make_shared<Wave>(); w->rate = rate; w->pcm.resize ((size_t) b.getNumSamples());
    const auto* s = b.getReadPointer (ch); for (size_t i = 0; i < w->pcm.size(); ++i) w->pcm[i] = (int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, s[i]) * 32767.0f);
    return w;
}

// One description of the file format, used for writing and for reading.
struct Writer
{
    juce::MemoryOutputStream& o; static constexpr bool reading = false;
    void operator() (std::string& s) { o.writeString (juce::String::fromUTF8 (s.c_str())); }
    void operator() (double& v) { o.writeDouble (v); }
    void operator() (bool& v) { o.writeBool (v); }
    void operator() (int& v) { o.writeInt (v); }
    void operator() (uint8_t& v) { o.writeByte ((char) v); }
};
struct Reader
{
    juce::MemoryInputStream& i; static constexpr bool reading = true;
    void operator() (std::string& s) { s = i.readString().substring (0, 200).toStdString(); }
    void operator() (double& v) { v = i.readDouble(); if (! std::isfinite (v)) v = 0; }
    void operator() (bool& v) { v = i.readBool(); }
    void operator() (int& v) { v = i.readInt(); }
    void operator() (uint8_t& v) { v = (uint8_t) i.readByte(); }
};
template <typename A> void visit (A& a, Env& e) { for (auto& x : e.soft) a (x); for (auto& x : e.hard) a (x); for (auto& x : e.time) a (x); a (e.mode); a (e.kbdTime); a (e.velAttack); }
template <typename A> void visit (A& a, WaveSample& w)
{
    a (w.name); for (int* v : { &w.layer, &w.root, &w.keyLo, &w.keyHi, &w.velLo, &w.velHi, &w.start, &w.end, &w.loopStart, &w.loopEnd, &w.loop, &w.volume, &w.pan, &w.choke,
        &w.pitchEnv, &w.pitchLfo, &w.pitchSrc, &w.pitchAmt, &w.pitchRandom, &w.filter, &w.fc1, &w.fc2, &w.fc1Env, &w.fc2Env, &w.fc1Kbd, &w.fc2Kbd, &w.fcSrc, &w.fcAmt, &w.reso, &w.drive,
        &w.ampSrc, &w.ampAmt, &w.lfoWave, &w.lfoRate, &w.lfoDepth, &w.lfoDelay, &w.lfoSrc }) a (*v);
    a (w.fine); a (w.gain); a (w.fixedPitch); for (auto& e : w.env) visit (a, e);
}
template <typename A> void visit (A& a, Instrument& i)
{
    a (i.name); a (i.source); a (i.kit); a (i.bend); for (auto& l : i.layers) { a (l.name); a (l.velLo); a (l.velHi); a (l.glide); a (l.legato); }
    for (auto& p : i.patch) a (p); for (auto& r : i.rowNotes) a (r); for (auto& r : i.rowNames) a (r);
}
void tidy (WaveSample& w)          // a damaged file must never reach the audio thread with wild numbers
{
    const int n = w.wave != nullptr ? (int) w.wave->pcm.size() : 0; const auto c = [] (int& v, int lo, int hi) { v = std::clamp (v, lo, hi); };
    c (w.layer, 0, kLayers - 1); c (w.root, 0, 127); c (w.keyLo, 0, 127); c (w.keyHi, 0, 127); c (w.velLo, 0, 127); c (w.velHi, 0, 127);
    c (w.start, 0, std::max (0, n - 2)); c (w.end, w.start, n); c (w.loopEnd, w.start, w.end); c (w.loopStart, w.start, w.loopEnd); c (w.loop, 0, loopModes - 1); if (w.loopEnd - w.loopStart < 2 && w.loop >= loopFwd) w.loop = loopOff;
    c (w.volume, 0, 127); c (w.pan, -64, 64); c (w.choke, 0, 16); c (w.filter, 0, 3); c (w.fc1, 0, 127); c (w.fc2, 0, 127); c (w.reso, 0, 100); c (w.drive, 0, 100); c (w.lfoWave, 0, 6); c (w.lfoRate, 0, 99); c (w.lfoDepth, 0, 127); c (w.lfoDelay, 0, 99); c (w.pitchRandom, 0, 127);
    for (int* m : { &w.pitchSrc, &w.fcSrc, &w.ampSrc, &w.lfoSrc }) c (*m, 0, mSources - 1);
    for (int* m : { &w.pitchEnv, &w.pitchLfo, &w.pitchAmt, &w.fc1Env, &w.fc2Env, &w.fc1Kbd, &w.fc2Kbd, &w.fcAmt, &w.ampAmt }) c (*m, -127, 127);
    w.fine = std::clamp (w.fine, -48.0, 48.0); w.gain = std::clamp (w.gain, 0.0, 10.0);
    for (auto& e : w.env) { c (e.mode, 0, 2); c (e.kbdTime, -99, 99); c (e.velAttack, 0, 99); for (auto& t : e.time) t = std::min<uint8_t> (t, 99); for (auto& t : e.soft) t = std::min<uint8_t> (t, 127); for (auto& t : e.hard) t = std::min<uint8_t> (t, 127); }
}
juce::String cleanName (const juce::String& s) { return s.trim().toUpperCase().substring (0, 24); }
bool readFile (const juce::File& f, juce::AudioBuffer<float>& b, double& rate, int& root, int& ls, int& le, juce::String& error)
{
    juce::AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (m.createReaderFor (f));
    if (r == nullptr) { error = f.getFileName() + " is not an audio file I can read."; return false; }
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, kMaxFrames); if (n < 4) { error = f.getFileName() + " is empty."; return false; }
    b.setSize (std::min (2, (int) r->numChannels), n); r->read (&b, 0, n, 0, true, b.getNumChannels() > 1); rate = r->sampleRate;
    const auto& md = r->metadataValues; root = md.getValue ("MidiUnityNote", "-1").getIntValue(); ls = le = -1;
    if (md.getValue ("NumSampleLoops", "0").getIntValue() > 0) { ls = md.getValue ("Loop0Start", "-1").getIntValue(); le = md.getValue ("Loop0End", "-1").getIntValue() + 1; }
    return true;
}
void addStereo (Instrument& i, WaveSample w, const juce::AudioBuffer<float>& b, double rate)      // left on layer 1, right on layer 2, as on the machine
{
    for (int c = 0; c < b.getNumChannels(); ++c) { w.wave = toWave (b, c, rate); w.layer = c; if (b.getNumChannels() > 1) w.pan = c == 0 ? -64 : 64; tidy (w); i.ws.push_back (w); }
}
}

InstPtr factoryInstrument (const std::string& name)
{
    { const std::lock_guard l (cacheLock()); if (auto it = cache().find (name); it != cache().end()) return it->second; }
    auto i = makeFactory (name); if (i == nullptr) return nullptr;
    const std::lock_guard l (cacheLock()); return cache().emplace (name, i).first->second;
}
void warmFactory (const std::vector<std::string>& names)
{
    std::vector<std::future<void>> jobs; std::atomic<size_t> next { 0 };
    const auto work = [&] { for (size_t k; (k = next++) < names.size();) factoryInstrument (names[k]); };
    for (int t = 0; t < std::clamp (juce::SystemStats::getNumCpus() - 1, 1, 5); ++t) jobs.push_back (std::async (std::launch::async, work));
}

juce::MemoryBlock saveInstrument (const Instrument& src)
{
    Instrument i = src; juce::MemoryBlock mb;
    {
        juce::MemoryOutputStream o (mb, false); o.write ("E16I", 4); o.writeInt (1); Writer a { o }; visit (a, i);
        std::map<const Wave*, int> ids; std::vector<const Wave*> list;
        for (auto& w : i.ws) if (w.wave != nullptr && ids.emplace (w.wave.get(), (int) list.size()).second) list.push_back (w.wave.get());
        o.writeInt ((int) list.size());
        for (auto* w : list)
        {
            o.writeString (juce::String (w->origin)); o.writeDouble (w->rate); if (! w->origin.empty()) continue;
            juce::MemoryBlock flac;                                    // lossless, about half the size
            { juce::FlacAudioFormat f; std::unique_ptr<juce::OutputStream> s = std::make_unique<juce::MemoryOutputStream> (flac, false); auto wr = f.createWriterFor (s, juce::AudioFormatWriterOptions{}.withSampleRate (44100.0).withNumChannels (1).withBitsPerSample (16).withQualityOptionIndex (5));
              if (wr != nullptr) { std::vector<int> t (w->pcm.size()); for (size_t k = 0; k < t.size(); ++k) t[k] = w->pcm[k] << 16; const int* ch[] { t.data(), nullptr }; wr->write (ch, (int) t.size()); } }
            o.writeInt ((int) w->pcm.size()); o.writeInt ((int) flac.getSize()); o.write (flac.getData(), flac.getSize());
        }
        o.writeInt ((int) i.ws.size()); for (auto& w : i.ws) { o.writeInt (w.wave != nullptr ? ids[w.wave.get()] : -1); visit (a, w); }
    }
    return mb;
}
std::shared_ptr<Instrument> loadInstrument (const void* d, size_t n)
{
    juce::MemoryInputStream s (d, n, false); char m[4] {}; if (s.read (m, 4) != 4 || std::memcmp (m, "E16I", 4) != 0 || s.readInt() != 1) return nullptr;
    auto i = std::make_shared<Instrument>(); i->uid = nextUid(); Reader a { s }; visit (a, *i); i->bend = std::clamp (i->bend, 0, 24); for (auto& r : i->rowNotes) r = std::clamp (r, 0, 127);
    std::vector<std::shared_ptr<const Wave>> waves; const int nw = s.readInt(); if (nw < 0 || nw > 4096) return nullptr;
    for (int k = 0; k < nw; ++k)
    {
        const auto origin = s.readString().toStdString(); const double rate = s.readDouble();
        if (! origin.empty())
        {
            const auto c = origin.rfind (':'); std::shared_ptr<const Wave> w;
            if (c != std::string::npos && c > 2) if (auto f = factoryInstrument (origin.substr (2, c - 2))) { const auto idx = (size_t) juce::String (origin.substr (c + 1)).getIntValue(); if (idx < f->ws.size()) w = f->ws[idx].wave; }
            waves.push_back (w); continue;
        }
        const int frames = s.readInt(), bytes = s.readInt(); if (frames < 0 || frames > 48000 * 600 || bytes < 0 || bytes > s.getNumBytesRemaining()) return nullptr;
        juce::MemoryBlock fl; s.readIntoMemoryBlock (fl, bytes); auto w = std::make_shared<Wave>(); w->rate = rate >= 1000 && rate <= 400000 ? rate : 44100.0;
        juce::FlacAudioFormat f; std::unique_ptr<juce::AudioFormatReader> r (f.createReaderFor (new juce::MemoryInputStream (fl, false), true));
        if (r != nullptr) { const int c = (int) std::min<juce::int64> (frames, r->lengthInSamples); std::vector<int> t ((size_t) c); int* ch[] { t.data(), nullptr }; r->read (ch, 1, 0, c, false); w->pcm.resize ((size_t) c); for (size_t q = 0; q < t.size(); ++q) w->pcm[q] = (int16_t) (t[q] >> 16); }
        waves.push_back (w);
    }
    const int nz = s.readInt(); if (nz < 0 || nz > 4096) return nullptr;
    for (int k = 0; k < nz; ++k) { WaveSample w; const int id = s.readInt(); visit (a, w); if (id >= 0 && id < (int) waves.size()) w.wave = waves[(size_t) id]; if (w.wave == nullptr || w.wave->pcm.size() < 4) continue; tidy (w); i->ws.push_back (w); }
    return i;
}

juce::MemoryBlock saveBank (const SeqBank& b)
{
    juce::MemoryBlock mb; { juce::MemoryOutputStream o (mb, false); o.write ("E16S", 4); o.writeInt (1);
        for (auto& q : b.seq) { o.writeString (juce::String (q.name)); o.writeInt (q.bars); o.writeInt ((int) q.events.size()); for (auto& e : q.events) { o.writeInt (e.tick); o.writeInt (e.length); o.writeByte ((char) e.track); o.writeByte ((char) e.note); o.writeByte ((char) e.vel); } }
        o.writeInt ((int) b.song.size()); for (auto& s : b.song) { o.writeInt (s.seq); o.writeInt (s.repeats); } }
    return mb;
}
std::shared_ptr<SeqBank> loadBank (const void* d, size_t n)
{
    juce::MemoryInputStream s (d, n, false); char m[4] {}; if (s.read (m, 4) != 4 || std::memcmp (m, "E16S", 4) != 0 || s.readInt() != 1) return nullptr;
    auto b = std::make_shared<SeqBank>();
    for (auto& q : b->seq)
    {
        q.name = s.readString().substring (0, 40).toStdString(); q.bars = std::clamp (s.readInt(), 1, 16); const int c = s.readInt(); if (c < 0 || c > 200000) return nullptr;
        for (int k = 0; k < c && ! s.isExhausted(); ++k) { SeqEvent e; e.tick = std::clamp (s.readInt(), 0, q.length() - 1); e.length = std::clamp (s.readInt(), 1, q.length()); e.track = (uint8_t) std::min (7, (int) (uint8_t) s.readByte()); e.note = (uint8_t) (s.readByte() & 127); e.vel = (uint8_t) std::max (1, s.readByte() & 127); q.events.push_back (e); }
        q.sort();
    }
    const int c = s.readInt(); for (int k = 0; k < std::clamp (c, 0, 256); ++k) { const int sq = std::clamp (s.readInt(), 0, kSequences - 1); b->song.push_back ({ sq, std::clamp (s.readInt(), 1, 99) }); }
    return b;
}

std::shared_ptr<Instrument> importAudio (const juce::File& f, juce::String& error)
{
    juce::AudioBuffer<float> b; double rate; int root, ls, le; if (! readFile (f, b, rate, root, ls, le, error)) return nullptr;
    auto i = std::make_shared<Instrument>(); i->uid = nextUid(); i->name = cleanName (f.getFileNameWithoutExtension()).toStdString(); i->rowNotes = { 60, 62, 63, 65, 67, 69, 70, 72 };
    WaveSample w; w.name = i->name; w.root = root > 0 && root < 128 ? root : 60; w.end = b.getNumSamples(); w.loopEnd = w.end; if (ls >= 0 && le > ls + 2 && le <= w.end) { w.loop = loopFwd; w.loopStart = ls; w.loopEnd = le; } w.env[2].time = { 0, 0, 0, 0, 12 };
    addStereo (*i, w, b, rate); return i;
}
std::shared_ptr<Instrument> importKit (const juce::Array<juce::File>& files, juce::String& error)
{
    auto i = std::make_shared<Instrument>(); i->uid = nextUid(); i->kit = true; i->name = files.isEmpty() ? "KIT" : cleanName (files[0].getParentDirectory().getFileName()).toStdString(); int note = 36, row = 0;
    for (auto& f : files)
    {
        juce::AudioBuffer<float> b; double rate; int root, ls, le; if (note > 100 || ! readFile (f, b, rate, root, ls, le, error)) continue;
        WaveSample w; w.name = cleanName (f.getFileNameWithoutExtension()).toStdString(); w.root = w.keyLo = w.keyHi = note; w.end = w.loopEnd = b.getNumSamples(); w.env[2].time = { 0, 0, 0, 0, 40 };
        if (row < 8) { i->rowNotes[(size_t) row] = note; i->rowNames[(size_t) row] = w.name; ++row; } ++note; addStereo (*i, w, b, rate);
    }
    if (i->ws.empty()) return nullptr; error.clear(); return i;
}

std::vector<DiskItem> diskItems (const disk::Image& im)
{
    std::vector<DiskItem> v; for (auto& p : im.programs) v.push_back ({ true, p.id, p.name.trim() }); for (auto& s : im.samples) v.push_back ({ false, s.id, s.name.trim() }); return v;
}
std::shared_ptr<Instrument> importDisk (const disk::Image& im, const DiskItem& it, juce::String& error)
{
    auto i = std::make_shared<Instrument>(); i->uid = nextUid(); i->name = cleanName (it.name).toStdString(); i->rowNotes = { 60, 62, 63, 65, 67, 69, 70, 72 };
    std::map<juce::String, std::array<std::shared_ptr<const Wave>, 2>> waves; juce::String first;
    const auto add = [&] (const disk::Zone& z)
    {
        const auto* s = im.find (z.sampleId); if (s == nullptr) return; auto& wv = waves[z.sampleId];
        if (wv[0] == nullptr) { juce::AudioBuffer<float> b; juce::String e; if (! im.load (*s, b, e) || b.getNumSamples() < 4) { if (first.isEmpty()) first = e; return; } if (s->reverse) b.reverse (0, b.getNumSamples()); wv[0] = toWave (b, 0, s->rate); if (b.getNumChannels() > 1) wv[1] = toWave (b, 1, s->rate); }
        WaveSample w; w.name = cleanName (s->name).toStdString(); w.root = z.root >= 0 ? z.root : s->root; w.keyLo = z.loKey; w.keyHi = z.hiKey; w.velLo = z.loVel; w.velHi = z.hiVel; w.fine = z.tune; w.pan = juce::roundToInt (z.pan * 64); w.gain = z.level; w.fixedPitch = z.fixedPitch || z.keyTrack == 0; w.end = w.loopEnd = (int) wv[0]->pcm.size();
        if (s->loopStart >= 0 && s->loopEnd > s->loopStart + 2 && z.playMode != 3 && z.playMode != 4) { w.loopStart = s->loopStart; w.loopEnd = std::min (w.end, s->loopEnd + 1); w.loop = s->loopType == 1 ? loopBidi : s->loopType == 2 || z.playMode == 2 ? loopRelease : loopFwd; }
        w.env[2].time = { 0, 0, 0, 0, 18 };
        if (z.envAttack >= 0) { const auto t = [] (double sec) { int k = 0; while (k < 99 && envTicks (k) * 0.012 < sec) ++k; return (uint8_t) k; }; const auto sus = (uint8_t) std::clamp (127 + 20.0 * std::log10 (std::max (0.0005f, z.envSustain)) * 127 / 96.0, 0.0, 127.0); w.env[2].hard = { (uint8_t) (z.envAttack > 0.01f ? 0 : 127), 127, 127, sus, sus }; w.env[2].soft = w.env[2].hard; for (auto& x : w.env[2].soft) x = (uint8_t) (x * 0.5); w.env[2].time = { t (z.envAttack), t (z.envHold), t (z.envDecay), 0, t (z.envRelease) }; }
        // zones that overlap go on layers of their own
        for (int c = 0; c < (wv[1] != nullptr ? 2 : 1); ++c)
        {
            w.wave = wv[(size_t) c]; if (wv[1] != nullptr) w.pan = c == 0 ? -64 : 64;
            for (w.layer = 0; w.layer < kLayers; ++w.layer) { bool clash = false; for (auto& o : i->ws) clash |= o.layer == w.layer && o.keyLo <= w.keyHi && o.keyHi >= w.keyLo && o.velLo <= w.velHi && o.velHi >= w.velLo; if (! clash) break; }
            if (w.layer < kLayers) { tidy (w); i->ws.push_back (w); }
        }
    };
    if (it.program) { if (auto* p = im.findProgram (it.id)) for (auto& z : p->zones) if (! z.onRelease) add (z); }
    else { disk::Zone z; z.sampleId = it.id; add (z); }
    if (i->ws.empty()) { error = first.isNotEmpty() ? first : it.name + " holds no playable samples."; return nullptr; }
    return i;
}

bool applyEdit (WaveSample& w, Edit e)
{
    if (w.wave == nullptr || w.end - w.start < 4) return false;
    auto n = std::make_shared<Wave> (*w.wave); n->origin.clear(); auto& p = n->pcm; const auto s = (size_t) w.start, z = (size_t) w.end;
    switch (e)
    {
        case Edit::normalize: { int m = 1; for (size_t i = s; i < z; ++i) m = std::max (m, std::abs ((int) p[i])); if (m >= 32500) return false; const double g = 32700.0 / m; for (size_t i = s; i < z; ++i) p[i] = (int16_t) std::clamp (std::lround (p[i] * g), -32768l, 32767l); break; }
        case Edit::reverse: std::reverse (p.begin() + (long) s, p.begin() + (long) z); { const int a = w.start + w.end - w.loopEnd; w.loopEnd = w.start + w.end - w.loopStart; w.loopStart = a; } break;
        case Edit::truncate: { if (w.start == 0 && w.end == (int) p.size()) return false; std::vector<int16_t> q (p.begin() + (long) s, p.begin() + (long) z); p.swap (q); w.loopStart -= w.start; w.loopEnd -= w.start; w.end -= w.start; w.start = 0; break; }
        case Edit::crossfade:
        {
            const int len = std::min ({ (w.loopEnd - w.loopStart) / 2, w.loopStart - w.start, 12000 }); if (len < 16) return false;
            for (int i = 0; i < len; ++i) { const double x = (i + 0.5) / len, a = std::cos (x * juce::MathConstants<double>::halfPi), b = std::sin (x * juce::MathConstants<double>::halfPi); auto& t = p[(size_t) (w.loopEnd - len + i)]; t = (int16_t) std::clamp (std::lround (t * a + p[(size_t) (w.loopStart - len + i)] * b), -32768l, 32767l); }
            break;
        }
        case Edit::autoLoop:         // the end stays; find the start whose surroundings match it best
        {
            const int end = w.loopEnd > w.start + 4000 ? w.loopEnd : w.end, win = 512, lo = w.start + (end - w.start) / 4, hi = end - 1200; if (hi - lo < 100 || lo < win || end - win < w.start) return false;
            double best = 1e99; int at = -1; const auto& q = w.wave->pcm;
            for (int step = 7, a = lo, b = hi; step > 0; step = step > 1 ? 1 : 0) { for (int k = a; k < b; k += step) { double d = 0; for (int j = 1; j <= win && d < best; j += 3) { const double x = q[(size_t) (k - j)] - q[(size_t) (end - j)]; d += x * x; } if (d < best) { best = d; at = k; } } a = std::max (lo, at - 7); b = std::min (hi, at + 8); }
            if (at < 0) return false; w.loopStart = at; w.loopEnd = end; w.loop = loopFwd; return true;
        }
        case Edit::fadeOut: { const size_t len = (z - s) / 4; for (size_t i = 0; i < len; ++i) p[z - 1 - i] = (int16_t) (p[z - 1 - i] * std::pow ((double) i / (double) len, 1.5)); break; }
        case Edit::bits12: for (size_t i = s; i < z; ++i) p[i] = (int16_t) (p[i] & ~15); break;
        case Edit::halfRate:
        {
            if (n->rate < 8000) return false; std::vector<int16_t> q; q.reserve (p.size() / 2 + 1); static const double h[] { 0.5, 0.31, 0.0, -0.085, 0.0, 0.025 };
            for (size_t i = 0; i < p.size(); i += 2) { double x = h[0] * p[i]; for (size_t k = 1; k < 6; ++k) x += h[k] * ((i >= k ? p[i - k] : 0) + (i + k < p.size() ? p[i + k] : 0)); q.push_back ((int16_t) std::clamp (std::lround (x), -32768l, 32767l)); }
            p.swap (q); n->rate /= 2; w.start /= 2; w.end = std::min ((int) p.size(), w.end / 2); w.loopStart /= 2; w.loopEnd /= 2; break;
        }
    }
    w.wave = n; tidy (w); return true;
}
}
