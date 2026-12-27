// Ensoniq ES5510 "ESP" signal processor and the EPS-16 PLUS effect programs.
//
// The chip core follows MAME's es5510.cpp (BSD-3-Clause, copyright Christian Brunschen),
// reduced to a flat per-sample interpreter. The effect programs, their parameter tables and
// variations are NOT part of this source: they are read at run time from the user's own
// EPS-16 PLUS ROM. Block layout and parameter laws were worked out from that ROM.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>

namespace eps
{
inline double rateHz (int v)   // the ROM's LFO table: 0.05 Hz .. 20 Hz (99 = 20.8, straight on)
{
    v = std::clamp (v, 0, 99);
    return v < 20 ? 1.0 / (20 - v) : 1.0 + 0.25 * (v - 19);
}

class Esp
{
public:
    static constexpr int kDram = 65536;
    std::array<uint64_t, 160> instr {};
    std::array<int32_t, 256> gpr {};       // 24-bit, sign-extended
    bool wide = false;                      // true: 24-bit delay memory (the chip has 16)

    Esp() : dram ((size_t) kDram, 0) {}

    void clear()
    {
        std::fill (dram.begin(), dram.end(), 0);
        for (int i = 192; i < 256; ++i) gpr[(size_t) i] = 0;
        gpr[252] = -1; gpr[253] = -8388608; gpr[254] = 8388607;
        setMac (0, false); dbase = 0; ccr = cmr = 0; dil = 0; dol[0] = dol[1] = 0; dolN = 0;
    }
    void setDram (int address, int16_t v) { dram[(size_t) (address & (kDram - 1))] = v * 256; }

    // Buses 1..3 in, stereo out; -1..1.
    void process (const float* in6, float& outL, float& outR)
    {
        auto q = [] (float x) { return (int32_t) (std::clamp (x, -1.0f, 0.9999999f) * 8388608.0f); };
        gpr[235] = q (in6[0]); gpr[234] = q (in6[1]);
        gpr[239] = q (in6[2]); gpr[238] = q (in6[3]);
        gpr[241] = q (in6[4]); gpr[240] = q (in6[5]);
        run();
        outL = (float) gpr[237] * (1.0f / 8388608.0f);
        outR = (float) gpr[236] * (1.0f / 8388608.0f);
    }

    void write (int reg, int32_t v)
    {
        v = sx (v);
        if (reg < 242) { gpr[(size_t) reg] = v; return; }
        switch (reg)
        {
            case 242: setMac (((machl >> 24) << 24) | (v & 0xffffff), macOvf); break;
            case 243: setMac (((int64_t) v << 24) | (machl & 0xffffff), false); break;
            case 244: break;                                                // MEMSIZ: every ROM effect uses 64K
            case 245: dlen = (v >> 8) & 0xffff; break;
            case 246: abase = (v >> 8) & 0xffff; break;
            case 247: bbase = (v >> 8) & 0xffff; break;
            case 248: dbase = (v >> 8) & 0xffff; break;
            case 250: ccr = (uint8_t) ((v >> 16) & 0xf8); break;
            case 251: cmr = (uint8_t) ((v >> 16) & 0xfc); break;
            default: break;
        }
    }

private:
    std::vector<int32_t> dram;
    int64_t machl = 0; bool macOvf = false;
    int dlen = 0xffff, abase = 0, bbase = 0, dbase = 0;
    int32_t dil = 0, dol[2] {}; int dolN = 0;
    uint8_t ccr = 0, cmr = 0;
    static constexpr uint8_t N = 128, C = 64, V = 32, L = 16, Z = 8, NOT = 4;

    static int32_t sx (int32_t v) { return (int32_t) ((uint32_t) v << 8) >> 8; }

