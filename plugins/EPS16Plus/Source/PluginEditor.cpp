#include "PluginEditor.h"
#include "EditTable.h"
#include "Layout.h"
#include "Eps16Assets.h"
#include <juce_dsp/juce_dsp.h>

using namespace juce;
namespace
{
const Colour kGreen (0xff86ff3a), kDim (0xff3f8a22), kFaint (0xff1d4313), kInk (0xff040a04), kAmber (0xffffb03a), kRed (0xffff4a3c), kVfd (0xffb6ff4a);
using R = juce::Rectangle<float>;
}

struct Art
{
    Image face, hit; std::array<Image, 62> key; std::array<Point<int>, 62> keyAt; Typeface::Ptr bold, semi, term;
    Art()
    {
        const auto img = [] (const char* d, int n) { return ImageFileFormat::loadFrom (d, (size_t) n); };
        face = img (Eps16Assets::face_jpg, Eps16Assets::face_jpgSize); hit = img (Eps16Assets::hit_png, Eps16Assets::hit_pngSize).convertedToFormat (Image::RGB);
        bold = Typeface::createSystemTypefaceFor (Eps16Assets::ChakraPetchBold_ttf, Eps16Assets::ChakraPetchBold_ttfSize); semi = Typeface::createSystemTypefaceFor (Eps16Assets::ChakraPetchSemiBold_ttf, Eps16Assets::ChakraPetchSemiBold_ttfSize); term = Typeface::createSystemTypefaceFor (Eps16Assets::VT323Regular_ttf, Eps16Assets::VT323Regular_ttfSize);
        const auto own = img (Eps16Assets::owner_png, Eps16Assets::owner_pngSize).convertedToFormat (Image::RGB); const Image st[3] { img (Eps16Assets::keys1_jpg, Eps16Assets::keys1_jpgSize).convertedToFormat (Image::RGB), img (Eps16Assets::keys2_jpg, Eps16Assets::keys2_jpgSize).convertedToFormat (Image::RGB), img (Eps16Assets::keys3_jpg, Eps16Assets::keys3_jpgSize).convertedToFormat (Image::RGB) };
        std::array<juce::Rectangle<int>, 62> box; std::array<int, 62> from {}; const Image::BitmapData o (own, Image::BitmapData::readOnly);
        const auto who = [&] (int c, int x, int y) { const auto* p = (const PixelRGB*) o.getPixelPointer (x, y); return c == 0 ? p->getRed() : c == 1 ? p->getGreen() : p->getBlue(); };
        for (int c = 0; c < 3; ++c) for (int y = 0; y < own.getHeight(); ++y) for (int x = 0; x < own.getWidth(); ++x) if (const int k = who (c, x, y); k > 0 && k < 62) { const juce::Rectangle<int> r (x, y, 1, 1); box[(size_t) k] = box[(size_t) k].isEmpty() ? r : box[(size_t) k].getUnion (r); from[(size_t) k] = c; }
        for (size_t k = 1; k < 62; ++k)
        {
            if (box[k].isEmpty()) continue; key[k] = Image (Image::ARGB, box[k].getWidth(), box[k].getHeight(), true); keyAt[k] = box[k].getPosition(); const Image::BitmapData s (st[from[k]], Image::BitmapData::readOnly); Image::BitmapData d (key[k], Image::BitmapData::writeOnly);
            for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x) if (who (from[k], x + keyAt[k].x, y + keyAt[k].y) == (int) k) { const auto* p = (const PixelRGB*) s.getPixelPointer (x + keyAt[k].x, y + keyAt[k].y); ((PixelARGB*) d.getPixelPointer (x, y))->setARGB (255, p->getRed(), p->getGreen(), p->getBlue()); }
        }
    }
    Font f (float size, int w = 1) const { return Font (FontOptions (w == 2 ? bold : w == 1 ? semi : term).withHeight (size)); }
};

// ---- a green screen drawn with whatever is on it registering its own mouse zones ----
class Phosphor : public Component
{
public:
    Phosphor (EpsEditor& ed) : e (ed), p (ed.proc), a (*ed.art) {}
protected:
    struct Zone { R r; std::function<void (const MouseEvent&)> down, drag; std::function<void (float)> wheel; std::function<void()> twice; };
    void zone (R r, std::function<void (const MouseEvent&)> d, std::function<void (const MouseEvent&)> dr = {}, std::function<void (float)> w = {}, std::function<void()> t = {}) { zones.push_back ({ r, std::move (d), std::move (dr), std::move (w), std::move (t) }); }
    void text (Graphics& g, const String& s, R r, float size = 11, Colour c = kGreen, Justification j = Justification::centredLeft, int w = 1) { g.setFont (a.f (size, w)); g.setColour (c); g.drawText (s, r, j, false); }
    void button (Graphics& g, const String& s, R r, bool on, std::function<void()> f, Colour c = kGreen) { g.setColour (on ? c.withAlpha (0.85f) : kFaint.withAlpha (0.55f)); g.fillRoundedRectangle (r, 2); g.setColour (c.withAlpha (on ? 1.0f : 0.45f)); g.drawRoundedRectangle (r.reduced (0.4f), 2, 0.8f); text (g, s, r, jmin (11.0f, r.getHeight() - 2), on ? Colours::black : c, Justification::centred, 2); zone (r, [f] (auto&) { f(); }); }
    void frame (Graphics& g, R r, const String& title) { g.setColour (kFaint); g.drawRect (r, 0.8f); if (title.isNotEmpty()) { g.setColour (kFaint.withAlpha (0.5f)); g.fillRect (r.withHeight (12)); text (g, title, r.withHeight (12).withTrimmedLeft (4), 10, kGreen, Justification::centredLeft, 2); } }
    void mouseDown (const MouseEvent& m) override { active = -1; for (int i = (int) zones.size(); --i >= 0;) if (zones[(size_t) i].r.contains (m.position)) { active = i; hold = zones[(size_t) i]; if (hold.down) hold.down (m); break; } repaint(); }
    void mouseDrag (const MouseEvent& m) override { if (active >= 0 && hold.drag) { hold.drag (m); repaint(); } }
    void mouseUp (const MouseEvent&) override { active = -1; }
    void mouseDoubleClick (const MouseEvent& m) override { for (size_t i = zones.size(); i-- > 0;) if (zones[i].r.contains (m.position)) { if (zones[i].twice) { auto f = zones[i].twice; f(); } break; } repaint(); }
    void mouseWheelMove (const MouseEvent& m, const MouseWheelDetails& w) override { const float d = w.isReversed ? -w.deltaY : w.deltaY; for (size_t i = zones.size(); i-- > 0;) if (zones[i].r.contains (m.position) && zones[i].wheel) { auto f = zones[i].wheel; f (d); repaint(); return; } }
    EpsEditor& e; EpsProcessor& p; Art& a; std::vector<Zone> zones; Zone hold; int active = -1; float acc = 0; int startValue = 0; float startF = 0;
    int notch (float d) { acc += d * 4; const int n = (int) acc; acc -= (float) n; return n; }
};

// ---- the main screen ----
class Screen final : public Phosphor
{
public:
    using Phosphor::Phosphor;
    void tick() { ++frames; if ((e.page == EpsEditor::perform && (frames % 2 == 0 || p.engine.voicesNow > 0)) || (e.page == EpsEditor::tracks && frames % 2 == 0) || frames % 4 == 0) { if (e.page == EpsEditor::perform) analyse(); repaint(); } }
    void analyse()
    {
        const int n = 2048, at = p.engine.scopePos; std::array<float, 4096> d {}; for (int i = 0; i < n; ++i) d[(size_t) i] = p.engine.scope[(size_t) ((at - n + i) & 8191)]; win.multiplyWithWindowingTable (d.data(), n); fft.performFrequencyOnlyForwardTransform (d.data(), true);
        auto& h = hist[(size_t) (head = (head + 1) % kLines)]; const double fs = p.engine.hostRate();
        for (int x = 0; x < kBins; ++x) { const double f0 = 35 * std::pow (500.0, x / (double) kBins), f1 = 35 * std::pow (500.0, (x + 1) / (double) kBins); const int b0 = jlimit (1, n / 2 - 1, (int) (f0 * n / fs)), b1 = jlimit (b0, n / 2 - 1, (int) (f1 * n / fs)); float m = 0; for (int b = b0; b <= b1; ++b) m = jmax (m, d[(size_t) b]); const float v = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (m / 512.0f, -90.0f) + 0.0045f * (float) f0 / 3.0f + 66) / 66); h[(size_t) x] = jmax (v, last[(size_t) x] * 0.80f); last[(size_t) x] = h[(size_t) x]; }
    }
    void paint (Graphics& g) override
    {
        zones.clear(); g.fillAll (kInk); const float w = (float) getWidth(), h = (float) getHeight();
        static const char* const title[] { "Performance View", "Edit Wavesample", "Effects", "Tracks & Song", "Utilities" }; text (g, title[e.page], { 7, 1, 150, 17 }, 14, kGreen, Justification::centredLeft, 2);
        static const char* const tab[] { "PERFORM", "EDIT", "EFFECTS", "TRACKS", "UTILITY" }; for (int i = 0; i < 5; ++i) button (g, tab[i], { w - 292 + (float) i * 58, 3, 55, 13 }, e.page == i, [this, i] { e.showPage (i); });
        g.setColour (kDim.withAlpha (0.5f)); g.fillRect (0.0f, 18.5f, w, 0.7f); const R r (3, 21, w - 6, h - 24);
        if (e.page == EpsEditor::perform) perform (g, r); else if (e.page == EpsEditor::editing) edit (g, r); else if (e.page == EpsEditor::effects) effects (g, r); else if (e.page == EpsEditor::tracks) mixer (g, r); else utility (g, r);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.035f), 0, 0, Colours::transparentWhite, w * 0.6f, h * 0.7f, false)); g.fillRect (getLocalBounds());
    }
