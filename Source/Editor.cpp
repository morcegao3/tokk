#include "Editor.h"
#include <BinaryData.h>
using namespace juce;

namespace ui
{
static Typeface::Ptr face (bool bold)
{
    static Typeface::Ptr medium = Typeface::createSystemTypefaceFor (BinaryData::BarlowMedium_ttf, BinaryData::BarlowMedium_ttfSize), semi = Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiBold_ttf, BinaryData::BarlowSemiBold_ttfSize);
    return bold ? semi : medium;
}
Font font (float size, bool bold) { return Font (FontOptions (face (bold)).withHeight (size * 1.2f)); }
static String noteName (int n) { return MidiMessage::getMidiNoteName (n, true, true, 5); }   // FL counts C5 as middle C
static float value (TokkProcessor& p, const String& id) { return p.state.getRawParameterValue (id)->load(); }
static String shown (TokkProcessor& p, const String& id) { return p.state.getParameter (id)->getCurrentValueAsText(); }

Look::Look()
{
    setColour (PopupMenu::backgroundColourId, Colour (0xff1b1a21)); setColour (PopupMenu::textColourId, ink); setColour (PopupMenu::highlightedBackgroundColourId, violet); setColour (PopupMenu::highlightedTextColourId, Colour (0xff100620)); setColour (PopupMenu::headerTextColourId, dim);
    setColour (ComboBox::textColourId, violet); setColour (Label::textColourId, violet); setColour (TextEditor::backgroundColourId, screen); setColour (TextEditor::outlineColourId, violet); setColour (TextEditor::focusedOutlineColourId, violet); setColour (TextEditor::textColourId, Colours::white);
}
Typeface::Ptr Look::getTypefaceForFont (const Font& f) { return f.getTypefaceName() == Font::getDefaultSansSerifFontName() ? face (f.isBold()) : LookAndFeel_V4::getTypefaceForFont (f); }

void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto b = Rectangle<int> (x, y, w, h).toFloat(); const float d = jmin (b.getWidth(), b.getHeight()), u = d / 100; const auto c = b.getCentre(); const float ang = a0 + pos * (a1 - a0);
    Path track, val; track.addCentredArc (c.x, c.y, 46 * u, 46 * u, 0, a0, a1, true); g.setColour (Colour (0xff17161c)); g.strokePath (track, PathStrokeType (5 * u));
    if (pos > 0.004f) { val.addCentredArc (c.x, c.y, 46 * u, 46 * u, 0, a0, ang, true); g.setColour (s.findColour (Slider::rotarySliderFillColourId)); g.strokePath (val, PathStrokeType (5 * u)); }
    auto disc = [&] (float r, float oy = 0) { return Rectangle<float> (2 * r * u, 2 * r * u).withCentre ({ c.x, c.y + oy * u }); };
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (disc (38, 3));
    ColourGradient rim (Colour (0xff6a6877), c.x, c.y - 36 * u, Colour (0xff0e0d12), c.x, c.y + 36 * u, false); rim.addColour (0.5, Colour (0xff2a2931)); g.setGradientFill (rim); g.fillEllipse (disc (36));
    g.setColour (Colours::black.withAlpha (0.55f)); for (int i = 0; i < 32; ++i) { const float t = (float) i / 32 * MathConstants<float>::twoPi; g.drawLine (Line<float> (c.getPointOnCircumference (31 * u, t), c.getPointOnCircumference (36 * u, t)), 1.6f * u); }
    g.setGradientFill (ColourGradient (Colour (0xff474553), c.x, c.y - 28 * u, Colour (0xff25242c), c.x, c.y + 28 * u, false)); g.fillEllipse (disc (28));
    g.setColour (Colours::white); g.drawLine (Line<float> (c.getPointOnCircumference (14 * u, ang), c.getPointOnCircumference (33 * u, ang)), 5 * u);
}
void Look::drawToggleButton (Graphics& g, ToggleButton& b, bool, bool)
{
    const auto r = b.getLocalBounds().toFloat().withSizeKeepingCentre (10, 10); g.setColour (Colour (0xff55535f)); g.fillRect (r.expanded (1)); g.setColour (b.getToggleState() ? b.findColour (ToggleButton::tickColourId) : Colours::black); g.fillRect (r);
}
void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    g.setColour (screen); g.fillRect (0, 0, w, h); Path p; const float cx = (float) w - 11, cy = (float) h / 2; p.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3); g.setColour (dim); g.fillPath (p);
}