    int32_t read (int r) const { return gpr[(size_t) r]; }
    void setMac (int64_t v, bool ovf)
    {
        machl = v; macOvf = ovf;
        gpr[243] = ovf ? (v < 0 ? -8388608 : 8388607) : (int32_t) (v >> 24);
        gpr[242] = ovf ? (v < 0 ? 0 : -1) : sx ((int32_t) (v & 0xffffff));
    }
    void pushDol (int32_t v)
    {
        if (! wide) v &= ~0xff;
        if (dolN >= 2) { dol[0] = dol[1]; dol[1] = v; } else dol[dolN++] = v;
    }
    int32_t addf (int32_t a, int32_t b, uint8_t& f, bool sat)
    {
        const int32_t s = a + b;
        const uint32_t ur = ((uint32_t) a & 0xffffff) + ((uint32_t) b & 0xffffff);
        const bool ov = s > 8388607 || s < -8388608;
        int32_t r = sx (s);
        const bool neg = r < 0;
        f = 0;
        if (ur & 0x1000000) f |= C;
        if (ov) f |= V;
        if (ov != neg) f |= L;
        if (ov && sat) { r = s < 0 ? -8388608 : 8388607; if (s < 0) f |= N; }
        else { if (neg) f |= N; if (r == 0) f |= Z; }
        return r;
    }
    static void nz (int32_t r, uint8_t& f) { f = (uint8_t) ((f & ~(N | Z)) | (r < 0 ? N : 0) | (r == 0 ? Z : 0)); }
    int32_t alu (int op, int32_t a, int32_t b, uint8_t& f)
    {
        switch (op)
        {
            case 0: return addf (a, b, f, true);
            case 1: return addf (a, -b, f, true);
            case 2: return addf (a, b, f, false);
            case 3: return addf (a, -b, f, false);
            case 4: addf (a, -b, f, false); return a;
            case 5: a &= b; nz (a, f); return a;
            case 6: a |= b; nz (a, f); return a;
            case 7: a ^= b; nz (a, f); return a;
            case 8: { const bool neg = b < 0; f = (uint8_t) ((f & ~(N | C)) | (neg ? C : 0)); const int32_t r = neg ? ~b : b; f = (uint8_t) ((f & ~Z) | (r == 0 ? Z : 0)); return r; }
            case 9: return b;
            case 10: case 11:
            {
                const int64_t s = (int64_t) b * (op == 10 ? 4 : 256);
                const bool ov = s > 8388607 || s < -8388608;
                const int32_t r = ov ? (s < 0 ? -8388608 : 8388607) : (int32_t) s;
                f = (uint8_t) ((f & ~(N | Z | V)) | (r < 0 ? N : 0) | (r == 0 ? Z : 0) | (ov ? V : 0));
                return r;
            }
            case 12: f = (uint8_t) ((f & ~(N | C)) | (b < 0 ? C : 0)); return (b << 15) & 0x7fffff;
            case 13: return addf (8388607, -b, f, false);
            case 14: f = (uint8_t) ((f & ~(N | C)) | (b < 0 ? N : 0) | (b & 1 ? C : 0)); return b >> 1;
            default: return 0;
        }
    }

