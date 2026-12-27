#include "Engine.h"

namespace eps
{
void Engine::setEffects (std::shared_ptr<const EffectRom> r)
{
    rom = std::move (r); esp.clear(); fxNow = -1;
    if (rom != nullptr) for (auto& p : rom->programs) { esp.push_back (std::make_unique<EspEffect>()); esp.back()->load (p); }
}

void Engine::prepare (double hostRate, int maxBlock)
{
    fs = hostRate; maxHost = std::max (16, maxBlock);
    rec.assign ((size_t) (fs * 40.0), 0.0f); if (sampleState != sDone) { sampleState = sIdle; recLen = 0; }
    for (auto& v : voice) v.kill();
    const size_t big = (size_t) (maxHost * std::max (1.0, 48000.0 / fs) * 1.2 + 256);
    const auto alloc = [&] (std::vector<std::vector<float>>& b, size_t ch, size_t n) { b.assign (ch, std::vector<float> (n, 0.0f)); };
    alloc (bus, 8, kChunk); alloc (trk, 2, kChunk); alloc (tmp, 8, big + 512); alloc (mix, 18, big); alloc (hostTmp, 18, (size_t) maxHost + 64);
    srcMain.alloc (2, (int) big); srcAux.alloc (16, (int) big); srcDown.alloc (6, 1024); srcUp.alloc (2, 4096);
    plain.prepare (std::max (fs, 48000.0));
    re = 0; fxNow = -1; Params p; setRates (true, p); volSmooth = 1;
    for (auto& x : tg) x = { 1, 1 };
}

void Engine::setRates (bool hd, const Params& p)
{
    double fr = fxNow >= 0 && fxNow < (int) esp.size() ? esp[(size_t) fxNow]->program()->rate : 0.0;
    if (fr <= 0) fr = hd ? fs : 29761.9;
    // The hardware's own rule: the chosen effect sets the clock of the whole machine.
    const double r = hd ? fs : fr;
    (void) p;
    if (r == re && fr == fxRate && hd == hdNow) return;
    re = r; fxRate = fr; hdNow = hd; rateNow = re;
    if (esp.empty()) plain.prepare (fxRate);
    srcMain.set (re, fs); srcAux.set (re, fs); srcDown.set (re, fxRate); srcUp.set (fxRate, re);
}

void Engine::noteOn (int t, int note, int vel, const Params& p, bool fromSeq)
{
    const auto* in = inst[(size_t) t].get(); if (in == nullptr || p.track[(size_t) t].mute) return;
    const int limit = hdNow ? kMaxVoices : fxRate > 40000 ? 13 : 20;
    for (int l = 0; l < kLayers; ++l)
    {
        const auto& lay = in->layers[(size_t) l];
        if (! (in->patch[(size_t) p.patch] >> l & 1) || vel < lay.velLo || vel > lay.velHi) continue;
        for (int k = (int) in->ws.size() - 1; k >= 0; --k)
        {
            const auto& w = in->ws[(size_t) k];
            if (w.layer != l || note < w.keyLo || note > w.keyHi || vel < w.velLo || vel > w.velHi || w.wave == nullptr || w.end - w.start < 2) continue;
            if (w.choke > 0) for (auto& v : voice) if (v.active && v.track == t && v.ws->choke == w.choke) v.kill();
            Voice* best = nullptr; int used = 0;
            for (int i = 0; i < limit; ++i) { if (voice[(size_t) i].active) ++used; else if (best == nullptr) best = &voice[(size_t) i]; }
            if (best == nullptr)         // take the oldest released voice, or else the quietest old one
            {
                float score = -1;
                for (int i = 0; i < limit; ++i) { auto& v = voice[(size_t) i]; const float s = (v.held || v.sustained ? 0.0f : 1000.0f) + (float) std::min<uint64_t> (v.age, 100000) * 0.001f + (1.0f - std::min (1.0f, v.level)) * 10.0f; if (s > score) { score = s; best = &v; } }
            }
            rng = rng * 1664525u + 1013904223u;
            best->start (w, t, note, (float) vel / 127.0f, lastNote[(size_t) t] > 0 ? lastNote[(size_t) t] : note, lay.glide, p.track[(size_t) t], rng >> 8);
            best->wsIndex = k; best->fromSeq = fromSeq;
            break;                       // one wavesample per layer
        }
    }
    lastNote[(size_t) t] = note;
}

void Engine::noteOff (int t, int note, bool fromSeq)
{
    for (auto& v : voice) if (v.active && v.held && v.track == t && v.note == note && v.fromSeq == fromSeq) { if (sustain[(size_t) t] && ! fromSeq) { v.held = false; v.sustained = true; } else v.noteOff(); }
}

void Engine::trackKey (int t, int note, int vel, const Params& p)
{
    if (vel > 0)
    {
        noteOn (t, note, vel, p, false);
        keysDown[(size_t) (note >> 5)] |= 1u << (note & 31);
        if (p.record && running) held[(size_t) t][(size_t) note] = { true, tick, vel, pass, seqNow };
    }
    else
    {
        noteOff (t, note, false);
        keysDown[(size_t) (note >> 5)] &= ~(1u << (note & 31));
        auto& h = held[(size_t) t][(size_t) note];
        if (h.on)
        {
            h.on = false; const auto* s = bank != nullptr ? &bank->seq[(size_t) h.seq] : nullptr; if (s == nullptr) return;
            const int len = s->length(); double d = tick - h.tick; if (d < 0) d += len;
            const int q = std::max (1, p.quantise); int at = (int) std::lround (h.tick / q) * q; at %= len;
            Recorded r; r.seq = h.seq; r.e.tick = at; r.e.length = std::max (6, (int) d); r.e.track = (uint8_t) t; r.e.note = (uint8_t) note; r.e.vel = (uint8_t) h.vel; r.e.bornPass = pass;
            recorded.push ([&] (Recorded& c) { c = r; });
        }
    }
}

void Engine::handle (const Midi& m, const Params& p)
{
    const int st = m.a & 0xf0, ch = m.a & 15, t = p.multi ? std::min (ch, kTracks - 1) : p.selected;
    auto& c = ctl[(size_t) t];
    switch (st)
    {
        case 0x90: trackKey (t, m.b & 127, m.c, p); break;
        case 0x80:
            trackKey (t, m.b & 127, 0, p);
            if (! p.multi) for (int k = 0; k < kTracks; ++k) if (k != t) noteOff (k, m.b & 127, false);     // the track was changed under a held key
            break;
        case 0xb0:
            if (m.b == 1) c.modWheel = (float) m.c / 127.0f;
            else if (m.b == 4 || m.b == 11) c.pedal = (float) m.c / 127.0f;
            else if (m.b == 64)
            {
                sustain[(size_t) t] = m.c >= 64;
                if (m.c < 64) for (auto& v : voice) if (v.active && v.sustained && v.track == t) { v.sustained = false; v.noteOff(); }
            }
            else if (m.b == 120 || m.b == 123) { for (auto& v : voice) if (v.track == t) v.noteOff(); for (auto& k : keysDown) k = 0; }
            break;
        case 0xd0: c.pressure = (float) m.b / 127.0f; break;
        case 0xe0: c.pitchWheel = (float) ((m.c << 7 | m.b) - 8192) / 8192.0f; break;
        default: break;
    }
}

void Engine::runSequencer (double ticks, const Params& p)      // from tick to tick + ticks, which never crosses the end
{
    const auto* s = sequence(); if (s == nullptr) return;
    const auto swung = [&] (int t) { const int g = kPpq / 4; return t / g % 2 == 1 ? t + p.swing * (float) g * 0.5f : (float) t; };
    for (const auto& e : s->events)
    {
        if (e.tick > tick + ticks) break;
        const double at = swung (e.tick);
        if (at >= tick && at < tick + ticks && e.bornPass != pass)
        {
            noteOn (e.track, e.note, e.vel, p, true);
            for (auto& x : playing) if (x.track < 0) { x = { e.track, e.note, (double) std::max (3, e.length) }; break; }
        }
    }
    if (p.click) { const double b = std::ceil (tick / kPpq) * kPpq; if (b < tick + ticks) { clickPhase = 0; clickHz = std::fmod (b, kPpq * 4.0) < 1 ? 1600.0f : 1000.0f; } }
}

void Engine::runEffect (const float* const* in, float* const* out, int n, const Params& p)
{
    const bool chip = fxNow >= 0 && fxNow < (int) esp.size();
    for (int i = 0; i < n; ++i)
    {
        const float x[6] { in[0][i], in[1][i], in[2][i], in[3][i], in[4][i], in[5][i] };
        if (chip) esp[(size_t) fxNow]->process (x, out[0][i], out[1][i]);
        else plain.process (fxNow & 3, x, p.fxValue.data(), out[0][i], out[1][i]);
    }
}

void Engine::renderEngine (int n, const Params& p, bool aux)
{
    const double ticksPerSample = (p.hostSync && p.hostPlaying ? p.hostBpm : p.hostSync ? p.hostBpm : p.tempo) / 60.0 * kPpq / re;
    int done = 0;
    while (done < n)
    {
        int m = std::min (kChunk, n - done);
        const auto* s = sequence();
        if (running && s != nullptr)
        {
            const int len = s->length();
            if (tick >= len) tick = 0;
            m = std::clamp ((int) std::ceil ((len - tick) / ticksPerSample), 1, m);
            const double span = std::min (m * ticksPerSample, len - tick);
            runSequencer (span, p);
            tick += span;
            if (tick >= len - 1e-6)
            {
                tick = 0; ++pass;
                if (p.songMode && ! bank->song.empty())
                {
                    step %= (int) bank->song.size();
                    if (++rep >= bank->song[(size_t) step].repeats) { rep = 0; step = (step + 1) % (int) bank->song.size(); }
                    seqNow = bank->song[(size_t) step].seq;
                }
                else seqNow = p.sequence;
            }
        }
        for (auto& x : playing) if (x.track >= 0) { x.left -= m * ticksPerSample; if (x.left <= 0) { noteOff (x.track, x.note, true); x.track = -1; } }

        for (auto& b : bus) std::fill_n (b.data(), m, 0.0f);
        for (int t = 0; t < kTracks; ++t)
        {
            const auto& tp = p.track[(size_t) t]; bool any = false; float* a = trk[0].data(); float* b = trk[1].data();
            std::fill_n (a, m, 0.0f); std::fill_n (b, m, 0.0f);
            for (auto& v : voice) if (v.active && v.track == t && v.ws != nullptr) { v.render (a, b, m, re, hdNow, ctl[(size_t) t], tp, inst[(size_t) t]->bend, p.tune); any = true; }
            auto& g = tg[(size_t) t]; const float to = tp.mute ? 0.0f : tp.gain, dg = (to - g[0]) / (float) m; float pk = 0;
            const bool own = aux && mix[(size_t) (2 + t * 2)].size() > 0;
            const int o = tp.bus <= 0 ? 6 : (tp.bus - 1) * 2;
            for (int i = 0; i < m; ++i)
            {
                g[0] += dg; const float l = a[i] * g[0], r = b[i] * g[0]; pk = std::max (pk, std::max (std::abs (l), std::abs (r)));
                if (own) { mix[(size_t) (2 + t * 2)][(size_t) (done + i)] = l; mix[(size_t) (3 + t * 2)][(size_t) (done + i)] = r; }
                bus[(size_t) o][(size_t) i] += l * 0.5f; bus[(size_t) o + 1][(size_t) i] += r * 0.5f;
            }
            const float old = trackLevel[(size_t) t]; trackLevel[(size_t) t] = std::max (pk, any ? old * 0.985f : old * 0.96f);
        }
        float* ml = mix[0].data() + done; float* mr = mix[1].data() + done;
        const float* in6[6] { bus[0].data(), bus[1].data(), bus[2].data(), bus[3].data(), bus[4].data(), bus[5].data() };
        if (! p.fxOn || fxNow < 0)
            for (int i = 0; i < m; ++i) { ml[i] = bus[0][(size_t) i] + bus[2][(size_t) i] + bus[4][(size_t) i]; mr[i] = bus[1][(size_t) i] + bus[3][(size_t) i] + bus[5][(size_t) i]; }
        else if (std::abs (fxRate - re) < 0.5) { float* o[2] { ml, mr }; runEffect (in6, o, m, p); }
        else
        {
            srcDown.push (in6, m); const int k = std::min (srcDown.avail(), 512);
            float* d[6] { tmp[0].data(), tmp[1].data(), tmp[2].data(), tmp[3].data(), tmp[4].data(), tmp[5].data() }; srcDown.pull (d, k);
            float* w[2] { tmp[6].data(), tmp[7].data() }; runEffect (d, w, k, p);
            srcUp.push (w, k); const int got = std::min (m, srcUp.avail()); float* o[2] { ml + (m - got), mr + (m - got) };
            for (int i = 0; i < m - got; ++i) ml[i] = mr[i] = 0;      // only in the first blocks, while the converters fill
            srcUp.pull (o, got);
        }
        for (int i = 0; i < m; ++i)
        {
            ml[i] = (ml[i] + bus[6][(size_t) i]) * 1.5f; mr[i] = (mr[i] + bus[7][(size_t) i]) * 1.5f;
            if (clickPhase < 0.04) { const float c = (float) (std::sin (clickPhase * clickHz * 6.2831853) * std::exp (-clickPhase * 90)) * 0.4f; ml[i] += c; mr[i] += c; clickPhase += 1.0 / re; }
        }
        done += m;
    }
}

void Engine::process (const float* const* in, float* L, float* R, float* const* aux, int n, const Midi* midi, int midiCount, const Params& p)
{
    if (n > maxHost)       // a host that breaks its promise: serve it in pieces
    {
        for (int o = 0; o < n; o += maxHost)
        {
            const int m = std::min (maxHost, n - o); const float* i2[2] { in ? in[0] + o : nullptr, in ? in[1] + o : nullptr }; float* a2[16];
            for (int k = 0; k < 16; ++k) a2[k] = aux != nullptr && aux[k] != nullptr ? aux[k] + o : nullptr;
            Midi mm[256]; int c = 0; for (int k = 0; k < midiCount && c < 256; ++k) if (midi[k].offset >= o && midi[k].offset < o + m) { mm[c] = midi[k]; mm[c++].offset -= o; }
            auto q = p; q.hostPpq += o / fs * p.hostBpm / 60.0;
            process (in ? i2 : nullptr, L + o, R + o, aux != nullptr ? a2 : nullptr, m, mm, c, q);
        }
        return;
    }
    while (cmd.pop ([&] (Cmd& c)
    {
        if (c.type == 0)
        {
            auto& slot = inst[(size_t) c.index]; const bool same = slot != nullptr && c.inst != nullptr && slot->uid == c.inst->uid;
            slot.swap (c.inst);          // the old one goes back into the queue cell and dies on the message thread
            for (auto& v : voice) if (v.track == c.index && v.ws != nullptr)
            {
                if (same && slot != nullptr && v.wsIndex < (int) slot->ws.size() && slot->ws[(size_t) v.wsIndex].wave != nullptr) v.ws = &slot->ws[(size_t) v.wsIndex];
                else { v.kill(); v.ws = nullptr; }
            }
        }
        else bank.swap (c.bank);
    })) {}

    const int wantFx = std::clamp (p.fx, 0, effectCount() - 1);
    if (wantFx != fxNow) { fxNow = wantFx; if (fxNow < (int) esp.size()) esp[(size_t) fxNow]->chip.clear(), esp[(size_t) fxNow]->load (*esp[(size_t) fxNow]->program()); setRates (p.hd, p); srcDown.reset(); srcUp.reset(); }
    setRates (p.hd, p);
    if (fxNow < (int) esp.size()) { auto& e = *esp[(size_t) fxNow]; e.setWide (p.hd); e.fast = ctl[(size_t) p.selected].modWheel > 0.5f; for (size_t i = 0; i < e.program()->params.size(); ++i) e.set (i, p.fxValue[i]); }

    if (panicFlag.exchange (false)) { for (auto& v : voice) v.kill(); for (auto& x : playing) x.track = -1; for (auto& k : keysDown) k = 0; for (auto& h : held) for (auto& x : h) x.on = false; }

    // one switch: PLAY (or the host's transport while SYNC is on) runs the sequencer
    const bool hostRuns = p.hostSync && p.hostPlaying, run = p.play || hostRuns;
    if (run && ! wasRunning) { tick = 0; ++pass; step = rep = 0; seqNow = p.songMode && bank != nullptr && ! bank->song.empty() ? bank->song[0].seq : p.sequence; }
    if (! run && wasRunning) { for (auto& x : playing) if (x.track >= 0) { noteOff (x.track, x.note, true); x.track = -1; } }
    wasRunning = run; running = run;
    if (hostRuns && bank != nullptr && ! p.songMode)
    {
        const double len = sequence()->length(), want = std::fmod (std::fmod (p.hostPpq * kPpq, len) + len, len); double d = std::abs (want - tick); d = std::min (d, len - d);
        if (d > 3.0) { tick = want; ++pass; }          // start, locate or loop: follow the host
    }

    UiNote u; while (ui.pop ([&] (UiNote& x) { u = x; })) { if (u.note >= 0) trackKey (u.track, u.note, u.vel, p); else { ctl[(size_t) u.track].pitchWheel = (float) (-1 - u.note) / 4096.0f - 1.0f; ctl[(size_t) u.track].modWheel = (float) u.vel / 127.0f; } }

    // engine samples for this host block
    const bool direct = std::abs (re - fs) < 1e-6; bool anyAux = false;
    if (aux != nullptr) for (int k = 0; k < 16; ++k) anyAux |= aux[k] != nullptr;
    const int total = direct ? n : srcMain.need (n);
    int at = 0, mi = 0;
    // render up to each MIDI event, then play it: exact to the sample
    const auto renderSpan = [&] (int upTo)
    {
        if (upTo <= at) return;
        // renderEngine writes from 0: shift by rendering into the head, then moving into place
        const int m = upTo - at; renderEngine (m, p, anyAux);
        const float* q[18]; for (size_t k = 0; k < 18; ++k) q[k] = mix[k].data();
        if (direct)
        {
            std::memcpy (hostTmp[0].data() + at, q[0], sizeof (float) * (size_t) m); std::memcpy (hostTmp[1].data() + at, q[1], sizeof (float) * (size_t) m);
            if (anyAux) for (size_t k = 2; k < 18; ++k) std::memcpy (hostTmp[k].data() + at, q[k], sizeof (float) * (size_t) m);
        }
        else { srcMain.push (q, m); if (anyAux) srcAux.push (q + 2, m); }
        at = upTo;
    };
    for (; mi < midiCount; ++mi) { renderSpan (std::min (total, direct ? midi[mi].offset : (int) ((double) midi[mi].offset * total / n))); handle (midi[mi], p); }
    renderSpan (total);
    float* h[18]; for (size_t k = 0; k < 18; ++k) h[k] = hostTmp[k].data();
    if (! direct) { srcMain.pull (h, n); if (anyAux) { const int k = std::min (n, srcAux.avail()); for (int c = 2; c < 18; ++c) std::fill_n (h[c], n, 0.0f); srcAux.pull (h + 2, k); } }

    float pl = 0, pr = 0, il = 0; const float dv = (p.volume - volSmooth) / (float) n; int sp = scopePos;
    for (int i = 0; i < n; ++i)
    {
        volSmooth += dv; const float inMono = in != nullptr ? 0.5f * (in[0][i] + in[1][i]) : 0.0f;
        const float outL = h[0][i], outR = h[1][i]; il = std::max (il, std::abs (inMono));
        const float take = p.sampleSource == 0 ? inMono : 0.5f * (outL + outR);
        int s = sampleState;
        if (s == sArmed && std::abs (take) >= p.threshold) { int e = sArmed; sampleState.compare_exchange_strong (e, sRecording); s = sampleState; }
        if (s == sRecording) { const int k = recLen; if (k < (int) rec.size()) { rec[(size_t) k] = take; recLen = k + 1; } else sampleState = sDone; }
        float a = (outL + inMono * p.monitor) * volSmooth, b = (outR + inMono * p.monitor) * volSmooth;
        dcL += 0.0004f * (a - dcL); dcR += 0.0004f * (b - dcR); a -= dcL; b -= dcR;
        const auto lim = [] (float x) { const float y = std::abs (x); return y <= 0.85f ? x : std::copysign (0.85f + 0.14f * std::tanh ((y - 0.85f) / 0.14f), x); };   // clean to -1.4 dB, then round
        L[i] = lim (a); R[i] = lim (b);
        pl = std::max (pl, std::abs (L[i])); pr = std::max (pr, std::abs (R[i]));
        scope[(size_t) sp] = 0.5f * (L[i] + R[i]); sp = (sp + 1) & 8191;
    }
    scopePos = sp; volSmooth = p.volume;
    if (anyAux) for (int k = 0; k < 16; ++k) if (aux[k] != nullptr) std::memcpy (aux[k], h[2 + k], sizeof (float) * (size_t) n);
    peakL = std::max (pl, peakL * 0.9f); peakR = std::max (pr, peakR * 0.9f); inLevel = std::max (il, inLevel * 0.9f);
    tickPos = tick; currentSeq = seqNow; songStep = step;
    int act = 0; const Voice* newest = nullptr; for (auto& v : voice) if (v.active) { ++act; if (v.track == p.selected && (newest == nullptr || v.age < newest->age)) newest = &v; }
    voicesNow = act; playPos = newest != nullptr ? (float) newest->position() : -1.0f; playWs = newest != nullptr ? newest->wsIndex : -1;
}
}
