// One voice of the ES5505 "OTIS" sample player, and what the EPS-16 PLUS software does around it.
//
// Chip: 20.9-bit address counter with linear interpolation, then four one-pole stages. Two always
// low-pass on K1; the other two set by the filter mode (after MAME's es5506.cpp, BSD-3-Clause,
// copyright Aaron Giles). Timing, envelope rates, LFO shapes and curves follow the tables in the
// machine's ROM. Resonance and drive are additions: at 0 the original path is untouched.
#pragma once
#include "Model.h"

namespace eps
{
constexpr double kTick = 0.012;          // the ROM's LFO table is exact 0.05..20 Hz at a 12 ms tick

inline double envTicks (int t)           // 1..6 ticks, then doubling every ten steps
{
    t = std::clamp (t, 0, 99);
    if (t <= 6) return t;
    if (t <= 9) return 6.0 + (t - 6) * 0.6667;
    return 8.0 * std::pow (2.0, (t - 9) / 10.0);
}
inline float volumeDb (float v)          // 0..127 through the ROM's volume curve (4-bit exponent, 4-bit mantissa)
{
    float c;
    if (v <= 1) c = 0; else if (v <= 17) c = 8 * (v - 1); else if (v <= 33) c = 128 + 4 * (v - 17);
    else if (v <= 65) c = 192 + 1.5f * (v - 33); else c = 240 + 0.2419f * (v - 65);
    return (c - 255.0f) * 0.37629f;
}
inline float volumeGain (float v) { return v <= 0.0f ? 0.0f : std::pow (10.0f, volumeDb (v) * 0.05f) * std::min (1.0f, v); }

inline float cutoffK (float fc)          // 0..127 -> filter coefficient 0..1, every 32nd entry of the ROM's curve
{
    static const float t[33] = { 0,7,17,28,42,59,81,107,139,179,229,289,362,452,559,689,844,1026,1237,1479,1750,2045,2356,2671,2976,3255,3497,3694,3846,3956,4031,4076,4095 };
    const float x = std::clamp (fc, 0.0f, 127.0f) * (32.0f / 127.0f);
    const int i = std::min (31, (int) x); const float f = x - (float) i;
    return (t[i] + (t[i + 1] - t[i]) * f) / 4096.0f;
}

struct Controls
{
    float pitchWheel = 0, modWheel = 0, pressure = 0, pedal = 0;     // -1..1, 0..1
};
struct TrackParams          // the panel's live offsets for one track
{
    float gain = 1, pan = 0, cutoff = 0, reso = 0, attack = 0, decay = 0, sustain = 0, release = 0, lfo = 0, tune = 0, drive = 0;
    int bus = 1; bool mute = false;
};

class EnvRunner
{
public:
    void start (const Env& e, float vel, int key, float atkOff)
    {
        const float curve = vel * vel * 0.4f + vel * 0.6f;
        for (size_t i = 0; i < 5; ++i) lev[i] = (float) e.soft[i] + ((float) e.hard[i] - (float) e.soft[i]) * curve;
        for (size_t i = 0; i < 5; ++i) tim[i] = e.time[i];
        tim[0] = std::clamp (tim[0] - (float) e.velAttack * vel, 0.0f, 99.0f);
        kbd = (float) e.kbdTime * (float) (key - 60) / 60.0f;
        mode = e.mode; stage = 0; pos = 0;
        value = atkOff > 0.0f ? 0.0f : lev[0]; from = value;
        released = false;
    }
    void release() { if (! released && mode != 1) { released = true; stage = 5; from = value; pos = 0; } }
    // advance by dt seconds; offsets come from the panel sliders
    float run (double dt, float atk, float dec, float sus, float rel)
    {
        if (stage < 4)
        {
            for (int guard = 0; guard < 6 && dt > 0 && stage < 4; ++guard)
            {
                const float off = stage == 0 ? atk : dec;
                const double len = secs (tim[(size_t) stage] + off);
                const float to = target (stage + 1, sus);
                if (pos + dt >= len) { dt -= std::max (0.0, len - pos); pos = 0; value = from = to; ++stage; if (stage == 4 && mode == 2) { stage = 0; value = from = lev[0]; } if (stage == 4 && mode == 1) { stage = 5; } }
                else { pos += dt; value = from + (to - from) * (float) (pos / len); dt = 0; }
            }
        }
        else if (stage == 4) value = target (4, sus);
        else if (stage == 5)
        {
            const double len = std::max (0.004, secs (tim[4] + rel));
            pos += dt; value = std::max (0.0f, from * (float) (1.0 - pos / len));
            if (pos >= len) { value = 0; stage = 6; }
        }
        return value;
    }
    bool done() const { return stage == 6 || (stage == 4 && lev[4] <= 0.0f && value <= 0.0f); }
    float value = 0;
private:
    std::array<float, 5> lev {}, tim {};
    float kbd = 0, from = 0; int mode = 0, stage = 6; double pos = 0; bool released = false;
    double secs (float t) const { return envTicks ((int) std::lround (std::clamp (t - kbd, 0.0f, 99.0f))) * kTick; }
    float target (int s, float sus) const { return s == 4 ? std::clamp (lev[4] + sus, 0.0f, 127.0f) : lev[(size_t) s]; }
};

struct SincTable                          // 8-point windowed sinc for the HD mode
{
    float c[513][8];
    SincTable()
    {
        for (int p = 0; p <= 512; ++p)
        {
            double sum = 0;
            for (int i = 0; i < 8; ++i)
            {
                const double x = i - 3 - p / 512.0, w = 0.5 + 0.5 * std::cos (3.14159265358979 * std::clamp (x / 4.0, -1.0, 1.0));
                const double v = (std::abs (x) < 1e-9 ? 1.0 : std::sin (3.14159265358979 * x) / (3.14159265358979 * x)) * w;
                c[p][i] = (float) v; sum += v;
            }
            for (int i = 0; i < 8; ++i) c[p][i] /= (float) sum;
        }
    }
    static const SincTable& get() { static const SincTable t; return t; }
};

class Voice
{
public:
    bool active = false, held = false, sustained = false, fromSeq = false;
    int track = 0, note = 60, wsIndex = 0; uint64_t age = 0;
    const WaveSample* ws = nullptr;
    float level = 0;

