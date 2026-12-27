// EPS-16 PLUS data model: wavesamples, layers, instruments, sequences.
// Everything here is immutable once handed to the engine: an edit makes a new copy.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

namespace eps
{
constexpr int kTracks = 8, kLayers = 8, kPpq = 96, kSequences = 16;

struct Wave { std::vector<int16_t> pcm; double rate = 44100.0; std::string origin; };      // origin: "F:<sound>:<n>" when the plugin can make it again

enum ModSource { mOff, mLfo, mEnv1, mEnv2, mVel, mKbd, mPitchWheel, mModWheel, mPressure, mPedal, mRandom, mSources };
inline const char* const kModNames[] = { "OFF", "LFO", "ENV1", "ENV2", "VEL", "KBD", "PITCHWHL", "MODWHEEL", "PRESSURE", "PEDAL", "RANDOM" };
enum LoopMode { loopOff, loopBack, loopFwd, loopBidi, loopRelease, loopModes };
inline const char* const kLoopNames[] = { "FORWARD-NOLOOP", "BACKWARD-NOLOOP", "LOOP-FORWARD", "LOOP-BIDIRECT", "LOOP AND RELEASE" };
inline const char* const kFilterNames[] = { "F1=2LP F2=2HP", "F1=3LP F2=1HP", "F1=2LP F2=2LP", "F1=3LP F2=1LP" };
inline const char* const kLfoNames[] = { "TRIANGLE", "SINE", "SINE-TRI", "POS-SINE", "POS-TRI", "SAWTOOTH", "SQUARE" };
inline const char* const kEnvModes[] = { "NORMAL", "FINISH", "REPEAT" };

// Five levels, four times between them, then the release. Soft and hard: at velocity 1 and 127.
struct Env
{
    std::array<uint8_t, 5> soft { 127, 127, 127, 127, 127 }, hard { 127, 127, 127, 127, 127 };
    std::array<uint8_t, 5> time { 0, 0, 0, 0, 10 };
    int mode = 0, kbdTime = 0, velAttack = 0;
};
struct EnvShape { const char* name; Env env; };
// The shapes the machine offers under ENV TYPE.
inline const EnvShape kEnvShapes[] = {
    { "FULL ON",       { {127,127,127,127,127}, {127,127,127,127,127}, {20,20,20,20,10}, 0 } },
    { "ALL ZEROS",     { {0,0,0,0,0}, {0,0,0,0,0}, {0,0,0,0,0}, 0 } },
    { "FULL VELRANGE", { {0,0,0,0,0}, {127,127,127,127,127}, {20,20,20,20,10}, 0 } },
    { "SLOW STRING",   { {40,90,90,90,90}, {40,127,127,127,127}, {30,40,40,40,30}, 0 } },
    { "PIANO DECAY",   { {70,60,58,55,0}, {127,127,100,64,0}, {26,26,40,49,10}, 0 } },
    { "PERCUSSION",    { {90,90,30,25,0}, {127,127,112,90,0}, {20,40,40,50,0}, 1 } },
    { "RAMP UP",       { {0,64,60,54,50}, {0,127,98,82,78}, {58,40,40,40,16}, 0 } },
    { "RAMP DOWN",     { {96,0,0,0,0}, {127,0,0,0,0}, {67,40,40,40,16}, 0 } },
    { "SHORT BLIP",    { {0,127,0,0,0}, {2,127,0,0,0}, {2,20,40,40,16}, 0 } },
    { "BRASS FILTER",  { {0,64,58,53,40}, {34,127,98,82,48}, {30,40,40,40,16}, 0 } },
    { "REPEAT TRIANG", { {0,64,0,0,0}, {0,127,0,0,0}, {6,6,0,0,16}, 2 } },
    { "REPEAT RAMP",   { {64,64,0,0,0}, {127,127,0,0,0}, {0,5,0,0,16}, 2 } },
};

struct WaveSample
{
    std::string name = "WAVESAMPLE";
    std::shared_ptr<const Wave> wave;
    int layer = 0, root = 60, keyLo = 0, keyHi = 127, velLo = 0, velHi = 127;
    double fine = 0.0;                                  // semitones
    int start = 0, end = 0, loopStart = 0, loopEnd = 0, loop = loopOff;    // end and loopEnd exclusive
    int volume = 127, pan = 0, choke = 0; double gain = 1.0; bool fixedPitch = false;
    std::array<Env, 3> env;                              // pitch, filter, amplitude
    int pitchEnv = 0, pitchLfo = 0, pitchSrc = mOff, pitchAmt = 0, pitchRandom = 0;
    int filter = 3, fc1 = 127, fc2 = 127, fc1Env = 0, fc2Env = 0, fc1Kbd = 0, fc2Kbd = 0;
    int fcSrc = mOff, fcAmt = 0, reso = 0, drive = 0;
    int ampSrc = mOff, ampAmt = 0;
    int lfoWave = 0, lfoRate = 60, lfoDepth = 0, lfoDelay = 0, lfoSrc = mModWheel;

    WaveSample()
    {
        env[0] = kEnvShapes[1].env; env[1] = kEnvShapes[0].env;
        env[2].soft = { 40, 40, 40, 40, 40 };
    }
};
struct Layer { std::string name = "LAYER"; int velLo = 0, velHi = 127, glide = 0; bool legato = false; };

struct Instrument
{
    std::string name = "EMPTY", source;                  // source: how to find it again (factory name)
    uint32_t uid = 0;
    bool kit = false;
    std::array<Layer, kLayers> layers;
    std::array<uint8_t, 4> patch { 0xff, 0xff, 0xff, 0xff };   // layers under patch select 00, *0, 0*, **
    std::vector<WaveSample> ws;
    std::array<int, 8> rowNotes { 36, 38, 42, 46, 39, 41, 45, 49 };
    std::array<std::string, 8> rowNames;
    int bend = 2;
};

struct SeqEvent { int tick = 0, length = 12; uint8_t track = 0, note = 60, vel = 100; int64_t bornPass = -1; };
struct Sequence
{
    std::string name; int bars = 1;
    std::vector<SeqEvent> events;                        // sorted by tick
    int length() const { return bars * 4 * kPpq; }
    void sort() { std::stable_sort (events.begin(), events.end(), [] (auto& a, auto& b) { return a.tick < b.tick; }); }
};
struct SongStep { int seq = 0, repeats = 1; };
struct SeqBank { std::array<Sequence, kSequences> seq; std::vector<SongStep> song; };
}