Knob::Knob (TokkProcessor& p, const String& id, const String& name, Colour c, bool big) : title (name), large (big), link (p.state, id, dial)
{
    dial.setSliderStyle (Slider::RotaryVerticalDrag); dial.setTextBoxStyle (Slider::NoTextBox, true, 0, 0); dial.setColour (Slider::rotarySliderFillColourId, c); dial.setMouseDragSensitivity (180);
    auto* param = p.state.getParameter (id); dial.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue())); dial.setTitle (param->getName (64));
    dial.onValueChange = [this] { repaint(); if (dial.isMouseButtonDown() && onTouch) onTouch (dial.getTitle() + "   " + dial.getTextFromValue (dial.getValue())); };
    dial.menu = [this] { showMenu(); }; addAndMakeVisible (dial);
    addChildComponent (entry); entry.setFont (font (15)); entry.setJustification (Justification::centred);
    auto done = [this] (bool ok) { if (! entry.isVisible()) return; const auto t = entry.getText(); entry.setVisible (false); if (ok && t.containsAnyOf ("0123456789")) dial.setValue (t.replaceCharacter (',', '.').getDoubleValue(), sendNotificationSync); };
    entry.onReturnKey = [done] { done (true); }; entry.onFocusLost = [done] { done (true); }; entry.onEscapeKey = [done] { done (false); };
}
void Knob::mouseDown (const MouseEvent& e) { if (e.mods.isPopupMenu()) showMenu(); }
void Knob::showMenu()
{
    PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader (dial.getTitle());
    m.addItem ("Enter value...", [this] { entry.setText (String (dial.getValue()), false); entry.setVisible (true); entry.toFront (true); entry.selectAll(); entry.grabKeyboardFocus(); });
    m.addItem ("Reset", [this] { dial.setValue (dial.getDoubleClickReturnValue(), sendNotificationSync); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (dial));
}
void Knob::resized() { auto b = getLocalBounds(); if (getHeight() < 60) { dial.setBounds (0, (getHeight() - 42) / 2, 42, 42); entry.setBounds (b.withTrimmedLeft (40).withSizeKeepingCentre (getWidth() - 42, 22)); return; } const int d = large ? 56 : 44; dial.setBounds (b.removeFromTop (getHeight() - 35).withSizeKeepingCentre (d, d).withBottomY (getHeight() - 34)); entry.setBounds (getLocalBounds().removeFromBottom (22)); }
void Knob::paint (Graphics& g)
{
    auto b = getLocalBounds().removeFromBottom (33); g.setFont (font (13.5f));
    if (getHeight() < 60) { b = getLocalBounds().withTrimmedLeft (47).withSizeKeepingCentre (getWidth() - 47, 32); g.setColour (dim); g.drawText (title, b.removeFromTop (16), Justification::centredLeft); g.setColour (ink); g.drawText (dial.getTextFromValue (dial.getValue()), b, Justification::centredLeft); return; }
    g.setColour (dim); g.drawText (title, b.removeFromTop (16), Justification::centred); g.setColour (ink); g.drawText (dial.getTextFromValue (dial.getValue()), b.removeFromTop (16), Justification::centred); }

void Preview::update (const TokkProcessor& proc, int note)
{
    const auto kick = proc.getKick(); const auto p = proc.readParams(); l.clear(); r.clear(); spectrum.fill (0);
    windowMs = 2600; for (double w : { 500.0, 1000.0, 1600.0 }) if (p.length * 1.04 <= w) { windowMs = w; break; }
    if (kick == nullptr) return;
    const int n = (int) (p.length / 1000 * tokk::kSampleRate) + 64; l.assign ((size_t) n, 0); r = l;
    tokk::Voice v; tokk::Bus bus; v.start (kick, note, 1, tokk::kSampleRate, p); v.render (l.data(), r.data(), n, p, proc.bpm); bus.process (l.data(), r.data(), n, p, tokk::kSampleRate);
    static dsp::FFT fft (12); std::vector<float> buf (8192, 0.0f); const int from = (int) (p.tailStart / 1000 * tokk::kSampleRate);
    for (int i = 0; i < 4096; ++i) buf[(size_t) i] = (from + i < n ? l[(size_t) (from + i)] : 0) * (float) (0.5 - 0.5 * std::cos (tokk::kTau * i / 4096));
    fft.performFrequencyOnlyForwardTransform (buf.data()); const double hz = tokk::kSampleRate / 4096;
    for (size_t b = 0; b < 64; ++b)
    {
        const int a = (int) std::round (xToHz ((double) b / 64) / hz), z = jmax (a, (int) (xToHz ((double) (b + 1) / 64) / hz)); float m = 0; for (int i = a; i <= z; ++i) m = jmax (m, buf[(size_t) i]);
        spectrum[b] = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (m / 1024.0f, -120.0f) + 72) / 66);
    }
}