private:
    static constexpr int kLines = 20, kBins = 110; std::array<std::array<float, kBins>, kLines> hist {}; std::array<float, kBins> last {}; int head = 0, frames = 0, bar = 0; dsp::FFT fft { 11 }; dsp::WindowingFunction<float> win { 2048, dsp::WindowingFunction<float>::hann, false };
    bool painting = false, paintOn = false; int waveDrag = 0;

    void waveform (Graphics& g, R r, const eps::WaveSample& w, bool marks)
    {
        if (w.wave == nullptr) return; const auto& s = w.wave->pcm; const int n = (int) s.size(), px = jmax (1, (int) (r.getWidth() * 2)); g.setColour (kFaint); g.fillRect (r.getX(), r.getCentreY(), r.getWidth(), 0.6f); RectangleList<float> bars; bars.ensureStorageAllocated (px);
        for (int x = 0; x < px; ++x) { const int a0 = (int) ((int64) x * n / px), a1 = jmax (a0 + 1, (int) ((int64) (x + 1) * n / px)), st = jmax (1, (a1 - a0) / 48); int lo = 0, hi = 0; for (int i = a0; i < a1 && i < n; i += st) { lo = jmin (lo, (int) s[(size_t) i]); hi = jmax (hi, (int) s[(size_t) i]); } const float k = r.getHeight() / 65536.0f; bars.addWithoutMerging ({ r.getX() + (float) x * 0.5f, r.getCentreY() - (float) hi * k, 0.5f, jmax (0.6f, (float) (hi - lo) * k) }); }
        g.setColour (kGreen.withAlpha (0.9f)); g.fillRectList (bars); const auto X = [&] (double pos) { return r.getX() + (float) (pos / jmax (1, n)) * r.getWidth(); };
        g.setColour (kInk.withAlpha (0.65f)); g.fillRect (R::leftTopRightBottom (r.getX(), r.getY(), X (w.start), r.getBottom())); g.fillRect (R::leftTopRightBottom (X (w.end), r.getY(), r.getRight(), r.getBottom()));
        if (w.loop >= eps::loopFwd) { g.setColour (kAmber.withAlpha (0.13f)); g.fillRect (R::leftTopRightBottom (X (w.loopStart), r.getY(), X (w.loopEnd), r.getBottom())); g.setColour (kAmber); g.fillRect (X (w.loopStart), r.getY(), 0.9f, r.getHeight()); g.fillRect (X (w.loopEnd) - 0.9f, r.getY(), 0.9f, r.getHeight()); }
        if (marks) { g.setColour (kGreen); g.fillRect (X (w.start), r.getY(), 0.9f, r.getHeight()); g.fillRect (X (w.end) - 0.9f, r.getY(), 0.9f, r.getHeight()); }
        if (p.engine.playWs == p.waveIndex (p.track() - 1) && p.engine.playPos >= 0) { g.setColour (Colours::white); g.fillRect (X (p.engine.playPos), r.getY(), 0.8f, r.getHeight()); }
    }
    void perform (Graphics& g, R r)
    {
        const float mid = r.getX() + r.getWidth() * 0.485f, my = r.getY() + r.getHeight() * 0.49f; const R sp = R::leftTopRightBottom (r.getX(), r.getY(), mid - 2, my - 2), wv = R::leftTopRightBottom (mid + 2, r.getY(), r.getRight(), my - 2), sc = R::leftTopRightBottom (r.getX(), my + 2, mid - 2, r.getBottom()), sq = R::leftTopRightBottom (mid + 2, my + 2, r.getRight(), r.getBottom());
        // spectrum over time, newest in front
        frame (g, sp, "Spectral Analysis"); { Graphics::ScopedSaveState s (g); const R in = sp.withTrimmedTop (13).reduced (4, 2).withTrimmedBottom (9); g.reduceClipRegion (in.toNearestInt()); const float dx = 1.75f, dy = 1.75f, pw = in.getWidth() - dx * kLines, ph = in.getHeight() - dy * kLines;
          for (int k = kLines - 1; k >= 0; --k) { const auto& h = hist[(size_t) ((head - k + kLines) % kLines)]; const float x0 = in.getX() + dx * (float) k, y0 = in.getBottom() - dy * (float) k; Path l; l.preallocateSpace (kBins * 3 + 12); l.startNewSubPath (x0, y0); for (int i = 0; i < kBins; ++i) l.lineTo (x0 + pw * (float) i / (kBins - 1), y0 - h[(size_t) i] * ph); l.lineTo (x0 + pw, y0); l.closeSubPath(); const float t = 1 - (float) k / kLines;
            g.setGradientFill (ColourGradient (kGreen.withAlpha (0.10f + 0.35f * t), 0, y0 - ph * 0.8f, Colour (0xff061204).withAlpha (0.92f), 0, y0, false)); g.fillPath (l); g.setColour (kGreen.withAlpha (0.18f + 0.75f * t * t)); g.strokePath (l, PathStrokeType (k == 0 ? 1.0f : 0.55f)); } }
        static const char* const fr[] { "50", "200", "1k", "5k", "15k" }; static const float fv[] { 50, 200, 1000, 5000, 15000 }; for (int i = 0; i < 5; ++i) text (g, fr[i], { sp.getX() + 4 + (sp.getWidth() - 43) * std::log (fv[i] / 35.0f) / std::log (500.0f) - 12, sp.getBottom() - 10, 24, 9 }, 8, kDim, Justification::centred);
        // the selected sound's wavesamples
        const int t = p.track() - 1; const auto in = p.instrument (t); const int sel = p.waveIndex (t); frame (g, wv, in != nullptr ? "Track " + String (t + 1) + "  " + String (in->name) : String());
        if (in != nullptr && ! in->ws.empty())
        {
            const int n = (int) in->ws.size(), first = jlimit (0, jmax (0, n - 2), sel); const float hh = (wv.getHeight() - 13) / 2; for (int k = 0; k < 2 && first + k < n; ++k) { const R b (wv.getX() + 3, wv.getY() + 13 + hh * (float) k, wv.getWidth() - 6, hh - 2); const auto& w = in->ws[(size_t) (first + k)]; waveform (g, b, w, false); g.setColour (kInk.withAlpha (0.8f)); g.fillRect (b.withHeight (10).withWidth (13.0f + 4.9f * (float) (w.name.size() + 9))); text (g, String (first + k + 1) + "  " + String (w.name) + "  " + edittable::noteName (w.keyLo) + "-" + edittable::noteName (w.keyHi), b.withHeight (10), 8.5f, first + k == sel ? kGreen : kDim); zone (b, [this, t, i = first + k] (auto&) { p.selectWave (t, i); }, {}, [this, t, sel] (float d) { p.selectWave (t, sel - notch (d)); }, [this] { e.showPage (EpsEditor::editing, 7); }); }
            button (g, "<", { wv.getRight() - 58, wv.getY() + 1, 12, 10 }, false, [this, t, sel] { p.selectWave (t, sel - 1); }); button (g, ">", { wv.getRight() - 14, wv.getY() + 1, 12, 10 }, false, [this, t, sel] { p.selectWave (t, sel + 1); }); text (g, String (sel + 1) + "/" + String (n), { wv.getRight() - 46, wv.getY(), 32, 12 }, 9, kGreen, Justification::centred);
        }
        // output wave and the keys of the sound
        const float kh = 30; frame (g, sc, "Output"); { const R b = sc.withTrimmedTop (13).withTrimmedBottom (kh + 4).reduced (4, 1); g.setColour (kFaint); for (int i = 1; i < 8; ++i) g.fillRect (b.getX() + b.getWidth() * (float) i / 8, b.getY(), 0.4f, b.getHeight()); g.fillRect (b.getX(), b.getCentreY(), b.getWidth(), 0.5f);
            const int len = 1400, end = p.engine.scopePos; int start = end - len; for (int i = 0; i < 700; ++i) if (p.engine.scope[(size_t) ((end - len - i - 1) & 8191)] < 0 && p.engine.scope[(size_t) ((end - len - i) & 8191)] >= 0) { start = end - len - i; break; }
            Path l; l.preallocateSpace (1500); const int px = (int) b.getWidth(); for (int x = 0; x < px * 2; ++x) { const float v = p.engine.scope[(size_t) ((start + x * len / (px * 2)) & 8191)], X = b.getX() + (float) x * 0.5f, Y = b.getCentreY() - jlimit (-1.0f, 1.0f, v * 1.1f) * b.getHeight() * 0.5f; if (x == 0) l.startNewSubPath (X, Y); else l.lineTo (X, Y); } g.setColour (kGreen.withAlpha (0.22f)); g.strokePath (l, PathStrokeType (2.6f)); g.setColour (kGreen); g.strokePath (l, PathStrokeType (0.9f));
            const auto tm = p.engine.running ? "RUNNING" : "READY"; text (g, String (tm) + "   VOICES " + String (p.engine.voicesNow) + "   " + String (p.engine.rateNow / 1000, 1) + " kHz", sc.withHeight (12).withTrimmedRight (4), 9, kDim, Justification::centredRight); }
        { const R b (sc.getX() + 4, sc.getBottom() - kh - 2, sc.getWidth() - 8, kh); const int lo = 24, hi = 108; int whites = 0; for (int n = lo; n <= hi; ++n) if (! MidiMessage::isMidiNoteBlack (n)) ++whites; const float kw = b.getWidth() / (float) whites; const auto* w = edittable::wave (p); const auto down = [&] (int n) { return (p.engine.keysDown[(size_t) (n >> 5)] >> (n & 31) & 1) != 0; };
            for (int pass = 0; pass < 2; ++pass) { int k = 0; for (int n = lo; n <= hi; ++n) { const bool bl = MidiMessage::isMidiNoteBlack (n); const R q = bl ? R (b.getX() + (float) k * kw - kw * 0.32f, b.getY(), kw * 0.64f, kh * 0.6f) : R (b.getX() + (float) k * kw, b.getY(), kw - 0.4f, kh); if (bl == (pass == 1)) { const bool z = w != nullptr && n >= w->keyLo && n <= w->keyHi; g.setColour (down (n) ? kGreen : bl ? (z ? Colour (0xff16300f) : Colour (0xff0a0d0a)) : z ? Colour (0xffc3dcb4) : Colour (0xffd9dcd6)); g.fillRect (q); if (w != nullptr && n == w->root) { g.setColour (kAmber); g.fillEllipse (q.withTop (q.getBottom() - q.getWidth()).reduced (q.getWidth() * 0.22f)); } zone (q, [this, n, t] (auto&) { p.engine.uiNote (t, n, 100); Timer::callAfterDelay (220, [sp = Component::SafePointer<Screen> (this), n, t] { if (sp != nullptr) sp->p.engine.uiNote (t, n, 0); }); }); } if (! bl) ++k; } } }
        steps (g, sq);
    }
    void steps (Graphics& g, R r)
    {
        const int si = (int) p.raw ("sequence") - 1, t = p.track() - 1, sixteenth = eps::kPpq / 4; const auto bank = p.bank(); const auto& q = bank->seq[(size_t) si]; const auto in = p.instrument (t); bar = jlimit (0, q.bars - 1, bar); const bool here = p.engine.running && p.engine.currentSeq == si; const int now = here ? (int) (p.engine.tickPos / sixteenth) : -1; if (now >= 0 && ! isMouseButtonDown()) bar = jlimit (0, q.bars - 1, now / 16);
        frame (g, r, "Seq " + String (si + 1) + "  " + String (q.name)); float x = r.getRight() - 14; const auto b = [&] (const String& s, float w, bool on, std::function<void()> f) { x -= w; button (g, s, { x, r.getY() + 1, w - 1.5f, 10 }, on, std::move (f)); }; x += 12;
        b ("+", 12, false, [this, si] { p.editBank ([si] (auto& k) { auto& s = k.seq[(size_t) si]; if (s.bars >= 16) return false; ++s.bars; return true; }); }); b ("-", 12, false, [this, si] { p.editBank ([si] (auto& k) { auto& s = k.seq[(size_t) si]; if (s.bars <= 1) return false; --s.bars; std::erase_if (s.events, [&] (auto& ev) { return ev.tick >= s.length(); }); return true; }); });
        x -= 48; text (g, "BAR " + String (bar + 1) + "/" + String (q.bars), { x, r.getY(), 48, 12 }, 9, kGreen, Justification::centred); b (">", 12, false, [this] { ++bar; }); b ("<", 12, false, [this] { bar = jmax (0, bar - 1); });
        const float lab = 46, cw = (r.getWidth() - lab - 4) / 16, ch = (r.getHeight() - 15) / 8; if (in == nullptr) return;
        for (int row = 0; row < 8; ++row)
        {
            const int note = in->rowNotes[(size_t) row]; const float y = r.getY() + 13 + (float) row * ch; const R nm (r.getX() + 2, y, lab - 3, ch - 1); text (g, in->rowNames[(size_t) row].empty() ? edittable::noteName (note) : String (in->rowNames[(size_t) row]), nm, 8.6f, kGreen);
            zone (nm, [this, t, note] (auto&) { startValue = note; p.engine.uiNote (t, note, 105); Timer::callAfterDelay (200, [sp = Component::SafePointer<Screen> (this), t, note] { if (sp != nullptr) sp->p.engine.uiNote (t, note, 0); }); }, [this, t, row] (const MouseEvent& m) { p.edit (t, [&] (eps::Instrument& i) { const int n = jlimit (0, 127, startValue - m.getDistanceFromDragStartY() / 5); if (i.rowNotes[(size_t) row] == n) return false; i.rowNotes[(size_t) row] = n; i.rowNames[(size_t) row].clear(); return true; }, "row"); });
            for (int c = 0; c < 16; ++c)
            {
                const int tick = (bar * 16 + c) * sixteenth; int vel = 0; for (auto& ev : q.events) if (ev.track == t && ev.note == note && ev.tick >= tick && ev.tick < tick + sixteenth) vel = ev.vel;
                const R k (r.getX() + lab + (float) c * cw, y, cw - 1.2f, ch - 1.2f); g.setColour (vel > 0 ? kGreen.withAlpha (0.35f + 0.65f * (float) vel / 127) : c / 4 % 2 == 0 ? kFaint.withAlpha (0.55f) : kFaint.withAlpha (0.28f)); g.fillRect (k); if (now == bar * 16 + c) { g.setColour (Colours::white.withAlpha (vel > 0 ? 0.55f : 0.16f)); g.fillRect (k); }
            }
        }
        zone ({ r.getX() + lab, r.getY() + 13, cw * 16, ch * 8 }, [this, r, lab, cw, ch, t, si, sixteenth] (const MouseEvent& m) { painting = false; paintStep (m, r, lab, cw, ch, t, si, sixteenth); }, [this, r, lab, cw, ch, t, si, sixteenth] (const MouseEvent& m) { paintStep (m, r, lab, cw, ch, t, si, sixteenth); });
    }
    void paintStep (const MouseEvent& m, R r, float lab, float cw, float ch, int t, int si, int sx)
    {
        const int c = (int) ((m.position.x - r.getX() - lab) / cw), row = (int) ((m.position.y - r.getY() - 13) / ch); const auto in = p.instrument (t); if (c < 0 || c > 15 || row < 0 || row > 7 || in == nullptr) return; const int note = in->rowNotes[(size_t) row], tick = (bar * 16 + c) * sx;
        const auto hits = [&] (const eps::SeqEvent& ev) { return ev.track == t && ev.note == note && ev.tick >= tick && ev.tick < tick + sx; }; const auto& evs = p.bank()->seq[(size_t) si].events; const bool has = std::any_of (evs.begin(), evs.end(), hits); if (! painting) { painting = true; paintOn = ! has; } if (paintOn == has) return;
        const int vel = m.mods.isShiftDown() ? 60 : m.mods.isRightButtonDown() ? 60 : 104; if (paintOn && ! p.engine.running) { p.engine.uiNote (t, note, vel); Timer::callAfterDelay (160, [sp = Component::SafePointer<Screen> (this), t, note] { if (sp != nullptr) sp->p.engine.uiNote (t, note, 0); }); }
        p.editBank ([&] (eps::SeqBank& b) { auto& q = b.seq[(size_t) si]; if (paintOn) { q.events.push_back ({ tick, sx - 4, (uint8_t) t, (uint8_t) note, (uint8_t) vel }); q.sort(); } else std::erase_if (q.events, hits); return true; }, "steps");
    }
    void edit (Graphics& g, R r)
    {
        const auto& pg = edittable::pages(); for (int i = 0; i < 10; ++i) button (g, pg[(size_t) i].name, { r.getX() + (float) i * r.getWidth() / 10, r.getY(), r.getWidth() / 10 - 2, 13 }, e.editPage == i, [this, i] { e.showPage (EpsEditor::editing, i); });
        const int t = p.track() - 1, sel = p.waveIndex (t); const auto in = p.instrument (t); const auto* w = edittable::wave (p); if (w == nullptr) { text (g, "NO WAVESAMPLES - SAMPLE SOMETHING OR LOAD A SOUND", r, 12, kGreen, Justification::centred); return; }
        const float top = r.getY() + 17; button (g, "<", { r.getX(), top, 14, 12 }, false, [this, t, sel] { p.selectWave (t, sel - 1); }); button (g, ">", { r.getX() + 16, top, 14, 12 }, false, [this, t, sel] { p.selectWave (t, sel + 1); });
        text (g, "WS " + String (sel + 1) + "/" + String ((int) in->ws.size()) + "  LAYER " + String (w->layer + 1) + "  " + String (w->name) + "   " + String ((int) w->wave->pcm.size()) + " SAMPLES  " + String (w->wave->rate / 1000, 1) + " kHz", { r.getX() + 36, top, 330, 12 }, 10);
        button (g, "COPY TO ALL", { r.getRight() - 78, top, 78, 12 }, false, [this, t, sel] { const int pgi = e.editPage; p.edit (t, [&] (eps::Instrument& i) { const auto s = i.ws[(size_t) sel]; for (auto& x : i.ws) { if (pgi < 3) x.env[(size_t) pgi] = s.env[(size_t) pgi]; if (pgi == 3) { x.pitchEnv = s.pitchEnv; x.pitchLfo = s.pitchLfo; x.pitchSrc = s.pitchSrc; x.pitchAmt = s.pitchAmt; x.pitchRandom = s.pitchRandom; } if (pgi == 4) { x.filter = s.filter; x.fc1 = s.fc1; x.fc2 = s.fc2; x.fc1Env = s.fc1Env; x.fc2Env = s.fc2Env; x.fc1Kbd = s.fc1Kbd; x.fc2Kbd = s.fc2Kbd; x.fcSrc = s.fcSrc; x.fcAmt = s.fcAmt; x.reso = s.reso; x.drive = s.drive; } if (pgi == 5) { x.volume = s.volume; x.ampSrc = s.ampSrc; x.ampAmt = s.ampAmt; } if (pgi == 6) { x.lfoWave = s.lfoWave; x.lfoRate = s.lfoRate; x.lfoDepth = s.lfoDepth; x.lfoDelay = s.lfoDelay; x.lfoSrc = s.lfoSrc; } } return pgi < 7; }); p.say ("COPIED TO ALL WAVESAMPLES"); });
        const auto& f = pg[(size_t) e.editPage].fields; const int n = (int) f.size(); const bool two = n > 11; const float y0 = top + 16, rh = jmin (18.0f, (r.getBottom() - y0) / (float) (two ? (n + 1) / 2 : n)), lw = two ? 304.0f : 230.0f;
        for (int i = 0; i < n; ++i)
        {
            const int per = two ? (n + 1) / 2 : n; const R b (r.getX() + (float) (i / per) * lw / 2, y0 + (float) (i % per) * rh, (two ? lw / 2 : lw) - 3, rh - 1.5f); const int v = f[(size_t) i].get (p); g.setColour (i == e.field ? kFaint : kFaint.withAlpha (0.35f)); g.fillRect (b); if (f[(size_t) i].hi < 1000) { const auto& q = f[(size_t) i]; const float z = q.lo < 0 ? (float) -q.lo / (float) (q.hi - q.lo) : 0, x = (float) (v - q.lo) / (float) jmax (1, q.hi - q.lo); g.setColour (kGreen.withAlpha (0.20f)); g.fillRect (R::leftTopRightBottom (b.getX() + b.getWidth() * jmin (x, z), b.getY(), b.getX() + b.getWidth() * jmax (x, z), b.getBottom())); }
            text (g, f[(size_t) i].name, b.withTrimmedLeft (4), two ? 9.2f : 10.5f); text (g, f[(size_t) i].text (v), b.withTrimmedRight (4), two ? 10.0f : 11.0f, i == e.field ? Colours::white : kGreen, Justification::centredRight, 2);
            zone (b, [this, i, v] (auto&) { e.field = i; startValue = v; }, [this, i] (const MouseEvent& m) { const auto& q = edittable::pages()[(size_t) e.editPage].fields[(size_t) i]; const double k = q.hi > 1000 ? (m.mods.isShiftDown() ? 1.0 : 90.0) : jmax (0.12, (q.hi - q.lo) / (m.mods.isShiftDown() ? 900.0 : 170.0)); edittable::apply (p, q, startValue + roundToInt ((m.getDistanceFromDragStartX() - m.getDistanceFromDragStartY()) * k)); }, [this, i] (float d) { if (const int s = notch (d); s != 0) { const auto& q = edittable::pages()[(size_t) e.editPage].fields[(size_t) i]; edittable::apply (p, q, q.get (p) + s * (q.hi > 1000 ? 16 : 1)); } });
        }
        const R gr = R::leftTopRightBottom (r.getX() + lw + 4, y0, r.getRight(), r.getBottom()); graph (g, gr, *w, t, sel);
    }
    void graph (Graphics& g, R r, const eps::WaveSample& w, int t, int sel)
    {
        const int pg = e.editPage; frame (g, r, pg < 3 ? "Envelope - drag the points" : pg == 4 ? "Filter response" : pg == 6 ? "LFO" : "Wave - drag start, end and loop"); const R b = r.withTrimmedTop (16).reduced (7, 4);
        if (pg < 3)
        {
            const R c = b.withTrimmedBottom (50); const auto& v = w.env[(size_t) pg]; float x = c.getX(); const auto tw = [&] (int k) { return 4 + (c.getWidth() - 40) / 5 * (float) v.time[(size_t) k] / 99; }; const auto Y = [&] (int l) { return c.getBottom() - c.getHeight() * (float) l / 127; };
            for (int soft = 1; soft >= 0; --soft) { const auto& l = soft ? v.soft : v.hard; Path q; x = c.getX(); q.startNewSubPath (x, Y (l[0])); for (int k = 0; k < 4; ++k) q.lineTo (x += tw (k), Y (l[(size_t) k + 1])); q.lineTo (x += 18, Y (l[4])); const float xr = x; q.lineTo (xr + tw (4), c.getBottom()); g.setColour (soft ? kDim : kGreen); g.strokePath (q, PathStrokeType (soft ? 0.8f : 1.5f));
                if (! soft) { x = c.getX(); for (int k = 0; k < 5; ++k) { if (k > 0) x += tw (k - 1); const Point<float> pt (x, Y (l[(size_t) k])); g.setColour (Colours::white); g.fillEllipse (R (5, 5).withCentre (pt)); zone (R (13, 13).withCentre (pt), [this, l, v, k] (auto&) { startValue = l[(size_t) k]; startF = k > 0 ? v.time[(size_t) k - 1] : 0; }, [this, t, sel, pg, k, c] (const MouseEvent& m) { p.edit (t, [&] (eps::Instrument& i) { auto& z = i.ws[(size_t) sel].env[(size_t) pg]; z.hard[(size_t) k] = (uint8_t) jlimit (0, 127, roundToInt ((float) startValue - (float) m.getDistanceFromDragStartY() * 127 / c.getHeight())); if (k > 0) z.time[(size_t) k - 1] = (uint8_t) jlimit (0, 99, roundToInt (startF + (float) m.getDistanceFromDragStartX() * 495 / (c.getWidth() - 40))); return true; }, "envdrag"); }); } } }
            const int ns = (int) std::size (eps::kEnvShapes); for (int k = 0; k < ns; ++k) button (g, eps::kEnvShapes[k].name, { r.getX() + 3 + (float) (k % 3) * (r.getWidth() - 6) / 3, r.getBottom() - 46 + (float) (k / 3) * 11, (r.getWidth() - 6) / 3 - 1.5f, 10 }, false, [this, t, sel, pg, k] { p.edit (t, [&] (eps::Instrument& i) { i.ws[(size_t) sel].env[(size_t) pg] = eps::kEnvShapes[k].env; return true; }); });
        }
        else if (pg == 4)
        {
            Path q; for (int i = 0; i <= 100; ++i) { const double f = 30 * std::pow (600.0, i / 100.0), c1 = 20 * std::pow (1000.0, w.fc1 / 127.0), c2 = 20 * std::pow (1000.0, w.fc2 / 127.0); const auto lp = [&] (double c) { return -10 * std::log10 (1 + std::pow (f / c, 2)); }; const auto hp = [&] (double c) { return -10 * std::log10 (1 + std::pow (c / f, 2)); }; double d = 2 * lp (c1); d += w.filter == 0 ? 2 * hp (c2) : w.filter == 1 ? lp (c1) + hp (c2) : w.filter == 2 ? 2 * lp (c2) : lp (c1) + lp (c2); d += w.reso * 0.16 * std::exp (-std::pow (std::log2 (f / jmin (c1, w.filter > 1 ? c2 : c1)) * 2.2, 2.0)); const float X = b.getX() + b.getWidth() * (float) i / 100, y = b.getY() + jlimit (0.0f, b.getHeight(), (float) (14 - d) / 62 * b.getHeight()); if (i == 0) q.startNewSubPath (X, y); else q.lineTo (X, y); }
            g.setColour (kFaint); for (int i = 1; i < 5; ++i) g.fillRect (b.getX(), b.getY() + b.getHeight() * (float) i / 5, b.getWidth(), 0.5f); g.setColour (kGreen); g.strokePath (q, PathStrokeType (1.6f)); q.lineTo (b.getRight(), b.getBottom()); q.lineTo (b.getX(), b.getBottom()); q.closeSubPath(); g.setColour (kGreen.withAlpha (0.13f)); g.fillPath (q);
            zone (b, [this, w] (auto&) { startValue = w.fc1; startF = (float) w.reso; }, [this, t, sel, d2 = w.fc2 - w.fc1, b] (const MouseEvent& m) { p.edit (t, [&] (eps::Instrument& i) { auto& z = i.ws[(size_t) sel]; z.fc1 = jlimit (0, 127, startValue + roundToInt ((float) m.getDistanceFromDragStartX() * 127 / b.getWidth())); z.fc2 = jlimit (0, 127, z.fc1 + d2); z.reso = jlimit (0, 100, roundToInt (startF - (float) m.getDistanceFromDragStartY() * 0.8f)); return true; }, "fcdrag"); });
        }
        else
        {
            const R wb = b.withTrimmedBottom (26); waveform (g, wb, w, true); const int n = (int) w.wave->pcm.size(); zone (wb, [this, wb, w, n] (const MouseEvent& m) { const int c[] { w.start, w.end, w.loopStart, w.loopEnd }; float best = 1e9f; for (int i = 0; i < (w.loop >= eps::loopFwd ? 4 : 2); ++i) if (const float d = std::abs (wb.getX() + wb.getWidth() * (float) c[i] / (float) n - m.position.x); d < best) { best = d; waveDrag = i; startValue = c[i]; } }, [this, wb, n] (const MouseEvent& m) { static const int f[] { 1, 2, 3, 4 }; edittable::apply (p, edittable::pages()[7].fields[(size_t) f[waveDrag]], startValue + roundToInt ((float) m.getDistanceFromDragStartX() * (float) n / wb.getWidth() * (m.mods.isShiftDown() ? 0.05f : 1.0f))); });
            static const std::pair<const char*, eps::Edit> ed[] { { "NORMALIZE", eps::Edit::normalize }, { "REVERSE", eps::Edit::reverse }, { "TRUNCATE", eps::Edit::truncate }, { "AUTO LOOP", eps::Edit::autoLoop }, { "X-FADE LOOP", eps::Edit::crossfade }, { "FADE OUT", eps::Edit::fadeOut }, { "12 BIT", eps::Edit::bits12 }, { "HALF RATE", eps::Edit::halfRate } };
            for (int k = 0; k < 8; ++k) button (g, ed[k].first, { r.getX() + 3 + (float) (k % 4) * (r.getWidth() - 6) / 4, r.getBottom() - 26 + (float) (k / 4) * 12, (r.getWidth() - 6) / 4 - 1.5f, 11 }, false, [this, k] { doEdit (ed[k].second, ed[k].first); });
        }
    }