    void start (const WaveSample& w, int trk, int n, float velocity, double glideFrom, int glideTime, const TrackParams& tp, uint32_t rnd)
    {
        ws = &w; track = trk; note = n; vel = velocity; active = held = true; sustained = false;
        dir = w.loop == loopBack ? -1 : 1;
        pos = dir > 0 ? w.start : std::max (w.start, w.end - 1);
        for (int i = 0; i < 3; ++i) env[i].start (w.env[(size_t) i], velocity, n, i == 2 ? tp.attack : 0.0f);
        random = (float) (rnd & 0xffff) / 32768.0f - 1.0f;
        lfoPhase = 0; age = 0; time = 0; level = 0;
        for (auto& x : s) x = 0;
        glide = glideTime > 0 ? glideFrom - n : 0.0; glideRate = glideTime > 0 ? 1.0 / (envTicks (glideTime) * kTick) : 0.0;
        first = true; relLoop = false;
    }
    void noteOff() { held = false; for (auto& e : env) e.release(); if (ws != nullptr && ws->loop == loopRelease) relLoop = true; }
    void kill() { active = false; }

    // Adds n samples (up to 32) to L/R.
    void render (float* L, float* R, int n, double rate, bool hd, const Controls& c, const TrackParams& tp, int bend, double masterTune)
    {
        if (! active) return;
        const auto& w = *ws; const auto& wave = *w.wave;
        const double dt = n / rate; time += dt;
        const float e1 = env[0].run (dt, 0, 0, 0, 0) / 127.0f, e2 = env[1].run (dt, 0, tp.decay, 0, tp.release) / 127.0f;
        const float e3 = env[2].run (dt, tp.attack, tp.decay, tp.sustain, tp.release);
        const float lfo = runLfo (dt, c, tp);
        const auto mod = [&] (int src) -> float
        {
            switch (src)
            {
                case mLfo: return lfo; case mEnv1: return e1; case mEnv2: return e2; case mVel: return vel;
                case mKbd: return (float) (note - 60) / 60.0f; case mPitchWheel: return c.pitchWheel; case mModWheel: return c.modWheel;
                case mPressure: return c.pressure; case mPedal: return c.pedal; case mRandom: return random; default: return 0.0f;
            }
        };
        if (glide != 0.0) { const double g = glideRate * dt * 12.0; glide = glide > 0 ? std::max (0.0, glide - g) : std::min (0.0, glide + g); }
        const double semis = (w.fixedPitch ? 0.0 : note - w.root) + glide + w.fine + c.pitchWheel * bend + tp.tune + masterTune
                           + e1 * w.pitchEnv * 12.0 / 127.0 * 2.0 + lfo * (w.pitchLfo * 2.0 / 127.0) + mod (w.pitchSrc) * w.pitchAmt * 12.0 / 127.0 + random * w.pitchRandom / 127.0;
        double step = std::pow (2.0, semis / 12.0) * wave.rate / rate;
        if (! hd) step = std::floor (step * 512.0 + 0.5) / 512.0;               // the chip's 9 fraction bits
        step = std::clamp (step, 1.0 / 512.0, 64.0);

        const float key = (float) (note - 60);
        const float fm = mod (w.fcSrc) * (float) w.fcAmt + tp.cutoff;
        const float f1 = (float) w.fc1 + e2 * (float) w.fc1Env + key * (float) w.fc1Kbd / 64.0f + fm;
        const bool hp = w.filter < 2;
        const float f2 = (float) w.fc2 + e2 * (float) w.fc2Env + key * (float) w.fc2Kbd / 64.0f + (hp ? 0.0f : fm);
        // the coefficient is per sample at the chip's own rate: keep the same corner at any other
        const float fix = (float) (29761.9 / rate);
        const auto coef = [&] (float fc) { const float k = cutoffK (fc); return ! hd ? k : (k >= 0.9995f ? 1.0f : 1.0f - std::pow (1.0f - k, fix)); };
        const float nk1 = coef (f1);
        const float nk2 = hp ? (w.fc2 <= 0 && f2 <= 0 ? 1.0f : 1.0f - (1.0f - std::pow (1.0f - cutoffK (f2) * 0.6f, hd ? fix : 1.0f))) : coef (f2);
        const float r = std::clamp ((float) w.reso / 100.0f + tp.reso, 0.0f, 1.0f) * 3.6f;
        const float drv = (float) w.drive / 100.0f + tp.drive;

        const float amt = std::clamp (e3 * (1.0f + mod (w.ampSrc) * (float) w.ampAmt / 127.0f), 0.0f, 127.0f);
        const float g = volumeGain (amt) * volumeGain ((float) w.volume) * (float) w.gain;
        level = g;
        const float pan = std::clamp ((float) w.pan / 64.0f + tp.pan, -1.0f, 1.0f);
        const float nl = g * std::sqrt (0.5f * (1.0f - pan)) * 1.2f, nr = g * std::sqrt (0.5f * (1.0f + pan)) * 1.2f;
        if (first) { gl = nl; gr = nr; k1 = nk1; k2 = nk2; first = false; }
        const float in = 1.0f / (float) n, dgl = (nl - gl) * in, dgr = (nr - gr) * in, dk1 = (nk1 - k1) * in, dk2 = (nk2 - k2) * in;

        const int16_t* d = wave.pcm.data(); const int size = (int) wave.pcm.size();
        const int start = std::clamp (w.start, 0, size), end = std::clamp (w.end, start, size);
        const bool looping = (w.loop == loopFwd || w.loop == loopBidi || (w.loop == loopRelease && ! relLoop)) && w.loopEnd - w.loopStart >= 2;
        const int le = std::clamp (w.loopEnd, start, size), ls = std::clamp (w.loopStart, start, le);
        const auto& sinc = SincTable::get();
        const auto at = [&] (int i) -> float
        {
            if (looping && dir > 0 && i >= le) i = w.loop == loopBidi ? std::max (ls, 2 * le - 1 - i) : ls + (i - ls) % std::max (1, le - ls);
            return i >= start && i < end ? (float) d[i] : 0.0f;
        };
        for (int i = 0; i < n; ++i)
        {
            const int ip = (int) std::floor (pos); float x;
            if (hd)
            {
                const float f = (float) (pos - ip); const auto* q = sinc.c[(int) (f * 512.0f + 0.5f)];
                if (ip > start + 3 && ip + 4 < (looping ? le : end)) { x = 0; for (int j = 0; j < 8; ++j) x += q[j] * (float) d[ip - 3 + j]; }
                else { x = 0; for (int j = 0; j < 8; ++j) x += q[j] * at (ip - 3 + j); }
            }
            else
            {
                const float f = (float) ((int) ((pos - ip) * 512.0)) / 512.0f;
                const float a = at (ip); x = a + (at (ip + 1) - a) * f;
            }
            x *= 1.0f / 32768.0f;
            if (drv > 0.0f) { const float a = 1.0f + drv * 9.0f, y = x * a; x = y / (1.0f + std::abs (y)) * (1.0f + 0.35f * drv); }
            if (r > 0.0f) { const float y = x - r * s[4]; x = y / (1.0f + 0.35f * std::abs (y)); x *= 1.0f + 0.25f * r; }

            s[0] += k1 * (x - s[0]);
            const float p2 = s[1]; s[1] += k1 * (s[0] - s[1]);
            if (w.filter == 0)
            {
                const float h = s[1] - p2 + k2 * s[2]; const float p3 = s[2]; s[2] = h;      // pole 3 and 4 high-pass on K2
                s[3] = h - p3 + k2 * s[3]; out = s[3];
            }
            else if (w.filter == 1)
            {
                const float p3 = s[2]; s[2] += k1 * (s[1] - s[2]);
                s[3] = s[2] - p3 + k2 * s[3]; out = s[3];
            }
            else
            {
                const float k3 = w.filter == 2 ? k2 : k1;
                s[2] += k3 * (s[1] - s[2]); s[3] += k2 * (s[2] - s[3]); out = s[3];
            }
            s[4] = out;
            k1 += dk1; k2 += dk2; gl += dgl; gr += dgr;
            L[i] += out * gl; R[i] += out * gr;

            pos += step * dir;
            if (dir > 0)
            {
                if (looping && pos >= le)
                {
                    if (w.loop == loopBidi) { dir = -1; pos = std::max ((double) ls, 2.0 * le - 1 - pos); }
                    else { const double len = le - ls; pos = ls + std::fmod (pos - ls, len); }
                }
                else if (pos >= end) { active = false; break; }
            }
            else
            {
                if (w.loop == loopBidi && looping) { if (pos <= ls) { dir = 1; pos = std::min ((double) le - 1, 2.0 * ls - pos); } }
                else if (w.loop == loopBidi) { if (pos <= start) dir = 1; }
                else if (pos <= start) { active = false; break; }
            }
        }
        ++age;
        if (env[2].done()) active = false;
        for (auto& x : s) if (! (std::abs (x) < 32.0f)) x = 0;
    }
    float lastOut() const { return out; }
    double position() const { return pos; }
private:
    EnvRunner env[3];
    float vel = 1, random = 0, gl = 0, gr = 0, k1 = 1, k2 = 1, out = 0, s[5] {};
    double pos = 0, time = 0, lfoPhase = 0, glide = 0, glideRate = 0; int dir = 1; bool first = true, relLoop = false;