void WaveView::retarget()
{
    const auto n = (size_t) getWidth(); if (n == 0) return; toLo.assign (n, 0); toHi.assign (n, 0); if (lo.size() != n) { lo.assign (n, 0); hi.assign (n, 0); }
    const double step = preview.windowMs / 1000 * tokk::kSampleRate / (double) n;
    for (size_t x = 0; x < n; ++x) for (size_t i = (size_t) ((double) x * step); i < (size_t) ((double) (x + 1) * step) && i < preview.l.size(); ++i) { toLo[x] = jmin (toLo[x], preview.l[i]); toHi[x] = jmax (toHi[x], preview.l[i]); }
}
bool WaveView::animate()
{
    bool busy = false; for (size_t i = 0; i < lo.size() && i < toLo.size(); ++i) { const float a = toLo[i] - lo[i], b = toHi[i] - hi[i]; if (std::abs (a) + std::abs (b) > 0.002f) busy = true; lo[i] += a * 0.35f; hi[i] += b * 0.35f; }
    const double ms = proc.playMs; if (! approximatelyEqual (ms, playhead)) { playhead = ms; busy = true; } if (busy) repaint(); return busy;
}
void WaveView::paint (Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(), top = 20, bot = h - 19, m = (top + bot) / 2, A = (bot - top) / 2 - 3; g.fillAll (screen); g.setColour (Colour (0xff16151c)); g.fillRect (0.0f, 0.0f, w, top - 1); g.fillRect (0.0f, bot + 1, w, h);
    const auto p = proc.readParams(); const double q = 15000.0 / proc.bpm; g.setFont (font (13));
    for (int i = 0; i * q < preview.windowMs; ++i) { const float x = xFor (i * q); g.setColour (i % 4 ? gridCol : Colour (0xff3b3947)); g.fillRect (x, top, 1.0f, bot - top); if (i > 0 && x < w - 130 && (xFor (q) > 44 || i % 2 == 0)) { g.setColour (Colour (0xff8d8a9c)); g.drawText (String (i) + "/16", Rectangle<float> (x + 3, bot + 1, 44, 17), Justification::centredLeft); } }
    if (proc.getKick() == nullptr) { g.setColour (dim); g.setFont (font (20)); g.drawText ("Drop a finished kick here, or click to choose one", Rectangle<float> (0, top, w, bot - top), Justification::centred); return; }
    const float xg = xFor (p.tailStart), xl = xFor (p.length); Path shape; for (size_t i = 0; i < hi.size(); ++i) { const float y = m - hi[i] * A - 0.5f; if (i == 0) shape.startNewSubPath (0, y); else shape.lineTo ((float) i, y); } for (size_t i = lo.size(); i-- > 0;) shape.lineTo ((float) i, m - lo[i] * A + 0.5f); shape.closeSubPath();
    for (int s = 0; s < 2; ++s) { Graphics::ScopedSaveState save (g); g.reduceClipRegion ((s ? Rectangle<float> (xg, top, w - xg, bot - top) : Rectangle<float> (0, top, xg, bot - top)).toNearestInt()); g.setColour ((s ? violet : cyan).withAlpha (0.42f)); g.fillPath (shape); g.setColour (s ? violet : cyan); g.strokePath (shape, PathStrokeType (1)); }
    if (p.gateOn && p.gateDepth > 0) { const double c = 60000.0 / proc.bpm / p.gateRate; g.setColour (cyan); for (int i = 0; i * c < p.length; ++i) { const double a = jmax (i * c, p.tailStart), b = jmin (p.length, i * c + c * p.gateWidth / 100); if (b > a) g.fillRect (xFor (a), bot - 2, xFor (b) - xFor (a), 3.0f); } }
    auto flag = [&] (float x, Colour c, const String& t, bool left) { const float tw = GlyphArrangement::getStringWidth (font (13), t) + 12; const auto r = Rectangle<float> (left ? x - tw : x, 1, tw, top - 3); g.setColour (c); g.fillRect (x - 0.5f, 0.0f, 1.0f, bot); g.fillRect (r); g.setColour (screen); g.drawText (t, r, Justification::centred); };
    flag (xg, cyan, "Tail " + shown (proc, "gap"), false); flag (xl, violet, "End " + shown (proc, "len"), true);
    const int n = proc.lastNote; const auto k = proc.getKick(); g.setColour (ink); g.drawText (k->hz > 0 ? noteName (n) + "    sample " + String (k->hz, 1) + " Hz" : noteName (n) + "    pitch not found, use Tune", Rectangle<float> (w - 210, bot + 1, 202, 17), Justification::centredRight);
    if (playhead >= 0 && playhead < p.length) { g.setColour (Colours::white); g.fillRect (xFor (playhead), top, 1.0f, bot - top); }
}
int WaveView::hit (Point<float> pt) const
{
    if (proc.getKick() == nullptr) return 0; const auto p = proc.readParams(); const float g = xFor (p.tailStart), l = xFor (p.length); const bool f = pt.y < 20;
    if (std::abs (pt.x - g) < 7 || (f && pt.x > g && pt.x < g + 76)) return 1; if (std::abs (pt.x - l) < 7 || (f && pt.x < l && pt.x > l - 84)) return 2; return 0;
}
void WaveView::mouseMove (const MouseEvent& e) { setMouseCursor (hit (e.position) ? MouseCursor::LeftRightResizeCursor : MouseCursor::PointingHandCursor); }
void WaveView::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; } drag = hit (e.position);
    if (drag) { const auto* id = drag == 1 ? "gap" : "len"; grab = e.position.x - xFor (value (proc, id)); proc.state.getParameter (id)->beginChangeGesture(); }
}
void WaveView::mouseDrag (const MouseEvent& e) { if (drag) { auto* p = proc.state.getParameter (drag == 1 ? "gap" : "len"); p->setValueNotifyingHost (p->convertTo0to1 ((float) ((e.position.x - grab) / (float) getWidth() * preview.windowMs))); } }
void WaveView::mouseUp (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return; if (drag) { proc.state.getParameter (drag == 1 ? "gap" : "len")->endChangeGesture(); drag = 0; }
    else if (proc.getKick() == nullptr) { if (onLoad) onLoad(); return; } proc.preview (proc.lastNote);
}