    void run()
    {
        // operand select: ALU source, ALU destination, MAC source, MAC destination; 1 register, 2 delay, 3 both
        static constexpr uint8_t sel[16][4] = {
            {1,1,1,1},{1,1,1,2},{1,1,1,3},{1,1,2,1},{1,1,2,3},{1,2,1,1},{1,2,2,1},{1,3,1,1},
            {1,3,2,1},{2,1,1,1},{2,1,1,2},{2,1,1,3},{2,1,2,1},{2,1,2,3},{2,3,1,1},{2,3,2,1} };
        struct Mac { int32_t c = 0, d = 0; int reg = 255; uint8_t dst = 1; bool acc = false, on = false; } mac;
        struct Alu { int32_t a = 0, b = 0; int reg = 255, op = 9; uint8_t dst = 1; bool on = false, flags = false; } al;
        struct Ram { int cyc = 0, adr = 0; } ram, r1, r2;      // 0 read, 1 write, 2 dump

        for (int pc = 0; pc < 160; ++pc)
        {
            r2 = r1; r1 = ram;
            const uint64_t in = instr[(size_t) pc];
            if (r2.cyc != 1) gpr[244] = dil = dram[(size_t) r2.adr];

            const int off = (gpr[(size_t) pc] >> 8) & 0xffff;
            switch ((in >> 3) & 7)
            {
                case 0: ram = { 0, delay (off) }; break;
                case 1: ram = { 1, delay (off) }; break;
                case 2: ram = { 0, (abase + off) & 0xffff }; break;
                case 3: ram = { 1, (abase + off) & 0xffff }; break;
                case 4: ram = { 0, (bbase + off) & 0xffff }; break;
                case 5: ram = { 2, delay (off) }; break;
                default: ram = { 0, 0 }; break;
            }
            const auto* s = sel[(in >> 8) & 15];
            const bool skippable = (in & 0x80) != 0;
            bool skip = false;
            if (skippable)
            {
                skip = (ccr & cmr & 0xf8) != 0;
                if (cmr & NOT) skip = ! skip;
            }

            if (mac.on)      // result of the multiplier's last instruction
            {
                const int64_t p = ((int64_t) mac.c * mac.d) << 1;
                const int64_t r = mac.acc ? p + machl : p;
                setMac (r, r < -(int64_t (1) << 47) || r >= (int64_t (1) << 47));
                const int32_t t = gpr[243];
                if (mac.dst & 1) write (mac.reg, t);
                if (mac.dst & 2) pushDol (t);
            }
            mac.reg = (int) ((in >> 32) & 255);
            mac.dst = s[3];
            mac.acc = ((in >> 6) & 1) != 0;
            mac.on = ! skip;
            mac.c = s[2] == 1 ? read (mac.reg) : dil;
            mac.d = read ((int) ((in >> 40) & 255));

            if (al.on)
            {
                uint8_t f = ccr;
                const int32_t r = alu (al.op, al.a, al.b, f);
                if (al.op != 4)
                {
                    if (al.dst & 1) write (al.reg, r);
                    if (al.dst & 2) pushDol (r);
                }
                if (al.flags) ccr = f;
            }
            const int op = (int) ((in >> 12) & 15), bReg = (int) ((in >> 24) & 255);
            al.reg = (int) ((in >> 16) & 255);
            al.op = op;
            al.dst = s[1];
            al.on = (! skip || op == 4) && op != 15;
            al.flags = ! skippable || op == 4;
            if (op != 15)
            {
                if (op >= 8) al.b = s[0] == 1 ? read (bReg) : dil;
                else { al.a = s[0] == 1 ? read (al.reg) : dil; al.b = read (bReg); }
            }
            if (r1.cyc != 0)
            {
                if (r1.cyc == 1) dram[(size_t) r1.adr] = dol[0];
                dol[0] = dol[1];
                if (dolN > 0) --dolN;
            }
            if (op == 15)
            {
                if (--dbase < 0) dbase = dlen;
                // the pipeline runs on into the next sample: finish this multiply now
                if (mac.on)
                {
                    const int64_t p = ((int64_t) mac.c * mac.d) << 1;
                    const int64_t r = mac.acc ? p + machl : p;
                    setMac (r, r < -(int64_t (1) << 47) || r >= (int64_t (1) << 47));
                    const int32_t t = gpr[243];
                    if (mac.dst & 1) write (mac.reg, t);
                    if (mac.dst & 2) pushDol (t);
                }
                if (ram.cyc != 0)
                {
                    if (ram.cyc == 1) dram[(size_t) ram.adr] = dol[0];
                    dol[0] = dol[1];
                    if (dolN > 0) --dolN;
                }
                return;
            }
        }
    }
    int delay (int off) const { const int n = dlen + 1; int a = dbase + off; return (a % n) & 0xffff; }
};

// One parameter of a ROM effect, as the front panel shows it.
struct FxParam { std::string name; int lo = 0, hi = 127, pos = 0; bool wide = false; std::vector<uint8_t> map; };

struct FxProgram
{
    std::string name;
    double rate = 29761.9;                 // 10 MHz / 16 / 21, or 1.5 times that for the short programs
    int voices = 20;
    std::vector<FxParam> params;
    std::vector<std::string> variationNames;
    std::vector<std::vector<int>> variations;   // values in params order
    std::array<uint64_t, 160> instr {};
    std::array<int32_t, 256> gpr {};
    std::vector<int16_t> table; int tableAddress = 0;
    bool rotary = false;
};

class EffectRom
{
public:
    std::vector<FxProgram> programs;