public:
    void doEdit (eps::Edit x, const String& name) { const int t = p.track() - 1, w = p.waveIndex (t); bool ok = false; p.edit (t, [&] (eps::Instrument& i) { return ok = w < (int) i.ws.size() && eps::applyEdit (i.ws[(size_t) w], x); }); p.say (ok ? name + " DONE" : name + ": NOTHING TO DO HERE"); }
private:
    void bar01 (Graphics& g, R b, const String& id, const String& name, const String& val) { auto* q = p.apvts.getParameter (id); const float v = q->getValue(); g.setColour (kFaint.withAlpha (0.4f)); g.fillRect (b); g.setColour (kGreen.withAlpha (0.30f)); g.fillRect (b.withWidth (b.getWidth() * v)); g.setColour (kGreen); g.fillRect (b.getX() + (b.getWidth() - 1.5f) * v, b.getY(), 1.5f, b.getHeight()); text (g, name, b.withTrimmedLeft (4), 9.6f); text (g, val, b.withTrimmedRight (4), 10.5f, Colours::white, Justification::centredRight, 2);
        zone (b, [this, q] (auto&) { startF = q->getValue(); }, [q, this, b] (const MouseEvent& m) { q->setValueNotifyingHost (jlimit (0.0f, 1.0f, startF + (float) (m.getDistanceFromDragStartX() - m.getDistanceFromDragStartY()) / (b.getWidth() * (m.mods.isShiftDown() ? 6.0f : 1.0f)))); }, [q] (float d) { q->setValueNotifyingHost (jlimit (0.0f, 1.0f, q->getValue() + d * 0.08f)); }, [q] { q->setValueNotifyingHost (q->getDefaultValue()); }); }
    void effects (Graphics& g, R r)
    {
        const int cur = (int) p.raw ("fx") - 1, n = p.engine.effectCount(); const float rh = jmin (18.6f, r.getHeight() / (float) jmax (n, 13)); for (int i = 0; i < n; ++i) { const R b (r.getX(), r.getY() + (float) i * rh, 126, rh - 1.5f); g.setColour (i == cur ? kGreen.withAlpha (0.8f) : kFaint.withAlpha (0.35f)); g.fillRect (b); text (g, String (i + 1).paddedLeft ('0', 2) + "  " + p.effectName (i), b.withTrimmedLeft (4), 10.5f, i == cur ? Colours::black : kGreen, Justification::centredLeft, i == cur ? 2 : 1); zone (b, [this, i] (auto&) { p.selectEffect (i, 0); p.say (p.effectName (i)); }); }
        const float x = r.getX() + 131, w = r.getRight() - x; const auto vn = p.variationNames (cur); for (int i = 0; i < vn.size(); ++i) button (g, vn[i], { x + (float) (i % 2) * w / 2, r.getY() + (float) (i / 2) * 14, w / 2 - 2, 12.5f }, p.variation == i, [this, cur, i] { p.selectEffect (cur, i); p.say (p.variationNames (cur)[i]); });
        const float y0 = r.getY() + (vn.isEmpty() ? 0.0f : 31.0f); const auto info = p.effectParams (cur); const int per = jmax (7, ((int) info.size() + 1) / 2); const float ph = jmin (22.0f, (r.getBottom() - 30 - y0) / (float) per); for (int i = 0; i < (int) info.size(); ++i) { const auto id = "fx" + String (i + 1); const auto& q = info[(size_t) i]; bar01 (g, { x + (float) (i / per) * w / 2, y0 + (float) (i % per) * ph, w / 2 - 2, ph - 2 }, id, q.name, String (roundToInt ((float) q.lo + p.raw (id) * (float) (q.hi - q.lo)))); }
        const R f (x, r.getBottom() - 27, w - 2, 27); g.setColour (kFaint); g.drawRect (f, 0.8f); if (p.hasRom()) text (g, "ORIGINAL PROGRAM FROM YOUR ROM.  IN EPS MODE: " + String (p.engine.rateNow > 1 && cur >= 0 ? (p.effectName (cur).contains ("44K") ? "13 VOICES AT 44.6 kHz" : "20 VOICES AT 29.8 kHz") : ""), f.reduced (5, 2), 9.2f, kDim); else { text (g, "BUILT-IN EFFECTS. LOAD YOUR EPS-16 PLUS ROM FOR THE 13 ORIGINALS.", f.reduced (5, 2).withTrimmedRight (74), 9.2f, kAmber); button (g, "LOAD ROM", { f.getRight() - 72, f.getY() + 7, 68, 13 }, true, [this] { e.browse(); }, kAmber); }
    }
    void mixer (Graphics& g, R r)
    {
        const float lw = 258, rh = (r.getHeight() - 14) / 8; frame (g, { r.getX(), r.getY(), lw, r.getHeight() }, "Tracks"); for (int t = 0; t < 8; ++t)
        {
            const float y = r.getY() + 14 + (float) t * rh; const auto in = p.instrument (t); const bool sel = p.track() == t + 1; const R b (r.getX() + 2, y, lw - 4, rh - 2); g.setColour (sel ? kFaint : kFaint.withAlpha (0.25f)); g.fillRect (b); const float lv = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (p.engine.trackLevel[(size_t) t].load(), -60.0f) + 60) / 60); g.setColour (kGreen.withAlpha (0.22f)); g.fillRect (b.withWidth (88 * lv));
            text (g, String (t + 1) + " " + (in != nullptr ? String (in->name) : String ("-")), b.withWidth (90).withTrimmedLeft (3), 10, sel ? Colours::white : kGreen); zone (b.withWidth (90), [this, t] (const MouseEvent& m) { p.set ("track", (float) t + 1); if (m.mods.isPopupMenu()) e.soundMenu(); }); const auto id = [t] (const char* k) { return EpsProcessor::tid (k, t); };
            bar01 (g, { b.getX() + 92, y + 1, 86, rh - 4 }, id ("vol"), "", p.apvts.getParameter (id ("vol"))->getCurrentValueAsText().upToFirstOccurrenceOf (".", true, false).retainCharacters ("-0123456789") + " dB"); const bool mu = p.raw (id ("mute")) > 0.5f; button (g, "M", { b.getX() + 181, y + 1, 15, rh - 4 }, mu, [this, id, mu] { p.set (id ("mute"), mu ? 0.0f : 1.0f); }, kRed); const int bu = (int) p.raw (id ("bus")); button (g, bu == 0 ? "DRY" : "BUS" + String (bu), { b.getX() + 199, y + 1, 52, rh - 4 }, false, [this, id, bu] { p.set (id ("bus"), (float) ((bu + 1) % 4)); });
        }
        const float x = r.getX() + lw + 5, w = r.getRight() - x; const auto bank = p.bank(); frame (g, { x, r.getY(), w, 122 }, "Sequences"); const int cur = (int) p.raw ("sequence") - 1; for (int i = 0; i < eps::kSequences; ++i) { const auto& q = bank->seq[(size_t) i]; const R b (x + 3 + (float) (i % 2) * (w - 6) / 2, r.getY() + 14 + (float) (i / 2) * 13.3f, (w - 6) / 2 - 2, 12); const bool pl = p.engine.running && p.engine.currentSeq == i; g.setColour (i == cur ? kGreen.withAlpha (0.75f) : kFaint.withAlpha (q.events.empty() ? 0.2f : 0.7f)); g.fillRect (b); text (g, String (i + 1).paddedLeft ('0', 2) + " " + String (q.name) + (q.bars > 1 ? "  " + String (q.bars) + "B" : ""), b.withTrimmedLeft (3), 9, i == cur ? Colours::black : kGreen); if (pl) { g.setColour (Colours::white); g.fillEllipse (b.getRight() - 8, b.getY() + 3.5f, 5, 5); } zone (b, [this, i] (auto&) { p.set ("sequence", (float) i + 1); }); }
        const R s (x, r.getY() + 126, w, r.getHeight() - 126); const bool sm = p.raw ("song") > 0.5f; frame (g, s, "Song"); button (g, "SONG MODE", { s.getRight() - 62, s.getY() + 1, 60, 10 }, sm, [this, sm] { p.set ("song", sm ? 0.0f : 1.0f); }); button (g, "ADD SEQ", { s.getRight() - 112, s.getY() + 1, 48, 10 }, false, [this, cur] { p.editBank ([&] (auto& b) { if (b.song.size() >= 64) return false; b.song.push_back ({ cur, 1 }); return true; }); });
        for (int i = 0; i < (int) bank->song.size() && i < 32; ++i) { const R b (s.getX() + 3 + (float) (i % 8) * (w - 6) / 8, s.getY() + 15 + (float) (i / 8) * 24, (w - 6) / 8 - 2, 22); const bool on = p.engine.running && sm && p.engine.songStep == i; g.setColour (on ? kGreen.withAlpha (0.8f) : kFaint.withAlpha (0.7f)); g.fillRect (b); text (g, String (bank->song[(size_t) i].seq + 1).paddedLeft ('0', 2), b.withHeight (12), 11, on ? Colours::black : kGreen, Justification::centred, 2); text (g, "x" + String (bank->song[(size_t) i].repeats), b.withTrimmedTop (10), 9, on ? Colours::black : kDim, Justification::centred);
            zone (b, [this, i] (const MouseEvent& m) { p.editBank ([&] (auto& k) { auto& z = k.song[(size_t) i]; if (m.mods.isPopupMenu()) k.song.erase (k.song.begin() + i); else z.repeats = z.repeats % 16 + 1; return true; }); }, {}, [this, i] (float d) { if (const int k = notch (d); k != 0) p.editBank ([&] (auto& q) { q.song[(size_t) i].seq = (q.song[(size_t) i].seq + k + 160) % 16; return true; }, "songwheel"); }); }
        text (g, "CLICK: REPEATS   WHEEL: SEQUENCE   RIGHT CLICK: REMOVE", { s.getX() + 4, s.getBottom() - 12, w, 11 }, 8.2f, kDim);
    }
    void utility (Graphics& g, R r)
    {
        const float c = r.getWidth() / 2; float y = r.getY() + 2; const auto row = [&] (const String& n, const String& v, bool on, std::function<void()> f) { text (g, n, { r.getX() + 3, y, 130, 15 }, 10.5f); button (g, v, { r.getX() + 134, y, c - 142, 14 }, on, std::move (f)); y += 18; }; const auto tog = [&] (const char* id, const String& n, const String& off, const String& on) { const bool v = p.raw (id) > 0.5f; row (n, v ? on : off, v, [this, id, v] { p.set (id, v ? 0.0f : 1.0f); }); };
        tog ("hd", "SOUND ENGINE", "EPS: 13/20 VOICES", "HD: 64 VOICES"); tog ("sync", "SEQUENCER CLOCK", "OWN TEMPO", "FOLLOWS HOST"); tog ("multi", "MIDI", "SELECTED TRACK", "CH 1-8 = TRACK 1-8"); tog ("click", "CLICK", "OFF", "ON"); { auto* q = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter ("quantize")); row ("RECORD QUANTIZE", q->getCurrentChoiceName(), false, [this, q] { p.set ("quantize", (float) ((q->getIndex() + 1) % q->choices.size())); }); } tog ("samplesource", "SAMPLE FROM", "AUDIO INPUT", "OWN OUTPUT");
        const float bw = c - 8; bar01 (g, { r.getX() + 3, y, bw, 14 }, "threshold", "SAMPLE STARTS AT", String (p.raw ("threshold"), 1) + " dB"); y += 18; bar01 (g, { r.getX() + 3, y, bw, 14 }, "monitor", "INPUT MONITOR", String (roundToInt (p.raw ("monitor") * 100)) + " %"); y += 18;
        { const R m (r.getX() + 3, y, bw, 10); g.setColour (kFaint); g.fillRect (m); const float lv = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (p.engine.inLevel.load(), -60.0f) + 60) / 60); g.setColour (kGreen); g.fillRect (m.withWidth (m.getWidth() * lv)); g.setColour (kAmber); g.fillRect (m.getX() + m.getWidth() * (p.raw ("threshold") + 60) / 60, m.getY(), 1.2f, m.getHeight()); text (g, "INPUT", m.withTrimmedLeft (4), 8.5f, Colours::white); y += 16; }
        button (g, "LOAD ROM / DISK / AUDIO", { r.getX() + 3, y, bw * 0.55f, 15 }, false, [this] { e.browse(); }); button (g, "MY SOUNDS FOLDER", { r.getX() + 3 + bw * 0.57f, y, bw * 0.43f, 15 }, false, [] { EpsProcessor::userFolder().createDirectory(); EpsProcessor::userFolder().revealToUser(); });
        const R i (r.getX() + c, r.getY() + 2, c, r.getHeight() - 2); frame (g, i, "About"); g.setFont (a.f (10.2f)); g.setColour (kGreen); const String rom = p.hasRom() ? "ROM: found, 13 original effects running.\n" : String ("ROM: not found. Four built-in effects.\nUse LOAD ROM with your 1.00F ROM pair.\n");
        g.drawFittedText ("EPS-16 PLUS  v" JucePlugin_VersionString "\n\n" + rom + "\nPLAY is one button: the green key, the PLAY\nbutton above, or the space bar (standalone).\nREC starts at once, or punches in while playing.\n\nDrop WAV/AIFF files, folders, EPS / ASR / Akai /\nRoland / E-mu / Kurzweil disk images or ROMs\nanywhere on the window.\n\nIndependent work, not made or endorsed by Ensoniq.\nChip core after MAME (BSD-3). Built with JUCE.", i.withTrimmedTop (16).reduced (7, 2).toNearestInt(), Justification::topLeft, 20, 1.0f);
    }
};