Point<float> EqView::node (int i) const { const String n (i + 1); return { Preview::hzToX (value (proc, "ef" + n)) * (float) getWidth(), plotHeight() / 2 - value (proc, "eg" + n) / 15 * (plotHeight() / 2 - 10) }; }
int EqView::nearest (Point<float> p) const { int b = -1; float m = 20; for (int i = 0; i < 4; ++i) if (const float d = node (i).getDistanceFrom (p); d < m) { m = d; b = i; } return b; }
void EqView::tell (int i) { const String n (i + 1); if (onTouch) onTouch ("EQ " + n + "   " + shown (proc, "ef" + n) + "   " + shown (proc, "eg" + n) + (i == 1 || i == 2 ? "   Q " + shown (proc, "eq" + n) : String())); }
void EqView::paint (Graphics& g)
{
    const float w = (float) getWidth(), H = plotHeight(); g.fillAll (screen); g.setColour (Colour (0xff16151c)); g.fillRect (0.0f, H + 1, w, 20.0f); g.setFont (font (13));
    for (int f : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 }) { const float x = Preview::hzToX (f) * w; g.setColour (gridCol); g.fillRect (x, 0.0f, 1.0f, H); if (f == 100 || f == 1000 || f == 10000) { g.setColour (Colour (0xff8d8a9c)); g.drawText (f < 1000 ? String (f) : String (f / 1000) + "k", Rectangle<float> (x - 20, H + 1, 40, 17), Justification::centred); } }
    for (float y : { 0.25f, 0.5f, 0.75f }) { g.setColour (gridCol); g.fillRect (0.0f, H * y, w, 1.0f); }
    Path s; for (size_t b = 0; b < 64; ++b) { const float x = (float) b / 63 * w, y = H - preview.spectrum[b] * (H - 6); if (b == 0) s.startNewSubPath (x, y); else s.lineTo (x, y); } g.setColour (green); g.strokePath (s, PathStrokeType (1.3f)); s.lineTo (w, H); s.lineTo (0, H); s.closeSubPath(); g.setColour (green.withAlpha (0.2f)); g.fillPath (s);
    const auto p = proc.readParams(); std::array<tokk::Biquad, 4> bands; for (int i = 0; i < 4; ++i) tokk::Bus::setBand (bands[(size_t) i], i, p, 44100);
    Path c; for (float x = 0; x <= w; x += 2) { double db = 0; for (auto& b : bands) db += b.magDb (Preview::xToHz (x / w), 44100); const float y = H / 2 - (float) jlimit (-15.0, 15.0, db) / 15 * (H / 2 - 10); if (x <= 0) c.startNewSubPath (x, y); else c.lineTo (x, y); }
    const float alpha = p.eqOn ? 1.0f : 0.35f; g.setColour (violet.withAlpha (alpha)); g.strokePath (c, PathStrokeType (1.8f));
    for (int i = 0; i < 4; ++i) { const auto r = Rectangle<float> (17, 17).withCentre (node (i)); g.setColour ((i == hover || i == drag ? Colours::white : violet).withAlpha (alpha)); g.fillEllipse (r); g.setColour (screen); g.setFont (font (13, true)); g.drawText (String (i + 1), r, Justification::centred); }
}
void EqView::mouseMove (const MouseEvent& e) { const int n = nearest (e.position); if (n != hover) { hover = n; setMouseCursor (n >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor); repaint(); } }
void EqView::mouseDown (const MouseEvent& e) { if (e.mods.isPopupMenu()) return; drag = nearest (e.position); if (drag < 0) return; const String n (drag + 1); if (value (proc, "oE") < 0.5f) proc.setParam ("oE", 1); for (auto* id : { "ef", "eg" }) proc.state.getParameter (id + n)->beginChangeGesture(); }
void EqView::mouseDrag (const MouseEvent& e) { if (drag < 0) return; const String n (drag + 1); auto *f = proc.state.getParameter ("ef" + n), *q = proc.state.getParameter ("eg" + n); f->setValueNotifyingHost (f->convertTo0to1 ((float) Preview::xToHz (jlimit (0.0f, 1.0f, e.position.x / (float) getWidth())))); q->setValueNotifyingHost (q->convertTo0to1 ((plotHeight() / 2 - e.position.y) / (plotHeight() / 2 - 10) * 15)); tell (drag); repaint(); }
void EqView::mouseUp (const MouseEvent&) { if (drag < 0) return; const String n (drag + 1); for (auto* id : { "ef", "eg" }) proc.state.getParameter (id + n)->endChangeGesture(); drag = -1; repaint(); }
void EqView::mouseDoubleClick (const MouseEvent& e) { const int i = nearest (e.position); if (i >= 0) { proc.setParam ("eg" + String (i + 1), 0); tell (i); repaint(); } }
void EqView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& d) { const int i = nearest (e.position); if (i != 1 && i != 2) return; auto* q = proc.state.getParameter ("eq" + String (i + 1)); q->beginChangeGesture(); q->setValueNotifyingHost (jlimit (0.0f, 1.0f, q->getValue() + (d.deltaY > 0 ? 0.04f : -0.04f))); q->endChangeGesture(); tell (i); repaint(); }