    float runLfo (double dt, const Controls& c, const TrackParams& tp)
    {
        const auto& w = *ws;
        const double hz = w.lfoRate < 20 ? 1.0 / (20 - w.lfoRate) : 1.0 + 0.25 * (w.lfoRate - 19);
        lfoPhase += dt * hz; lfoPhase -= std::floor (lfoPhase);
        const double p = lfoPhase; float x;
        const float tri = (float) (p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4), sine = (float) std::sin (p * 6.283185307179586);
        switch (w.lfoWave)
        {
            case 1: x = sine; break; case 2: x = std::clamp (sine * 1.18f, -1.0f, 1.0f) * 0.5f + tri * 0.5f; break;
            case 3: x = 0.5f + 0.5f * sine; break; case 4: x = 0.5f + 0.5f * tri; break;
            case 5: x = (float) (1 - 2 * p); break; case 6: x = p < 0.5 ? 1.0f : 0.0f; break; default: x = tri; break;
        }
        const double delay = envTicks (w.lfoDelay) * kTick;
        const float fade = delay > 0 ? (float) std::min (1.0, time / delay) : 1.0f;
        float depth = (float) w.lfoDepth / 127.0f + tp.lfo;
        if (w.lfoSrc == mModWheel) depth += c.modWheel * 0.5f; else if (w.lfoSrc == mPressure) depth += c.pressure * 0.5f;
        return x * fade * std::min (1.0f, depth);
    }
};
}