// ---- the file list ----
class Files final : public Phosphor
{
public:
    using Phosphor::Phosphor; 
    void tick() { if (seen != p.revision || at != p.track()) { if (seen != p.revision) rebuild(); seen = p.revision; at = p.track(); repaint(); } }
    void paint (Graphics& g) override
    {
        zones.clear(); g.fillAll (kInk); const float w = (float) getWidth(), h = (float) getHeight(), rh = 12.6f; const auto cur = p.instrument (p.track() - 1); const int vis = (int) (h / rh); top = jlimit (0, jmax (0, (int) rows.size() - vis), top);
        zone ({ 0, 0, w, h }, {}, {}, [this] (float d) { top -= roundToInt (d * 12); if (d != 0 && std::abs (d) < 0.05f) top -= d > 0 ? 1 : -1; });
        for (int i = top; i < (int) rows.size() && i < top + vis + 1; ++i)
        {
            const auto& q = rows[(size_t) i]; const R b (0, (float) (i - top) * rh, w - 6, rh); if (q.head) { g.setColour (kFaint); g.fillRect (b.reduced (0, 0.5f)); text (g, q.name, b.withTrimmedLeft (4), 9.6f, Colours::white, Justification::centredLeft, 2); if (q.go) zone (b, [q] (auto&) { q.go(); }); continue; }
            const bool on = cur != nullptr && ((! q.id.empty() && cur->source == q.id) || (q.id.empty() && String (cur->name) == q.name)); if (on) { g.setColour (kGreen.withAlpha (0.8f)); g.fillRect (b.reduced (0, 0.5f)); }
            const Colour c = on ? Colours::black : kGreen; g.setColour (c.withAlpha (0.8f)); g.fillRect (5.0f, b.getY() + 4, 7.0f, 5.5f); g.fillRect (5.0f, b.getY() + 3, 3.5f, 1.4f); text (g, q.name, b.withTrimmedLeft (16), 9.8f, c); zone (b, [q] (auto&) { if (q.go) q.go(); }, {}, [this] (float d) { top -= roundToInt (d * 12); if (d != 0 && std::abs (d) < 0.05f) top -= d > 0 ? 1 : -1; });
        }
        if ((int) rows.size() > vis) { const float k = h / (float) rows.size(); g.setColour (kFaint); g.fillRect (w - 5, 0.0f, 4.0f, h); g.setColour (kDim); g.fillRect (w - 5, k * (float) top, 4.0f, k * (float) vis); zone ({ w - 8, 0, 8, h }, [this, k] (const MouseEvent& m) { top = (int) (m.position.y / k) - 5; }, [this, k] (const MouseEvent& m) { top = (int) (m.position.y / k) - 5; }); }
    }
private:
    struct Row { String name; bool head = false; std::string id; std::function<void()> go; }; std::vector<Row> rows; int top = 0, seen = -1, at = 0;
    void rebuild()
    {
        rows.clear(); if (p.diskImage() != nullptr) { rows.push_back ({ "DISK " + p.diskName, true, {}, {} }); for (int i = 0; i < (int) p.diskList.size(); ++i) rows.push_back ({ (p.diskList[(size_t) i].program ? "" : "~ ") + p.diskList[(size_t) i].name, false, {}, [this, i] { String err; e.report (p.loadDiskItem (i, err), err); } }); }
        const auto mine = p.userFolder().findChildFiles (File::findFiles, false, "*.e16"); if (! mine.isEmpty()) { rows.push_back ({ "MY SOUNDS", true, {}, {} }); for (auto& f : mine) rows.push_back ({ f.getFileNameWithoutExtension(), false, {}, [this, f] { String err; e.report (p.importFiles ({ f.getFullPathName() }, err), err); } }); }
        rows.push_back ({ "FACTORY", true, {}, {} }); for (auto& n : eps::factoryNames()) rows.push_back ({ String (n), false, n, [this, n] { p.loadFactory (p.track() - 1, String (n)); } }); rows.push_back ({ "+ OPEN DISK OR FILE...", true, {}, [this] { e.browse(); } });
    }
};