void Curve::paint (Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(); const auto i = (size_t) index; const auto p = proc.readParams(); g.fillAll (screen); g.setColour (gridCol); for (int k = 1; k < 4; ++k) { g.fillRect (w * (float) k / 4, 0.0f, 1.0f, h); g.fillRect (0.0f, h * (float) k / 4, w, 1.0f); }
    const float fx = proc.state.getParameter ("f" + String (index + 1))->getValue(), a = p.distOn[i] && p.distMix > 0 ? 1.0f : 0.4f; const double gain = tokk::driveGain (p.drive[i]) * (index == 0 ? 1.0 : 0.41); Path bell, c;
    for (float x = 0; x <= w; ++x)
    {
        const float yb = h - 3 - jmax (0.0f, 0.1f + (float) p.boost[i] / 48) * h * std::exp (-std::pow ((x / w - fx) / 0.13f, 2.0f)), yc = h / 2 - (float) jlimit (-1.1, 1.1, tokk::shape (p.distType[i], (x / w * 2 - 1) * gain)) * h * 0.38f;
        if (x <= 0) { bell.startNewSubPath (x, yb); c.startNewSubPath (x, yc); } else { bell.lineTo (x, yb); c.lineTo (x, yc); }
    }
    g.setColour (Colour (0xff6f6c80).withAlpha (a)); g.strokePath (bell, PathStrokeType (1.2f)); g.setColour (violet.withAlpha (a)); g.strokePath (c, PathStrokeType (1.6f));
}
} // namespace ui