    // Both halves (upper = even bytes) or the 128 KB interleaved image.
    bool load (const std::vector<uint8_t>& a, const std::vector<uint8_t>& b)
    {
        if (a.size() == 65536 && b.size() == 65536)
        {
            for (int swap = 0; swap < 2; ++swap)
            {
                const auto& hi = swap ? b : a; const auto& lo = swap ? a : b;
                std::vector<uint8_t> r (131072);
                for (size_t i = 0; i < 65536; ++i) { r[2 * i] = hi[i]; r[2 * i + 1] = lo[i]; }
                if (parse (r)) return true;
            }
            return false;
        }
        return a.size() == 131072 && parse (a);
    }

private:
    bool parse (const std::vector<uint8_t>& r)
    {
        static const char sig[] = "ENSONIQ EPS-16 PLUS";
        if (std::search (r.begin(), r.end(), sig, sig + 19) == r.end()) return false;
        const auto u16 = [&] (size_t a) -> int { return a + 1 < r.size() ? r[a] * 256 + r[a + 1] : 0; };
        const auto u24 = [&] (size_t a) -> int32_t { return a + 2 < r.size() ? (int32_t) (((uint32_t) r[a] << 24 | (uint32_t) r[a + 1] << 16 | (uint32_t) r[a + 2] << 8)) >> 8 : 0; };
        // the effect directory: thirteen pointers followed by the "N O   E F F E C T" text
        static const char no[] = "N O   E F F E C T";
        const auto it = std::search (r.begin(), r.end(), no, no + 17);
        if (it == r.end()) return false;
        const size_t dir = (size_t) (it - r.begin()) - 52;
        std::vector<FxProgram> out;
        for (int e = 0; e < 13; ++e)
        {
            const size_t p = dir + (size_t) e * 4;
            const size_t b = (size_t) ((u16 (p) & 0xff) << 16 | u16 (p + 2)) - 0xc00000u;
            if (b + 0x80 > r.size() || u16 (b + 4) != 0x284) return false;
            FxProgram fx;
            for (size_t i = 0; i < 24; ++i) { const char c = (char) r[b + 10 + i]; if (c >= 32 && c < 127) fx.name += c; }
            fx.name = unspace (fx.name);
            // program sections
            size_t q = b + (size_t) u16 (b + 38) + 8; int nInstr = 0;
            while (q + 3 < r.size() && r[q] != 0xff)
            {
                const int t = r[q], n = r[q + 1], st = r[q + 2]; q += 3;
                if (t < 1 || t > 4) return false;
                for (int i = 0; i < n; ++i)
                {
                    if (q + 9 >= r.size() || (t != 4 && st + i > 255) || (t <= 2 && st + i > 159)) return false;
                    if (t == 1 || t == 3) { fx.gpr[(size_t) (st + i)] = u24 (q); q += 3; }
                    if (t == 1 || t == 2)
                    {
                        uint64_t v = 0; for (int k = 0; k < 6; ++k) v = v << 8 | r[q++];
                        fx.instr[(size_t) (st + i)] = v; nInstr = std::max (nInstr, st + i + 1);
                    }
                    if (t == 4) { fx.gpr[r[q]] = u24 (q + 1); q += 4; }
                }
            }
            if (nInstr < 60) { fx.rate = 44642.86; fx.voices = 13; }
            if (const int tb = u16 (b + 40); tb != 0)      // compressor curve and distortion shape, 257 points each
            {
                const size_t a = b + (size_t) tb; const int words = u16 (a) / 2;
                fx.tableAddress = u16 (a + 2);
                for (int i = 0; i < words; ++i) fx.table.push_back ((int16_t) u16 (a + 4 + 2 * (size_t) i));
            }
            // parameters: a list of offsets, each a record up to the next one
            std::vector<size_t> offs;
            for (size_t k = b + 0x74; u16 (k) >= 0x80; k += 2) offs.push_back ((size_t) u16 (k));
            auto sorted = offs; sorted.push_back ((size_t) u16 (b + 0x74 + 2 * offs.size() + 2));
            std::sort (sorted.begin(), sorted.end());
            const size_t v0 = (size_t) u16 (b + 0x2e), varLen = (size_t) u16 (b + 0x30) - v0;
            std::string group;
            for (size_t o : offs)
            {
                FxParam f; const size_t a = b + o;
                const int type = r[a + 1];
                for (size_t c = b + (size_t) u16 (a + 6); c < r.size() && r[c] >= 32 && r[c] < 127; ++c) f.name += (char) r[c];
                f.pos = u16 (a + 4);
                if (type == 0x17) { f.wide = true; f.lo = 0; f.hi = u16 (a + 2); }
                else { f.lo = type == 3 ? (int8_t) r[a + 2] : r[a + 2]; f.hi = r[a + 3]; }
                const size_t end = b + *std::upper_bound (sorted.begin(), sorted.end(), o);
                for (size_t i = a + 8; i < end; ++i) f.map.push_back (r[i]);
                if (f.name == "VAR")
                {
                    const size_t t = b + (size_t) u16 (a + 2); const size_t w = r[t + 4], cnt = r[t + 5];
                    size_t c = b + (size_t) u16 (t + 2);
                    for (size_t i = 0; i < cnt; ++i, c += w) { std::string s ((const char*) &r[c], w); fx.variationNames.push_back (trim (s)); }
                    continue;
                }
                if (type == 0x0e || f.name.empty() || f.name == " ") continue;      // modulation routing: the plugin has its own
                if (f.name[0] == ' ') f.name = group + f.name; else group = f.name.substr (0, f.name.find_last_of (' '));
                if (f.name.size() > 2 && f.name.ends_with (" L")) group = f.name.substr (0, f.name.size() - 2);
                fx.params.push_back (std::move (f));
            }
            for (size_t v = 0; v < 4; ++v)
            {
                std::vector<int> vals;
                const size_t a = b + (size_t) u16 (b + 0x2e + 2 * v);
                for (auto& f : fx.params)
                {
                    int x = f.pos < (int) varLen ? r[a + (size_t) f.pos] : 0;
                    if (f.wide) x = x * 256 + r[a + (size_t) f.pos + 1]; else if (f.lo < 0) x = (int8_t) x;
                    vals.push_back (std::clamp (x, f.lo, f.hi));
                }
                fx.variations.push_back (std::move (vals));
            }
            fx.rotary = fx.name.find ("ROT") != std::string::npos;
            for (auto& f : fx.params) f.name = trim (f.name);
            out.push_back (std::move (fx));
        }
        programs = std::move (out);
        return true;
    }
    static std::string trim (std::string s)
    {
        while (! s.empty() && s.back() == ' ') s.pop_back();
        size_t i = 0; while (i < s.size() && s[i] == ' ') ++i;
        std::string o; for (; i < s.size(); ++i) if (s[i] != ' ' || o.empty() || o.back() != ' ') o += s[i];
        return o;
    }
    static std::string unspace (const std::string& s)      // "H A L L   R E V E R B" -> "HALL REVERB"
    {
        std::string o; int gap = 0;
        const bool spaced = std::count (s.begin(), s.end(), ' ') * 2 >= (int) s.size() - 3;
        if (! spaced) return trim (s);
        for (char c : s) { if (c == ' ') { ++gap; continue; } if (gap > 1 && ! o.empty()) o += ' '; gap = 0; o += c; }
        return o;
    }
};

// Runs one ROM effect and turns front-panel values into chip registers.
class EspEffect
{
public:
    void load (const FxProgram& p)
    {
        prog = &p;
        chip.instr = p.instr; chip.gpr.fill (0);
        chip.clear(); chip.write (245, -1);
        for (int i = 0; i < 256; ++i) if (i < 0xc0 || p.gpr[(size_t) i] != 0) chip.write (i, p.gpr[(size_t) i]);
        chip.write (0x7f, 0x7fffff);                    // effect output level: the OS sets it from the mixer
        for (size_t i = 0; i < p.table.size(); ++i) chip.setDram (p.tableAddress + (int) i, p.table[i]);
        values.assign (p.params.size(), 0);
        rotorNow = 0.0;
        for (size_t i = 0; i < p.params.size(); ++i) values[i] = p.variations[0][i];
        for (size_t i = 0; i < p.params.size(); ++i) apply (i);
    }
    const FxProgram* program() const { return prog; }
    void set (size_t i, int v)
    {
        if (prog == nullptr || i >= values.size()) return;
        v = std::clamp (v, prog->params[i].lo, prog->params[i].hi);
        if (values[i] != v) { values[i] = v; apply (i); }
    }
    int get (size_t i) const { return i < values.size() ? values[i] : 0; }
    void setWide (bool w) { chip.wide = w; }