// ---- the panel: art plus what moves on it ----
struct EpsEditor::Face final : public Component
{
    EpsEditor& e; EpsProcessor& p; Art& a; Screen screen; Files files; Image& back; float phys = 1;
    enum Kind { none, knob, slider, button, topbtn, key, piece }; struct Grab { Kind k = none; int i = -1; float v0 = 0; } grab; int mouseNote = -1, seenRev = -1; uint32 pressedAt = 0; std::array<uint32, 4> shown {}; float pitch = 0, mod = 0; String vfd1, vfd2; std::vector<float> knobSeen; std::vector<char> led; bool panel = false;

    Face (EpsEditor& ed, Image& b) : e (ed), p (ed.proc), a (*ed.art), screen (ed), files (ed), back (b)
    {
        setOpaque (true); addAndMakeVisible (screen); addAndMakeVisible (files); screen.setBounds (roundToInt (lay::screen.x0), roundToInt (lay::screen.y0), roundToInt (lay::screen.x1 - lay::screen.x0), roundToInt (lay::screen.y1 - lay::screen.y0)); files.setBounds (roundToInt (lay::list.x0) + 1, roundToInt (lay::list.y0) + 5, roundToInt (lay::list.x1 - lay::list.x0) - 2, roundToInt (lay::list.y1 - lay::list.y0) - 6);
        knobSeen.assign (64, -1); led.assign (64, 9);
    }
    // ---- which parameter a control moves ----
    String idOf (const String& c) const
    {
        const int t = p.track() - 1; if (c == "tempo" || c == "swing" || c == "volume") return c; if (c == "mtune") return "tune";
        if (c == "fxmix") { const auto info = p.effectParams ((int) p.raw ("fx") - 1); const int bus = jmax (1, (int) p.raw (EpsProcessor::tid ("bus", t))); int at = -1; for (int i = 0; i < (int) info.size(); ++i) if (info[(size_t) i].name.contains ("BUS" + String (bus))) { at = i; break; } if (at < 0) for (int i = 0; i < (int) info.size(); ++i) if (info[(size_t) i].name.contains ("MIX")) { at = i; break; } return "fx" + String (jmax (0, at) + 1); }
        return EpsProcessor::tid (c.toRawUTF8(), t);
    }
    RangedAudioParameter* par (const String& c) const { return p.apvts.getParameter (idOf (c)); }
    String valueText (const String& c) const { const auto id = idOf (c); const float v = p.raw (id); if (c == "tempo") return String (v, 1); if (c == "volume") return v <= -59.9f ? "OFF" : String (v, 1); if (c == "mtune" || c == "tune") return String (v, 2); if (c == "pan") return std::abs (v) < 0.005f ? String ("C") : (v < 0 ? "L" : "R") + String (roundToInt (std::abs (v) * 100)); if (c == "swing" || c == "reso" || c == "lfo" || c == "drive" || c == "fxmix") return String (roundToInt (v * 100)); return (v > 0 ? "+" : "") + String (roundToInt (v)); }
    bool lit (const String& id) const { const int t = p.track() - 1; if (id == "sample") return p.sampling(); if (id == "source") return p.raw ("samplesource") > 0.5f; if (id == "play") return p.engine.running; if (id == "record") return p.raw ("record") > 0.5f; if (id == "bus") return p.raw (EpsProcessor::tid ("bus", t)) > 0.5f; if (id == "patch") return p.raw ("patch") > 0.5f; if (id == "song" || id == "click" || id == "sync" || id == "fxon" || id == "hd") return p.raw (id) > 0.5f; return false; }