using namespace ui;
struct Module { const char* title; int x, y, w, h; };
static constexpr Module kModules[] { { "Punch", 0, 245, 196, 113 }, { "Tail", 197, 245, 325, 113 }, { "Tail gate", 523, 245, 252, 113 }, { "Master", 776, 245, 204, 113 }, { "Dist 1", 0, 359, 326, 123 }, { "Dist 2", 327, 359, 326, 123 }, { "Dist 3", 654, 359, 326, 123 } };

TokkEditor::TokkEditor (TokkProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look); addAndMakeVisible (panel); panel.setBounds (0, 0, W, H);
    panel.addAndMakeVisible (wave); wave.setBounds (0, 54, 640, 190); panel.addAndMakeVisible (eq); eq.setBounds (641, 81, W - 641, 163);
    wave.onLoad = [this] { browse(); }; wave.onMenu = [this] { showMenu(); }; eq.onTouch = [this] (const String& s) { say (s); };
    auto row = [this] (const Module& m, int from, std::initializer_list<std::tuple<const char*, const char*, bool>> ks, Colour c) { const int n = (int) ks.size(), w = (m.w - from) / n; int i = 0; for (auto& [id, name, big] : ks) knob (id, name, c, { m.x + from + w * i++, m.y + 28, w, m.h - 31 }, big); };
    row (kModules[0], 0, { { "pl", "Level", false }, { "pt", "Tune", false }, { "pg", "Pogo", false } }, cyan);
    row (kModules[1], 0, { { "tl", "Level", false }, { "gap", "Start", false }, { "len", "Length", false }, { "tt", "Tune", false }, { "bend", "Drop", false } }, violet);
    row (kModules[2], 0, { { "gt", "Depth", false }, { "gr", "Rate", false }, { "gw", "Width", false }, { "gp", "Step", false } }, cyan); led ("oG", cyan, 523, 245);
    row (kModules[3], 0, { { "dm", "Dist mix", false }, { "br", "Tone", false }, { "cl", "Clip", false } }, green);
    for (int i = 0; i < 3; ++i)
    {
        const auto& m = kModules[4 + i]; const String n (i + 1); led ("o" + n, violet, m.x, m.y);
        auto* t = types.add (new ComboBox()); t->addItemList (TokkProcessor::distNames(), 1); t->setTitle ("Dist " + n + " type"); panel.addAndMakeVisible (t); t->setBounds (m.x + 88, m.y + 3, 130, 22); typeLinks.add (new AudioProcessorValueTreeState::ComboBoxAttachment (proc.state, "y" + n, *t));
        auto* c = curves.add (new Curve (proc, i)); panel.addAndMakeVisible (c); c->setBounds (m.x, m.y + 28, 112, m.h - 28);
        const String d ("d" + n), f ("f" + n), q ("q" + n); row (m, 114, { { d.toRawUTF8(), "Drive", true }, { f.toRawUTF8(), "Freq", false }, { q.toRawUTF8(), "Boost", false } }, violet);
    }
    led ("oE", green, 641, 54);
    auto& out = knob ("vol", "Output", violet, { 786, 0, 92, 54 }); ignoreUnused (out);
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) W / H); setResizeLimits (W * 7 / 10, H * 7 / 10, W * 2, H * 2); setSize (W, H); say ({}); startTimerHz (40);
}
TokkEditor::~TokkEditor() { stopTimer(); setLookAndFeel (nullptr); }
Knob& TokkEditor::knob (const String& id, const String& name, Colour c, Rectangle<int> r, bool big) { auto* k = knobs.add (new Knob (proc, id, name, c, big)); k->onTouch = [this] (const String& s) { say (s); }; panel.addAndMakeVisible (k); k->setBounds (r); return *k; }
void TokkEditor::led (const String& id, Colour c, int x, int y) { auto* b = leds.add (new ToggleButton()); b->setColour (ToggleButton::tickColourId, c); b->setTitle (proc.state.getParameter (id)->getName (32)); b->setTooltip ("On / off"); panel.addAndMakeVisible (b); b->setBounds (x, y, 30, 27); ledLinks.add (new AudioProcessorValueTreeState::ButtonAttachment (proc.state, id, *b)); }
void TokkEditor::resized() { panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) W)); }
void TokkEditor::say (const String& s) { message = s; panel.repaint (0, 0, W, 54); }