    void process (const float* in6, float& l, float& r)
    {
        if (prog->rotary && (++tick & 255) == 0) spinRotor();
        chip.process (in6, l, r);
    }
    Esp chip;

private:
    const FxProgram* prog = nullptr;
    std::vector<int> values;
    unsigned tick = 0; double rotorNow = 0.0;

    static int32_t q23 (double x) { return (int32_t) std::clamp (x * 8388608.0, -8388608.0, 8388607.0); }
    int valueOf (const char* n) const
    {
        for (size_t i = 0; i < values.size(); ++i) if (prog->params[i].name.find (n) != std::string::npos) return values[i];
        return 0;
    }
    void pair (int wet, int dry, int v)      // equal power, as the ROM's own defaults are
    {
        const double x = v / 127.0;
        chip.write (wet, q23 (std::sqrt (x))); chip.write (dry, q23 (std::sqrt (1.0 - x)));
    }
    void allpass (const uint8_t* reg, double g) { chip.write (reg[0], q23 (g)); chip.write (reg[1], q23 (-g)); chip.write (reg[2], q23 (1.0 - g * g)); }

    void decay (const std::vector<uint8_t>& m)
    {
        const double v = valueOf ("DECAY TIME") / 127.0, lf = valueOf ("LOW FREQ") / 128.0;
        const double hi = (m[3] * 256 + m[4]) / 32768.0, lo = (m[5] * 256 + m[6]) / 32768.0;
        const double g = lo + (hi - lo) * v;
        chip.write (m[1], q23 (g));
        // the low band is this much more (or less) than the whole: never past the limit the ROM gives
        if (m[2] != 0) chip.write (m[2], q23 (lf >= 0 ? (hi - g) * lf : g * lf));
        allpass (&m[7], std::clamp (g + 0.15, 0.25, 0.5));
    }
    void apply (size_t i)
    {
        const auto& p = prog->params[i]; const int v = values[i];
        if (prog->rotary && p.name.find ("ROTOR") != std::string::npos) return;
        const auto& m = p.map; size_t k = 0;
        const auto at = [&] (size_t j) -> int { return j < m.size() ? m[j] : 0; };
        const auto w16 = [&] (size_t j) { return at (j) * 256 + at (j + 1); };
        const auto delaySet = [&] (int reg, int base, double n) { chip.write (reg, (int32_t) ((uint32_t) ((base + std::max (1, (int) std::lround (n))) & 0xffff) << 16) >> 8); };
        while (k < m.size() && m[k] != 0 && m[k] != 0xff)
        {
            const int h = m[k], reg = at (k + 1);
            switch (h)
            {
                case 0x01:
                    if (p.name.find ("LOW FREQ") != std::string::npos)      // room: its own low band, kept inside the limit
                    {
                        const double g = 0.096 + 0.888 * valueOf ("DECAY TIME") / 127.0;
                        chip.write (reg, q23 (v >= 0 ? (0.984 - g) * v / 128.0 : g * v / 128.0));
                    }
                    else chip.write (reg, v * 65536);
                    k += 2; break;
                case 0x10: case 0x19: chip.write (reg, v * 65536); k += 2; break;
                case 0x16: chip.write (reg, q23 (v / 127.0)); k += 2; break;
                case 0x02: case 0x0e: case 0x0f: case 0x17: pair (reg, at (k + 2), v); return;
                case 0x03: case 0x05:
                    if (m.size() > 9) decay (m);
                    if (h == 0x03) for (size_t j = 0; j < values.size(); ++j) if (prog->params[j].map[0] == 0x01 && prog->params[j].name.find ("LOW FREQ") != std::string::npos) apply (j);
                    return;
                case 0x06:
                    if (m.size() > k + 3) allpass (&m[k + 1], v / 128.0 * (m.size() > k + 6 && m[k + 4] != 0 ? 0.75 : 1.0) * 0.98);
                    if (m.size() > k + 6 && m[k + 4] != 0) allpass (&m[k + 4], v / 128.0 * 0.6071);
                    return;
                case 0x0a: chip.write (reg, v * 65536); if (at (k + 2) != 0 || p.map.size() > k + 3) chip.write (at (k + 2), std::min (8388607, (128 - v) * 65536)); return;
                case 0x0b: chip.write (reg, (int32_t) (2049.0 * rateHz (v))); k += 2; break;
                case 0x0c: chip.write (reg, v * w16 (k + 2)); k += 4; break;
                case 0x0d: chip.write (reg, (int32_t) (w16 (k + 2) * rateHz (v))); k += 4; break;
                case 0x07: delaySet (reg, w16 (k + 2), v * 29.7619); k += 4; break;
                case 0x18: delaySet (reg, w16 (k + 2), v * 44.6429); k += 4; break;
                case 0x15: delaySet (reg, w16 (k + 4), v * w16 (k + 2) / 128.0); k += 6; if (at (k) == 0x09) { flangeWidth(); return; } break;
                case 0x14: flangeWidth(); return;
                case 0x09:
                    if (at (k + 2) == 0x60) chip.write (6, -v * 65536);                       // delay line feedback
                    else if (p.name.find (" Q") != std::string::npos && v > 0) chip.write (0, (32767 / v) << 8);
                    return;
                default: return;
            }
        }
    }
    void flangeWidth()
    {
        const double c = valueOf ("FLANGE CENTER") * 508.0 / 128.0, w = c * valueOf ("FLANGE WIDTH") / 128.0;
        chip.write (0x8d, (int32_t) w << 8); chip.write (0x8e, (int32_t) w << 8);
    }
    void spinRotor()           // the ROM's rotor routine: speed drives rate, depth and crossover together
    {
        const double target = valueOf ("FAST-SLOW") > 0 || fast ? valueOf ("ROTOR FAST") : valueOf ("ROTOR SLOW");
        const double step = (0xa0 - valueOf ("INERTIA")) / 256.0 * 0.72;
        rotorNow += std::clamp (target - rotorNow, -step, step);
        const int d4 = (int) (rotorNow * 256.0);
        chip.write (0x6c, ((d4 * 0x3cf0 * 2) >> 16) + 0x310);
        chip.write (0x6a, ((0x0ccc * d4) >> 7) + 0x599998);
        chip.write (0x69, ((-0x0ccc * d4) >> 7) + 0x26665d);
        chip.write (0x03, ((-0x0666 * d4) >> 7) + 0x399999);
        chip.write (0x96, ((-0x0010 * d4) >> 7) + 0x1900);
    }
public:
    bool fast = false;         // rotor switch (mod wheel past half)
};
}