    static const lay::Quad* part (const char* id) { for (auto& q : lay::parts) if (std::strcmp (q.id, id) == 0) return &q; return nullptr; }
    static Point<float> at (const lay::Quad& q, float u, float v) { const Point<float> a0 (q.p[0], q.p[1]), b0 (q.p[2], q.p[3]), c0 (q.p[4], q.p[5]), d0 (q.p[6], q.p[7]); return (a0 + (b0 - a0) * u) * (1 - v) + (d0 + (c0 - d0) * u) * v; }     // u to the right, v towards the player
    static Path quad (const lay::Quad& q) { Path x; x.startNewSubPath (q.p[0], q.p[1]); for (int i = 1; i < 4; ++i) x.lineTo (q.p[i * 2], q.p[i * 2 + 1]); x.closeSubPath(); return x; }
    static void glow (Graphics& g, Point<float> c, float r, Colour k) { g.setGradientFill (ColourGradient (k.withAlpha (0.55f), c.x, c.y, k.withAlpha (0.0f), c.x + r, c.y, true)); g.fillEllipse (R (r * 2, r * 2).withCentre (c)); }

    void paint (Graphics& g) override
    {
        makeBack (g); { Graphics::ScopedSaveState s (g); g.addTransform (AffineTransform::scale (1.0f / phys)); g.setImageResamplingQuality (Graphics::lowResamplingQuality); g.drawImageAt (back, 0, 0); }
        const auto clip = g.getClipBounds().toFloat(); if (clip.getBottom() < 422) { controls (g, clip); return; } controls (g, clip); keyboard (g, clip);
    }
    // The art once at the exact pixel size of this window, then plain copies. Built here, not in the editor's
    // own paint(): this component covers the editor, so JUCE may never call that.
    void makeBack (Graphics& g)
    {
        const float f = g.getInternalContext().getPhysicalPixelScaleFactor(); const int w = jmax (64, roundToInt (lay::width * f)), h = jmax (36, roundToInt (lay::height * f)); if (back.getWidth() == w && back.getHeight() == h) return;
        Image src = a.face; while (src.getWidth() > w * 2) src = src.rescaled (src.getWidth() / 2, src.getHeight() / 2, Graphics::highResamplingQuality); back = w == src.getWidth() && h == src.getHeight() ? src : src.rescaled (w, h, Graphics::highResamplingQuality); phys = (float) w / lay::width;
    }
    void controls (Graphics& g, R clip)
    {
        const auto cur = p.instrument (p.track() - 1); if (clip.getY() < 60) { g.setFont (a.f (14, 2)); g.setColour (kGreen); g.drawText (cur != nullptr ? String (cur->name) : String ("LOADING..."), R (122, 37, 166, 20), Justification::centred, true); g.setFont (a.f (11.5f, 2)); }
        for (auto& k : lay::knobs)
        {
            if (! clip.intersects (R (54, 70).withCentre ({ k.x, k.y }))) continue; auto* q = par (k.id); const float v = q->getValue(), z = q->getDefaultValue(); const float a0 = -2.36f, sp = 4.72f, ang = a0 + sp * v; const bool bi = z > 0.2f && z < 0.8f && String (k.id) != "swing"; Path ring; ring.addCentredArc (k.x, k.y, k.r + 2.4f, k.r + 2.4f, 0, a0, a0 + sp, true); g.setColour (Colour (0xff20300f)); g.strokePath (ring, PathStrokeType (2.0f)); Path on; on.addCentredArc (k.x, k.y, k.r + 2.4f, k.r + 2.4f, 0, bi ? a0 + sp * z : a0, ang, true); g.setColour (Colour (0xffb8e83a).withAlpha (0.25f)); g.strokePath (on, PathStrokeType (4.2f)); g.setColour (Colour (0xffd2f05a)); g.strokePath (on, PathStrokeType (1.7f));
            g.setColour (Colours::black.withAlpha (0.55f)); g.drawLine (Line<float> (Point<float> (k.x, k.y).getPointOnCircumference (k.r * 0.18f, ang).translated (0.7f, 1), Point<float> (k.x, k.y).getPointOnCircumference (k.r * 0.84f, ang).translated (0.7f, 1)), 2.6f); g.setColour (Colour (0xfff3f3ea)); g.drawLine (Line<float> (Point<float> (k.x, k.y).getPointOnCircumference (k.r * 0.18f, ang), Point<float> (k.x, k.y).getPointOnCircumference (k.r * 0.84f, ang)), 2.1f);
            g.setFont (a.f (10.5f, 2)); g.setColour (kGreen); g.drawText (valueText (k.id), R (k.x - 20, k.y + k.r + 6.5f, 40, 12), Justification::centred, false);
        }
        for (auto& s : lay::sliders)
        {
            if (! clip.intersects (R (s.x - 19, 284, 38, 116))) continue; auto* q = par (s.id); const float v = q->getValue(), y = s.y1 + (s.y0 - s.y1) * v, zy = s.y1 + (s.y0 - s.y1) * q->getDefaultValue(); const R bar = R::leftTopRightBottom (s.x - 1.6f, jmin (y, zy), s.x + 1.6f, jmax (jmax (y, zy), jmin (y, zy) + 1)); g.setColour (kGreen.withAlpha (0.20f)); g.fillRoundedRectangle (bar.expanded (3, 2), 3); g.setColour (kGreen); g.fillRect (bar);
            const R c (s.x - 9, y - 6.5f, 18, 13); g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (c.translated (1, 3), 2.5f); g.setGradientFill (ColourGradient (Colour (0xffa4a7ab), 0, c.getY(), Colour (0xff2a2c30), 0, c.getBottom(), false)); g.fillRoundedRectangle (c, 2.2f); g.setColour (Colour (0xff17181b)); g.fillRect (c.reduced (1.2f, 5.0f)); g.setColour (Colours::white); g.fillRect (c.getX() + 1.5f, y - 0.6f, c.getWidth() - 3, 1.2f);
            g.setFont (a.f (10, 2)); g.setColour (kGreen); g.drawText (valueText (s.id), R (s.x - 17, 288, 34, 13), Justification::centred, false);
        }
        for (int i = 0; i < (int) std::size (lay::buttons); ++i)
        {
            const auto& b = lay::buttons[i]; const R r (b.x, b.y, b.w, b.h); if (! clip.intersects (r.expanded (8))) continue; if (b.led != '-') { const Colour c = b.led == 'r' ? kRed : b.led == 'a' ? kAmber : kGreen; const Point<float> m (r.getCentreX(), b.y + 4.8f); const R l = R (11, 2.4f).withCentre (m); if (lit (b.id)) { glow (g, m, 11, c); g.setColour (c.brighter (0.5f)); } else g.setColour (c.withMultipliedBrightness (0.23f)); g.fillRoundedRectangle (l, 1); }
            if (const String id (b.id); id == "bus" || id == "patch" || id == "source") { static const char* const pn[] { "00", "*0", "0*", "**" }; const int bu = (int) p.raw (EpsProcessor::tid ("bus", p.track() - 1)); g.setFont (a.f (8.6f, 2)); g.setColour (Colour (0xffe8e6dc)); g.drawText (id == "bus" ? (bu == 0 ? String ("DRY") : "BUS" + String (bu)) : id == "patch" ? String (pn[jlimit (0, 3, (int) p.raw ("patch"))]) : String (p.raw ("samplesource") > 0.5f ? "RESAMPLE" : "INPUT"), r.withTrimmedTop (6.5f), Justification::centred, false); }
            if (String (b.id) == "play") { Path t; t.addTriangle (r.getCentreX() - 4, b.y + 8.5f, r.getCentreX() - 4, b.y + 17.5f, r.getCentreX() + 5, b.y + 13); g.setColour (Colours::white.withAlpha (0.92f)); g.fillPath (t); } if (String (b.id) == "record") { g.setColour (Colours::white.withAlpha (0.92f)); g.fillEllipse (R (7, 7).withCentre ({ r.getCentreX(), b.y + 13 })); }
            if (grab.k == button && grab.i == i) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r, 3.5f); }
        }
        if (grab.k == topbtn) { const auto& b = lay::top[grab.i]; g.setColour (Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (b.x, b.y, b.w, b.h, 4); }
        if (clip.intersects (R (930, 350, 140, 76))) { const auto& d = lay::diskette; g.setFont (Font (FontOptions ("Segoe Print", 13.5f, Font::bold))); g.setColour (Colour (0xff14233f)); g.drawFittedText (p.diskName.isNotEmpty() ? p.diskName : cur != nullptr ? String (cur->name) : String(), juce::Rectangle<int> ((int) d.x0 + 36, (int) d.y0 + 41, (int) (d.x1 - d.x0) - 72, 18), Justification::centred, 1, 0.7f); g.setFont (a.f (8.5f)); g.drawText (p.diskImage() != nullptr ? p.diskImage()->format.toUpperCase() : String ("CLICK OR DROP A DISK"), R (d.x0 + 30, d.y0 + 60, d.x1 - d.x0 - 60, 12), Justification::centred, false); }
    }
    void keyboard (Graphics& g, R clip)
    {
        for (int k = 1; k < 62; ++k) { const int n = k + 35; if ((shown[(size_t) (n >> 5)] >> (n & 31) & 1) == 0 || ! a.key[(size_t) k].isValid()) continue; const auto o = a.keyAt[(size_t) k]; const auto& im = a.key[(size_t) k]; const R r ((float) o.x * 0.5f, lay::keysY + (float) o.y * 0.5f, (float) im.getWidth() * 0.5f, (float) im.getHeight() * 0.5f); if (clip.intersects (r)) { g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (im, r); } }
        if (! clip.intersects (R (60, 425, 1160, 170))) return;
        // the display
        if (auto* q = part ("vfd")) { Graphics::ScopedSaveState s (g); const float W = 400, H = 82; g.addTransform (AffineTransform::fromTargetPoints (0.0f, 0.0f, q->p[0], q->p[1], W, 0.0f, q->p[2], q->p[3], 0.0f, H, q->p[6], q->p[7])); g.setGradientFill (ColourGradient (Colour (0xff0b2c17), W / 2, H / 2, Colour (0xff04120a), 0, 0, true)); g.fillRect (0.0f, 0.0f, W, H); g.setFont (a.f (41, 0)); for (int l = 0; l < 2; ++l) { const auto& t = l == 0 ? vfd1 : vfd2; const R r (10, 1 + (float) l * 38, W - 16, 42); g.setColour (kVfd.withAlpha (0.25f)); g.drawText (t, r.translated (1.2f, 0), Justification::centredLeft, false); g.setColour (kVfd); g.drawText (t, r, Justification::centredLeft, false); } g.setColour (Colours::white.withAlpha (0.05f)); g.fillRect (0.0f, 0.0f, W, H * 0.35f); }
        // slider caps
        const auto cap = [&] (const char* id, float v) { if (auto* q = part (id)) { const float t = 0.90f - 0.80f * v; Path b; const auto m = [&] (float u, float dv, float up) { return at (*q, u, t + dv).translated (0, -up); }; b.startNewSubPath (m (0.02f, 0.085f, 0)); b.lineTo (m (0.98f, 0.085f, 0)); b.lineTo (m (0.98f, 0.075f, 6)); b.lineTo (m (0.02f, 0.075f, 6)); b.closeSubPath(); Path f; f.startNewSubPath (m (0.02f, -0.075f, 6)); f.lineTo (m (0.98f, -0.075f, 6)); f.lineTo (m (0.98f, 0.075f, 6)); f.lineTo (m (0.02f, 0.075f, 6)); f.closeSubPath(); g.setColour (Colours::black.withAlpha (0.45f)); g.fillPath (f, AffineTransform::translation (3, 8)); g.setColour (Colour (0xff17181c)); g.fillPath (b); g.setGradientFill (ColourGradient (Colour (0xff70747c), m (0.5f, -0.07f, 6), Colour (0xff34363c), m (0.5f, 0.07f, 6), false)); g.fillPath (f); g.setColour (Colours::white.withAlpha (0.9f)); g.drawLine (Line<float> (m (0.06f, 0, 6), m (0.94f, 0, 6)), 1.2f); } };
        cap ("volslot", p.apvts.getParameter ("volume")->getValue()); { const auto& f = edittable::pages()[(size_t) e.editPage].fields[(size_t) e.field]; const auto* w = edittable::wave (p); const int hi = f.hi > 1000 && w != nullptr ? (int) w->wave->pcm.size() : f.hi; cap ("dataslot", jlimit (0.0f, 1.0f, (float) (f.get (p) - f.lo) / (float) jmax (1, hi - f.lo))); }
        const auto wheel = [&] (const char* id, float v) { if (auto* q = part (id)) { const float t = 0.5f - v * 0.36f, lift = 3.5f * (1 - std::abs (v) * 0.8f); g.setColour (Colours::white.withAlpha (0.85f)); g.drawLine (Line<float> (at (*q, 0.12f, t).translated (0, -lift), at (*q, 0.88f, t).translated (0, -lift)), 1.6f); } }; wheel ("wheel0", pitch); wheel ("wheel1", mod * 2 - 1);
        const auto lamp = [&] (const char* id, Colour c, bool on) { if (auto* q = part (id)) { const auto m = at (*q, 0.5f, 0.30f); if (on) { glow (g, m, 12, c); g.setColour (c.brighter (0.6f)); g.fillRoundedRectangle (R (9, 2.4f).withCentre (m), 1); } } };
        for (int i = 0; i < 8; ++i) { const auto id = "T" + String (i + 1); const bool sel = p.track() == i + 1; lamp (id.toRawUTF8(), sel ? kRed : kAmber.withAlpha (jlimit (0.0f, 1.0f, p.engine.trackLevel[(size_t) i].load() * 4)), sel || p.engine.trackLevel[(size_t) i] > 0.02f); }
        lamp ("PLAY", kGreen, p.engine.running); lamp ("REC", kRed, p.raw ("record") > 0.5f); const int ps = (int) p.raw ("patch"); lamp ("patch0", kAmber, (ps & 1) != 0); lamp ("patch1", kAmber, (ps & 2) != 0); static const char* const pn[] { "ENV1", "ENV2", "ENV3", "PITCH", "FILTER", "AMP", "LFO", "WAVE", "LAYER", "TRACK" }; if (e.page == editing) lamp (pn[e.editPage], kGreen, true); if (e.page == effects) lamp ("EFFECTS", kGreen, true);
        if (grab.k == piece) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillPath (quad (lay::parts[grab.i])); }
    }

    // ---- mouse ----
    int keyAtPoint (Point<float> m) const { const int x = (int) (m.x * 2), y = (int) ((m.y - lay::hitY) * 2); if (x < 0 || y < 0 || x >= a.hit.getWidth() || y >= a.hit.getHeight()) return 0; return a.hit.getPixelAt (x, y).getRed(); }
    void play (int n, Point<float> m) { if (n == mouseNote) return; if (mouseNote >= 0) p.engine.uiNote (p.track() - 1, mouseNote, 0); mouseNote = n; if (n >= 0) p.engine.uiNote (p.track() - 1, n, jlimit (25, 127, roundToInt (45 + (m.y - 545) * 0.95f + (MidiMessage::isMidiNoteBlack (n) ? 30 : 0)))); }
    Grab find (Point<float> m) const
    {
        for (int i = 0; i < (int) std::size (lay::knobs); ++i) if (m.getDistanceFrom ({ lay::knobs[i].x, lay::knobs[i].y }) < lay::knobs[i].r + 5) return { knob, i, 0 }; for (int i = 0; i < (int) std::size (lay::sliders); ++i) if (R (lay::sliders[i].x - 14, 303, 28, 92).contains (m)) return { slider, i, 0 };
        for (int i = 0; i < (int) std::size (lay::buttons); ++i) if (R (lay::buttons[i].x, lay::buttons[i].y - 3, lay::buttons[i].w, lay::buttons[i].h + 5).contains (m)) return { button, i, 0 }; for (int i = 0; i < (int) std::size (lay::top); ++i) if (R (lay::top[i].x, lay::top[i].y, lay::top[i].w, lay::top[i].h).contains (m)) return { topbtn, i, 0 };
        if (R::leftTopRightBottom (lay::diskette.x0, lay::diskette.y0, lay::diskette.x1, lay::diskette.y1 - 6).contains (m)) return { topbtn, 1, 1 };
        if (m.y > 428) { for (int i = 0; i < (int) std::size (lay::parts); ++i) { auto h = quad (lay::parts[i]); if (h.getBounds().expanded (2, 3).contains (m) && (h.contains (m) || h.getBounds().getHeight() < 24)) return { piece, i, 0 }; } if (const int k = keyAtPoint (m); k > 0 && k < 62) return { key, k, 0 }; }
        return {};
    }
    void mouseDown (const MouseEvent& m) override
    {
        e.grabKeyboardFocus(); grab = find (m.position); if (grab.k == topbtn && grab.v0 > 0) { grab = {}; e.browse(); return; }
        const auto ctl = [&] () -> String { return grab.k == knob ? lay::knobs[grab.i].id : lay::sliders[grab.i].id; };
        if (grab.k == knob || grab.k == slider) { auto* q = par (ctl()); if (m.mods.isPopupMenu() || m.mods.isCommandDown()) { q->setValueNotifyingHost (q->getDefaultValue()); grab = {}; return; } grab.v0 = q->getValue(); q->beginChangeGesture(); }
        else if (grab.k == button) { repaint(); e.press (lay::buttons[grab.i].id); } else if (grab.k == topbtn) { repaint(); const String id (lay::top[grab.i].id); if (id == "name" || id == "presets") { grab = {}; e.soundMenu(); } else e.press (id); }
        else if (grab.k == key) play (grab.i + 35, m.position);
        else if (grab.k == piece) { const String id (lay::parts[grab.i].id); repaint(); if (id.startsWith ("vol")) { grab.v0 = p.apvts.getParameter ("volume")->getValue(); } else if (id.startsWith ("data")) { const auto& f = edittable::pages()[(size_t) e.editPage].fields[(size_t) e.field]; grab.v0 = (float) f.get (p); } else if (id == "wheel0") grab.v0 = pitch; else if (id == "wheel1") grab.v0 = mod; else e.press (id); }
    }
    void mouseDrag (const MouseEvent& m) override
    {
        const float dy = (float) -m.getDistanceFromDragStartY(), dx = (float) m.getDistanceFromDragStartX(); const float fine = m.mods.isShiftDown() ? 0.15f : 1.0f;
        if (grab.k == knob) par (lay::knobs[grab.i].id)->setValueNotifyingHost (jlimit (0.0f, 1.0f, grab.v0 + (dy + dx * 0.5f) / 170 * fine)); else if (grab.k == slider) par (lay::sliders[grab.i].id)->setValueNotifyingHost (jlimit (0.0f, 1.0f, grab.v0 + dy / (lay::sliders[grab.i].y1 - lay::sliders[grab.i].y0) * fine));
        else if (grab.k == key) { const int k = keyAtPoint (m.position); play (k > 0 && k < 62 ? k + 35 : -1, m.position); }
        else if (grab.k == piece)
        {
            const String id (lay::parts[grab.i].id); if (id.startsWith ("vol")) p.apvts.getParameter ("volume")->setValueNotifyingHost (jlimit (0.0f, 1.0f, grab.v0 + dy / 66 * fine)); else if (id.startsWith ("data")) { const auto& f = edittable::pages()[(size_t) e.editPage].fields[(size_t) e.field]; const auto* w = edittable::wave (p); const float span = (float) ((f.hi > 1000 && w != nullptr ? (int) w->wave->pcm.size() : f.hi) - f.lo); edittable::apply (p, f, roundToInt (grab.v0 + dy / 66 * fine * span)); }
            else if (id == "wheel0") { pitch = jlimit (-1.0f, 1.0f, grab.v0 + dy / 28); send(); } else if (id == "wheel1") { mod = jlimit (0.0f, 1.0f, grab.v0 + dy / 40); send(); }
        }
    }
    void send() { p.engine.uiWheel (p.track() - 1, pitch, mod); repaint (60, 520, 160, 90); }
    void mouseUp (const MouseEvent&) override { if (grab.k == knob) par (lay::knobs[grab.i].id)->endChangeGesture(); if (grab.k == slider) par (lay::sliders[grab.i].id)->endChangeGesture(); if (grab.k == key) play (-1, {}); if (grab.k == piece && String (lay::parts[grab.i].id) == "wheel0") { pitch = 0; send(); } grab = {}; repaint(); }
    void mouseDoubleClick (const MouseEvent& m) override { const auto f = find (m.position); if (f.k == knob || f.k == slider) { auto* q = par (f.k == knob ? lay::knobs[f.i].id : lay::sliders[f.i].id); q->setValueNotifyingHost (q->getDefaultValue()); } }
    void mouseWheelMove (const MouseEvent& m, const MouseWheelDetails& w) override { const auto f = find (m.position); if (f.k == knob || f.k == slider) { auto* q = par (f.k == knob ? lay::knobs[f.i].id : lay::sliders[f.i].id); q->setValueNotifyingHost (jlimit (0.0f, 1.0f, q->getValue() + (w.isReversed ? -1.0f : 1.0f) * w.deltaY * (m.mods.isShiftDown() ? 0.01f : 0.08f))); } }
    void mouseMove (const MouseEvent& m) override { const auto f = find (m.position); setMouseCursor (f.k == none || f.k == key ? MouseCursor::NormalCursor : f.k == knob || f.k == slider ? MouseCursor::UpDownResizeCursor : MouseCursor::PointingHandCursor); }

    void tick()
    {
        screen.tick(); files.tick(); if (seenRev != p.revision) { seenRev = p.revision; repaint (90, 30, 210, 30); repaint (920, 340, 160, 90); }
        size_t n = 0; for (auto& k : lay::knobs) { const float v = par (k.id)->getValue(); if (std::abs (knobSeen[n] - v) > 1e-5f) { knobSeen[n] = v; repaint (roundToInt (k.x) - 27, roundToInt (k.y) - 27, 54, 66); } ++n; } for (auto& s : lay::sliders) { const float v = par (s.id)->getValue(); if (std::abs (knobSeen[n] - v) > 1e-5f) { knobSeen[n] = v; repaint (roundToInt (s.x) - 19, 284, 38, 118); } ++n; }
        n = 0; for (auto& b : lay::buttons) { const char s = (char) (lit (b.id) + (String (b.id) == "bus" ? 2 * (int) p.raw (EpsProcessor::tid ("bus", p.track() - 1)) : String (b.id) == "patch" ? 2 * (int) p.raw ("patch") : 0)); if (led[n] != s) { led[n] = s; repaint (R (b.x, b.y, b.w, b.h).expanded (12).toNearestInt()); } ++n; }
        std::array<uint32, 4> k; for (size_t i = 0; i < 4; ++i) k[i] = p.engine.keysDown[i]; if (k != shown) { shown = k; repaint (0, (int) lay::keysY, 1280, (int) lay::keysH); }
        // two lines of twenty-two characters
        String l1, l2; const bool fresh = p.message.isNotEmpty() && Time::getMillisecondCounter() - p.messageAt < 2600; const auto in = p.instrument (p.track() - 1); const auto& f = edittable::pages()[(size_t) e.editPage].fields[(size_t) jlimit (0, (int) edittable::pages()[(size_t) e.editPage].fields.size() - 1, e.field)];
        if (p.engine.sampleState == eps::Engine::sRecording) { l1 = "SAMPLING  " + String (p.engine.recLen / p.engine.hostRate(), 1) + " SEC"; l2 = "SAMPLE BUTTON = STOP"; } else if (p.engine.sampleState == eps::Engine::sArmed) { l1 = "WAITING FOR SOUND"; l2 = "SAMPLE BUTTON = CANCEL"; } else if (fresh) { l1 = p.message.substring (0, 23); l2 = p.message.length() > 23 ? p.message.substring (23).trim() : in != nullptr ? "TRK" + String (p.track()) + " " + String (in->name) : String(); }
        else if (e.page == editing) { l1 = String (edittable::pages()[(size_t) e.editPage].name) + " " + f.name; l2 = "= " + f.text (f.get (p)); } else { l1 = "TRK" + String (p.track()) + " " + (in != nullptr ? String (in->name) : String ("LOADING")); const int sq = p.engine.running ? p.engine.currentSeq.load() : (int) p.raw ("sequence") - 1; const double t = p.engine.tickPos; l2 = "SEQ" + String (sq + 1).paddedLeft ('0', 2) + (p.engine.running ? (p.raw ("record") > 0.5f ? " REC  " : " PLAY ") + String ((int) (t / 384) + 1) + "." + String ((int) (t / 96) % 4 + 1) : " " + String (p.bank()->seq[(size_t) sq].name)); }
        if (l1 != vfd1 || l2 != vfd2) { vfd1 = l1; vfd2 = l2; repaint (720, 428, 220, 60); } repaint (742, 492, 190, 26); if (const bool r = p.engine.running; r != panel) { panel = r; repaint(); }
    }
};