void TokkEditor::paintPanel (Graphics& g)
{
    g.fillAll (Colours::black); g.setGradientFill (ColourGradient (Colour (0xff383743), 0, 0, Colour (0xff26252e), 0, 54, false)); g.fillRect (0, 0, W, 53); g.setColour (Colours::white.withAlpha (0.1f)); g.fillRect (0, 0, W, 1);
    g.setColour (ink); g.setFont (font (30, true)); g.drawText ("TOKK", 14, 6, 100, 30, Justification::centredLeft); g.setFont (font (13)); g.setColour (dim); g.drawText ("Kick sampler", 15, 33, 100, 15, Justification::centredLeft);
    const Rectangle<int> lcd (130, 6, 644, 42); g.setColour (screen); g.fillRect (lcd); g.setFont (font (19)); g.setColour (Colour (0xffcdb2ff)); g.drawText (proc.getKick() ? proc.getKickName() : "No kick loaded", lcd.withHeight (24).reduced (10, 0), Justification::centred);
    g.setFont (font (13.5f)); g.setColour (dim); g.drawText (message.isNotEmpty() ? message : "Click here for the menu", lcd.withTrimmedTop (23).reduced (10, 0), Justification::centred);
    g.setColour (screen); g.fillRect (880, 6, 26, 42); const float db = Decibels::gainToDecibels (meter, -60.0f); for (int i = 0; i < 14; ++i) { const float v = -36 + 36 * (float) (i + 1) / 14; g.setColour ((i > 12 ? red : i > 9 ? Colour (0xffe8d44f) : green).withAlpha (db >= v - 2.6f ? 1.0f : 0.13f)); g.fillRect (884, 44 - i * 3 - 2, 8, 2); g.fillRect (894, 44 - i * 3 - 2, 8, 2); }
    g.setColour (dim); for (int i = 0; i < 3; ++i) g.fillRect (930, 19 + i * 7, 20, 2);
    g.setColour (strip); g.fillRect (641, 54, W - 641, 27); g.setColour (ink); g.setFont (font (15, true)); g.drawText ("EQ", 673, 54, 60, 27, Justification::centredLeft);
    for (auto& m : kModules)
    {
        g.setGradientFill (ColourGradient (modTop, 0, (float) m.y + 28, modBottom, 0, (float) (m.y + m.h), false)); g.fillRect (m.x, m.y, m.w, m.h); g.setColour (strip); g.fillRect (m.x, m.y, m.w, 28);
        const bool lit = String (m.title).startsWith ("Dist") || m.x == 523; g.setColour (ink); g.setFont (font (15, true)); g.drawText (m.title, m.x + (lit ? 32 : 12), m.y, 100, 28, Justification::centredLeft);
    }
}
void TokkEditor::panelClick (const MouseEvent& e) { if (e.position.y < 54 && ((e.position.x > 130 && e.position.x < 774) || e.position.x > 912)) showMenu(); }
void TokkEditor::showMenu()
{
    const bool has = proc.getKick() != nullptr; PopupMenu m; m.setLookAndFeel (&look); m.addItem ("Load kick...", [this] { browse(); }); m.addItem ("Find tail start", has, false, [this] { proc.findTail(); }); m.addSeparator(); m.addItem ("Play", has, false, [this] { proc.preview (proc.lastNote); }); m.addItem ("Reset sound", [this] { proc.resetSound(); say ("All controls back to default"); });
    m.addSeparator(); m.addItem ("Tokk " JucePlugin_VersionString, false, false, nullptr); m.showMenuAsync (PopupMenu::Options().withMousePosition());
}
void TokkEditor::browse() { chooser = std::make_unique<FileChooser> ("Load a kick", File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { if (c.getResult().existsAsFile()) load (c.getResult()); }); }
void TokkEditor::filesDropped (const StringArray& f, int, int) { over = false; panel.repaint(); load (File (f[0])); }
void TokkEditor::load (const File& f)
{
    if (! proc.loadKick (f)) { say ("Could not read that file"); return; } const auto k = proc.getKick();
    say (k->hz > 0 ? String (k->hz, 1) + " Hz, tail starts at " + String (roundToInt (k->start)) + " ms" : String ("Pitch not found: set it by ear with Tail Tune")); proc.preview (proc.lastNote);
}
void TokkEditor::timerCallback()
{
    std::vector<float> now; for (auto* p : proc.getParameters()) now.push_back (p->getValue()); now.push_back ((float) proc.bpm); const int kv = proc.kickVersion, note = proc.lastNote;
    if (now != seen || kv != seenKick || note != seenNote) { const bool k = kv != seenKick; seen = std::move (now); seenKick = kv; seenNote = note; const double w = preview.windowMs; preview.update (proc, note); if (wave.dragging()) preview.windowMs = w; wave.retarget(); wave.repaint(); eq.repaint(); for (auto* c : curves) c->repaint(); if (k) panel.repaint(); }
    wave.animate(); const float m = jmax (proc.level.exchange (0), meter * 0.88f); if (std::abs (m - meter) > 0.0005f) { meter = m < 0.001f ? 0 : m; panel.repaint (880, 0, 26, 54); }
}
