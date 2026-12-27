// The whole machine without any plugin framework: voices, eight tracks, effects, sequencer, sampling.
#pragma once
#include <atomic>
#include "Esp.h"
#include "Otis.h"
#include "Src.h"
#include "PlainFx.h"

namespace eps
{
template <typename T, int N> class Fifo      // one writer, one reader; a popped cell keeps what the reader swaps in
{
public:
    template <typename F> bool push (F&& fill) { const int w = wr.load (std::memory_order_relaxed), n = (w + 1) % N; if (n == rd.load (std::memory_order_acquire)) return false; fill (cell[(size_t) w]); wr.store (n, std::memory_order_release); return true; }
    template <typename F> bool pop (F&& take) { const int r = rd.load (std::memory_order_relaxed); if (r == wr.load (std::memory_order_acquire)) return false; take (cell[(size_t) r]); rd.store ((r + 1) % N, std::memory_order_release); return true; }
private:
    std::array<T, N> cell {}; std::atomic<int> wr { 0 }, rd { 0 };
};

struct Midi { int offset = 0; uint8_t a = 0, b = 0, c = 0; };

struct Params                       // plain values, set before each block
{
    float volume = 1, tune = 0; bool hd = true, wideMem = true;
    int fx = 1; bool fxOn = true; std::array<int, 20> fxValue {};
    std::array<TrackParams, kTracks> track;
    double tempo = 90; float swing = 0; bool play = false, record = false, songMode = false, click = false, hostSync = true;
    bool hostPlaying = false; double hostPpq = 0, hostBpm = 120;
    int sequence = 0, selected = 0, patch = 0, quantise = kPpq / 4; bool multi = false;
    int sampleSource = 0; float threshold = 0.02f, monitor = 0;
};

class Engine
{
public:
    enum SampleState { sIdle, sArmed, sRecording, sDone };
    struct Recorded { SeqEvent e; int seq; };

    // ---- message thread ----
    void setEffects (std::shared_ptr<const EffectRom> r);               // call only while not processing
    void prepare (double hostRate, int maxBlock);
    bool setInstrument (int track, std::shared_ptr<const Instrument> i) { return cmd.push ([&] (Cmd& c) { c.type = 0; c.index = track; c.inst = std::move (i); c.bank.reset(); }); }
    bool setBank (std::shared_ptr<const SeqBank> b) { return cmd.push ([&] (Cmd& c) { c.type = 1; c.bank = std::move (b); c.inst.reset(); }); }
    bool popRecorded (Recorded& r) { return recorded.pop ([&] (Recorded& x) { r = x; }); }
    void uiNote (int track, int note, int vel) { ui.push ([&] (UiNote& n) { n = { track, note, vel }; }); }
    void uiWheel (int track, float pitch, float mod) { ui.push ([&] (UiNote& n) { n = { track, -1 - (int) std::lround ((pitch + 1) * 4096), (int) std::lround (mod * 127) }; }); }
    void panic() { panicFlag = true; }
    int effectCount() const { return rom != nullptr && ! rom->programs.empty() ? (int) rom->programs.size() : PlainFx::kCount; }
    void armSample() { recLen = 0; sampleState = sArmed; }
    void stopSample() { if (sampleState == sRecording) sampleState = sDone; else if (sampleState == sArmed) sampleState = sIdle; }
    const std::vector<float>& sampleBuffer() const { return rec; }
    double hostRate() const { return fs; }

    // ---- audio thread ----
    // in: sampling input (may be null). aux: 16 channel pointers, null where the host has no such bus.
    void process (const float* const* in, float* L, float* R, float* const* aux, int n, const Midi* midi, int midiCount, const Params& p);

    // ---- read by the panel ----
    std::atomic<int> sampleState { sIdle }, recLen { 0 };
    std::atomic<double> tickPos { 0 }; std::atomic<bool> running { false }; std::atomic<int> currentSeq { 0 }, songStep { 0 }, voicesNow { 0 };
    std::array<std::atomic<float>, kTracks> trackLevel {};
    std::array<std::atomic<uint32_t>, 4> keysDown {};
    std::array<std::atomic<float>, 8192> scope {}; std::atomic<int> scopePos { 0 };
    std::atomic<float> peakL { 0 }, peakR { 0 }, inLevel { 0 }, playPos { -1 }; std::atomic<int> playWs { -1 };
    std::atomic<double> rateNow { 44100 };

private:
    static constexpr int kChunk = 32, kMaxVoices = 64;
    struct Cmd { int type = 0, index = 0; std::shared_ptr<const Instrument> inst; std::shared_ptr<const SeqBank> bank; };
    struct UiNote { int track = 0, note = 0, vel = 0; };
    struct Playing { int track = -1, note = 0; double left = 0; };
    struct Held { bool on = false; double tick = 0; int vel = 0; int64_t pass = 0; int seq = 0; };

    Fifo<Cmd, 256> cmd; Fifo<Recorded, 1024> recorded; Fifo<UiNote, 256> ui;
    std::shared_ptr<const EffectRom> rom; std::vector<std::unique_ptr<EspEffect>> esp; PlainFx plain; int fxNow = -1; double fxRate = 44100;
    std::array<std::shared_ptr<const Instrument>, kTracks> inst; std::shared_ptr<const SeqBank> bank;
    std::array<Voice, kMaxVoices> voice; std::array<Controls, kTracks> ctl; std::array<bool, kTracks> sustain {}; std::array<int, kTracks> lastNote {};
    std::array<Playing, 128> playing; std::array<std::array<Held, 128>, kTracks> held;
    double fs = 44100, re = 44100; int maxHost = 512; bool hdNow = true;
    Src srcMain, srcAux, srcDown, srcUp;
    std::vector<std::vector<float>> bus, trk, tmp, mix, hostTmp;      // engine-rate work buffers
    std::vector<float> rec; std::atomic<bool> panicFlag { false };
    uint32_t rng = 12345; double tick = 0; int64_t pass = 0; int seqNow = 0, step = 0, rep = 0; bool wasRunning = false; double clickPhase = 1e9; float clickHz = 1000;
    float volSmooth = 1, dcL = 0, dcR = 0; std::array<std::array<float, 2>, kTracks> tg {};

    void setRates (bool hd, const Params&);
    void handle (const Midi&, const Params&);
    void noteOn (int track, int note, int vel, const Params&, bool fromSeq);
    void noteOff (int track, int note, bool fromSeq);
    void trackKey (int track, int note, int vel, const Params&);       // a key played by hand: sounds and records
    void renderEngine (int n, const Params&, bool aux);                // mix[0..1] main, mix[2..17] tracks
    void runSequencer (double ticks, const Params&);
    void runEffect (const float* const* in6, float* const* out2, int n, const Params&);
    const Sequence* sequence() const { return bank != nullptr ? &bank->seq[(size_t) seqNow] : nullptr; }
};
}