EpsEditor::EpsEditor (EpsProcessor& pr) : AudioProcessorEditor (pr), proc (pr)
{
    face = std::make_unique<Face> (*this, back); addAndMakeVisible (*face); face->setBounds (0, 0, (int) lay::width, (int) lay::height); setWantsKeyboardFocus (true); typed.fill (-1);
    setResizable (true, true); getConstrainer()->setFixedAspectRatio (lay::width / lay::height); setResizeLimits (760, 425, 2560, 1432);
    int w = proc.editorW; if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) w = jmin (w, d->userArea.getWidth() - 20, roundToInt ((float) (d->userArea.getHeight() - 90) * lay::width / lay::height)); setSize (jmax (760, w), roundToInt ((float) jmax (760, w) * lay::height / lay::width)); startTimerHz (30);
}
EpsEditor::~EpsEditor() { stopTimer(); for (auto n : typed) if (n >= 0) proc.engine.uiNote (proc.track() - 1, n, 0); }
void EpsEditor::resized() { const float s = (float) getWidth() / lay::width; face->setTransform (AffineTransform::scale (s)); proc.editorW = getWidth(); back = {}; }
void EpsEditor::paint (Graphics& g) { g.fillAll (Colours::black); }
void EpsEditor::paintOverChildren (Graphics& g) { if (! dropping) return; g.fillAll (Colours::black.withAlpha (0.55f)); g.setColour (kGreen); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (14), 14, 3); g.setFont (art->f (26, 2)); g.drawText ("DROP SOUNDS, A FOLDER, A DISK IMAGE OR THE ROM", getLocalBounds(), Justification::centred); }
void EpsEditor::timerCallback() { face->tick(); }
void EpsEditor::mouseDown (const MouseEvent&) { grabKeyboardFocus(); }
void EpsEditor::filesDropped (const StringArray& f, int, int) { dropping = false; repaint(); String err; report (proc.importFiles (f, err), err); }
void EpsEditor::report (bool ok, const String& error) { if (! ok && error.isNotEmpty()) { proc.say (error.toUpperCase()); AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::InfoIcon).withTitle ("EPS-16 PLUS").withMessage (error).withButton ("OK").withAssociatedComponent (this), nullptr); } }
void EpsEditor::showPage (int pg, int ep) { page = pg; if (ep >= 0 && ep != editPage) { editPage = ep; field = 0; } face->repaint(); }
void EpsEditor::browse()
{
    if (chooser != nullptr && chooser->bringToFront()) return; chooser = std::make_unique<nativepopups::OwnedFileChooser> ("Open a sound, a sampler disk image or the EPS-16 PLUS ROM", File(), "*");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems, [sp = SafePointer<EpsEditor> (this)] (const FileChooser& c) { if (sp == nullptr) return; StringArray f; for (auto& r : c.getResults()) f.add (r.getFullPathName()); if (f.isEmpty()) return; String err; sp->report (sp->proc.importFiles (f, err), err); });
}
void EpsEditor::soundMenu()
{
    PopupMenu m; const auto cur = proc.instrument (proc.track() - 1); m.addSectionHeader ("Track " + String (proc.track())); int i = 1; for (auto& n : eps::factoryNames()) { m.addItem (i, String (n), true, cur != nullptr && cur->source == n); if (i == 5 || i == 9 || i == 13 || i == 19 || i == 25) m.addSeparator(); if (i == 16) m.addColumnBreak(); ++i; }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(), [sp = SafePointer<EpsEditor> (this)] (int r) { if (sp != nullptr && r > 0) sp->proc.loadFactory (sp->proc.track() - 1, String (eps::factoryNames()[(size_t) r - 1])); });
}
void EpsEditor::press (const String& id)
{
    const auto flip = [&] (const char* n, const String& s) { const bool v = proc.raw (n) > 0.5f; proc.set (n, v ? 0.0f : 1.0f); proc.say (s + (v ? " OFF" : " ON")); }; const int t = proc.track() - 1; const auto& pg = edittable::pages();
    const auto value = [&] (int d) { const auto& f = pg[(size_t) editPage].fields[(size_t) field]; showPage (editing); edittable::apply (proc, f, f.get (proc) + d * (f.hi > 1000 ? 16 : 1)); }; const auto edit = [&] (eps::Edit x, const char* n) { face->screen.doEdit (x, n); };
    if (id == "play" || id == "PLAY") proc.playButton(); else if (id == "STOP") { if (proc.engine.running || proc.raw ("play") > 0.5f) proc.playButton(); else { proc.engine.panic(); proc.say ("ALL SOUND OFF"); } } else if (id == "record" || id == "REC") proc.recordButton(); else if (id == "sample") proc.sampleButton();
    else if (id == "source") flip ("samplesource", "RESAMPLE"); else if (id == "norm") edit (eps::Edit::normalize, "NORMALIZE"); else if (id == "reverse") edit (eps::Edit::reverse, "REVERSE"); else if (id == "trunc") edit (eps::Edit::truncate, "TRUNCATE"); else if (id == "autoloop") edit (eps::Edit::autoLoop, "AUTO LOOP"); else if (id == "xfade") edit (eps::Edit::crossfade, "X-FADE LOOP"); else if (id == "fade") edit (eps::Edit::fadeOut, "FADE OUT");
    else if (id == "song") flip ("song", "SONG MODE"); else if (id == "click") flip ("click", "CLICK"); else if (id == "sync") flip ("sync", "HOST SYNC"); else if (id == "fxon") flip ("fxon", "EFFECTS"); else if (id == "hd") { flip ("hd", "HD ENGINE"); if (proc.raw ("hd") < 0.5f) proc.say ("EPS ENGINE - 13/20 VOICES"); }
    else if (id == "seqdn" || id == "sequp") { const int s = ((int) proc.raw ("sequence") - 1 + (id == "sequp" ? 1 : 15)) % 16; proc.set ("sequence", (float) s + 1); proc.say ("SEQ" + String (s + 1).paddedLeft ('0', 2) + " " + String (proc.bank()->seq[(size_t) s].name)); }
    else if (id == "erase") { const int s = (int) proc.raw ("sequence") - 1; proc.editBank ([&] (auto& b) { return std::erase_if (b.seq[(size_t) s].events, [&] (auto& ev) { return ev.track == t; }) > 0; }); proc.say ("TRACK " + String (t + 1) + " ERASED - UNDO BRINGS IT BACK"); }
    else if (id == "bus") { const auto n = EpsProcessor::tid ("bus", t); proc.set (n, (float) (((int) proc.raw (n) + 1) % 4)); } else if (id == "patch") proc.set ("patch", (float) (((int) proc.raw ("patch") + 1) % 4)); else if (id == "patch0" || id == "patch1") proc.set ("patch", (float) ((int) proc.raw ("patch") ^ (id == "patch0" ? 1 : 2)));
    else if (id == "open" || id == "LOAD") browse(); else if (id == "save") { String err; const bool ok = proc.saveUser (err); report (ok, err); } else if (id == "new") proc.newInstrument(); else if (id == "undo") proc.undo(); else if (id == "prev") proc.step (-1); else if (id == "next") proc.step (1);
    else if (id == "edit" || id == "EDIT") showPage (page == editing ? perform : editing); else if (id == "fxpage" || id == "EFFECTS") showPage (page == effects ? perform : effects); else if (id == "util" || id == "COMMAND") showPage (page == utilities ? perform : utilities);
    else if (id == "UP" || id == "YES") value (1); else if (id == "DOWN" || id == "NO") value (-1); else if (id == "LEFT" || id == "RIGHT") { const int n = (int) pg[(size_t) editPage].fields.size(); showPage (editing); field = (field + (id == "RIGHT" ? 1 : n - 1)) % n; }
    else if (id.length() == 2 && id[0] == 'T') { proc.set ("track", (float) id.substring (1).getIntValue()); const auto i = proc.instrument (proc.track() - 1); if (i != nullptr) proc.say ("TRK" + String (proc.track()) + " " + String (i->name)); face->repaint(); }
    else for (int i = 0; i < 10; ++i) if (id == pg[(size_t) i].name) showPage (editing, i);
}
bool EpsEditor::keyPressed (const KeyPress& k)
{
    if (k == KeyPress ('z', ModifierKeys::commandModifier, 0)) { proc.undo(); return true; } if (proc.wrapperType != AudioProcessor::wrapperType_Standalone) return false;      // in a host the space bar belongs to the host
    if (k == KeyPress::spaceKey) { proc.playButton(); return true; } return String ("awsedftgyhujkolp;").containsChar (k.getTextCharacter());
}
bool EpsEditor::keyStateChanged (bool)
{
    if (proc.wrapperType != AudioProcessor::wrapperType_Standalone) return false; static const char keys[] = "awsedftgyhujkolp;"; bool any = false;
    for (int i = 0; i < 17; ++i) { const bool d = KeyPress::isKeyCurrentlyDown (keys[i]) && ! ModifierKeys::currentModifiers.isCommandDown(); auto& t = typed[(size_t) i]; if (d && t < 0) { t = 60 + i; proc.engine.uiNote (proc.track() - 1, t, 100); any = true; } else if (! d && t >= 0) { proc.engine.uiNote (proc.track() - 1, t, 0); t = -1; any = true; } } return any;
}
