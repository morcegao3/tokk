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
    const auto k = proc.rendered (note); const double len = proc.value ("len"); spectrum.fill (0); windowMs = 2600; for (double w : { 500.0, 1000.0, 1600.0 }) if (len * 1.04 <= w) { windowMs = w; break; }
    if (! k) { l.clear(); r.clear(); return; } l = k->l; r = k->r; const int n = (int) l.size();
    static dsp::FFT fft (12); std::vector<float> buf (8192, 0.0f); const int from = (int) (proc.value ("tst") * 44.1);
    for (int i = 0; i < 4096; ++i) buf[(size_t) i] = (from + i < n ? l[(size_t) (from + i)] : 0) * (float) (0.5 - 0.5 * std::cos (tokk::kTau * i / 4096));
    fft.performFrequencyOnlyForwardTransform (buf.data()); const double hz = tokk::kSampleRate / 4096;
    for (size_t b = 0; b < 64; ++b) { const int a = (int) std::round (xToHz ((double) b / 64) / hz), z = jmax (a, (int) (xToHz ((double) (b + 1) / 64) / hz)); float m = 0; for (int i = a; i <= z; ++i) m = jmax (m, buf[(size_t) i]); spectrum[b] = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (m / 1024.0f, -120.0f) + 72) / 66); }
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
    const double q = 15000.0 / proc.bpm, start = value (proc, "tst"), len = value (proc, "len"); g.setFont (font (13));
    for (int i = 0; i * q < preview.windowMs; ++i) { const float x = xFor (i * q); g.setColour (i % 4 ? gridCol : Colour (0xff3b3947)); g.fillRect (x, top, 1.0f, bot - top); if (i > 0 && x < w - 100 && (xFor (q) > 44 || i % 2 == 0)) { g.setColour (Colour (0xff8d8a9c)); g.drawText (String (i) + "/16", Rectangle<float> (x + 3, bot + 1, 44, 17), Justification::centredLeft); } }
    const float xg = xFor (start), xl = xFor (len); Path shape; for (size_t i = 0; i < hi.size(); ++i) { const float y = m - hi[i] * A - 0.5f; if (i == 0) shape.startNewSubPath (0, y); else shape.lineTo ((float) i, y); } for (size_t i = lo.size(); i-- > 0;) shape.lineTo ((float) i, m - lo[i] * A + 0.5f); shape.closeSubPath();
    for (int s = 0; s < 2; ++s) { Graphics::ScopedSaveState save (g); g.reduceClipRegion ((s ? Rectangle<float> (xg, top, w - xg, bot - top) : Rectangle<float> (0, top, xg, bot - top)).toNearestInt()); g.setColour ((s ? violet : cyan).withAlpha (0.42f)); g.fillPath (shape); g.setColour (s ? violet : cyan); g.strokePath (shape, PathStrokeType (1)); }
    auto flag = [&] (float x, Colour c, const String& t, bool left) { const float tw = GlyphArrangement::getStringWidth (font (13), t) + 12; const auto r = Rectangle<float> (left ? x - tw : x, 1, tw, top - 3); g.setColour (c); g.fillRect (x - 0.5f, 0.0f, 1.0f, bot); g.fillRect (r); g.setColour (screen); g.drawText (t, r, Justification::centred); };
    flag (xg, cyan, "Tail " + shown (proc, "tst"), false); flag (xl, violet, "End " + shown (proc, "len"), true);
    g.setColour (ink); g.drawText (noteName (proc.lastNote) + "   " + String (tokk::midiHz (TokkProcessor::renderNote (proc.lastNote)), 1) + " Hz", Rectangle<float> (w - 110, bot + 1, 102, 17), Justification::centredRight);
    if (playhead >= 0 && playhead < len) { g.setColour (Colours::white); g.fillRect (xFor (playhead), top, 1.0f, bot - top); }
}
int WaveView::hit (Point<float> pt) const
{
    const float g = xFor (value (proc, "tst")), l = xFor (value (proc, "len")); const bool f = pt.y < 20;
    if (std::abs (pt.x - g) < 7 || (f && pt.x > g && pt.x < g + 76)) return 1; if (std::abs (pt.x - l) < 7 || (f && pt.x < l && pt.x > l - 84)) return 2; return 0;
}
void WaveView::mouseMove (const MouseEvent& e) { setMouseCursor (hit (e.position) ? MouseCursor::LeftRightResizeCursor : MouseCursor::PointingHandCursor); }
void WaveView::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; } dragOut = false; drag = hit (e.position);
    if (drag) { const auto* id = drag == 1 ? "tst" : "len"; grab = e.position.x - xFor (value (proc, id)); proc.state.getParameter (id)->beginChangeGesture(); }
}
void WaveView::mouseDrag (const MouseEvent& e)
{
    if (! drag && ! dragOut && ! e.mods.isPopupMenu() && e.getDistanceFromDragStart() > 6)
    {
        const auto file = proc.wavForDrag(); if (file == File()) { if (onTouch) onTouch ("Could not write the WAV"); return; }
        dragOut = true; if (onTouch) onTouch ("Drop it in your DAW: " + file.getFileName());
        Component::SafePointer<WaveView> safe (this); if (! DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [safe] { if (safe) safe->dragEnded = Time::getMillisecondCounter(); })) dragOut = false;
        return;
    }
    if (drag) { auto* p = proc.state.getParameter (drag == 1 ? "tst" : "len"); p->setValueNotifyingHost (p->convertTo0to1 ((float) ((e.position.x - grab) / (float) getWidth() * preview.windowMs))); } }
void WaveView::mouseUp (const MouseEvent& e) { if (e.mods.isPopupMenu() || dragOut) { dragOut = false; return; } if (drag) { proc.state.getParameter (drag == 1 ? "tst" : "len")->endChangeGesture(); drag = 0; proc.previewWhenReady(); } else proc.preview (proc.lastNote); }

Point<float> EqView::node (int i) const { const String n (i + 1); return { Preview::hzToX (value (proc, "ef" + n)) * (float) getWidth(), plotHeight() / 2 - value (proc, "eg" + n) / 15 * (plotHeight() / 2 - 10) }; }
int EqView::nearest (Point<float> p) const { int b = -1; float m = 20; for (int i = 0; i < 4; ++i) if (const float d = node (i).getDistanceFrom (p); d < m) { m = d; b = i; } return b; }
void EqView::tell (int i) { const String n (i + 1); if (onTouch) onTouch ("EQ " + n + "   " + shown (proc, "ef" + n) + "   " + shown (proc, "eg" + n) + (i == 1 || i == 2 ? "   Q " + shown (proc, "eq" + n) : String())); }
void EqView::paint (Graphics& g)
{
    const float w = (float) getWidth(), H = plotHeight(); g.fillAll (screen); g.setColour (Colour (0xff16151c)); g.fillRect (0.0f, H + 1, w, 20.0f); g.setFont (font (13));
    for (int f : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 }) { const float x = Preview::hzToX (f) * w; g.setColour (gridCol); g.fillRect (x, 0.0f, 1.0f, H); if (f == 100 || f == 1000 || f == 10000) { g.setColour (Colour (0xff8d8a9c)); g.drawText (f < 1000 ? String (f) : String (f / 1000) + "k", Rectangle<float> (x - 20, H + 1, 40, 17), Justification::centred); } }
    for (float y : { 0.25f, 0.5f, 0.75f }) { g.setColour (gridCol); g.fillRect (0.0f, H * y, w, 1.0f); }
    Path s; for (size_t b = 0; b < 64; ++b) { const float x = (float) b / 63 * w, y = H - preview.spectrum[b] * (H - 6); if (b == 0) s.startNewSubPath (x, y); else s.lineTo (x, y); } g.setColour (green); g.strokePath (s, PathStrokeType (1.3f)); s.lineTo (w, H); s.lineTo (0, H); s.closeSubPath(); g.setColour (green.withAlpha (0.2f)); g.fillPath (s);
    const auto p = proc.model().bus; std::array<tokk::Biquad, 4> bands; for (int i = 0; i < 4; ++i) tokk::Bus::setBand (bands[(size_t) i], i, p, 44100);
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

float CurveView::yFor (const String& name) const { return 8 + (1 - proc.state.getParameter (name)->getValue()) * ((float) getHeight() - 16); }
void CurveView::paint (Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight(); g.fillAll (screen); g.setColour (gridCol); for (int i = 0; i < 5; ++i) g.fillRect (xFor (i), 0.0f, 1.0f, h); g.fillRect (0.0f, h / 2, w, 1.0f);
    for (int pass = 0; pass < 2; ++pass)
    {
        const bool mine = pass == 1, isPitch = mine == pitch; const String pre = isPitch ? "cp" : "cv"; const Colour c = (isPitch ? green : violet).withAlpha (mine ? 1.0f : 0.3f); Path p; for (int i = 0; i < 5; ++i) { const float y = yFor (pre + String (i + 1)); if (i == 0) p.startNewSubPath (0, y); p.lineTo (xFor (i), y); if (i == 4) p.lineTo (w, y); } g.setColour (c); g.strokePath (p, PathStrokeType (1.8f)); if (! mine) continue;
        for (int i = 0; i < 5; ++i) { g.setColour (i == drag ? Colours::white : c); g.fillEllipse (Rectangle<float> (11, 11).withCentre ({ xFor (i), yFor (pre + String (i + 1)) })); }
    }
}
void CurveView::mouseDown (const MouseEvent& e) { drag = nearest (e.position.x); proc.state.getParameter (id (drag))->beginChangeGesture(); mouseDrag (e); }
void CurveView::mouseDrag (const MouseEvent& e) { if (drag < 0) return; float v = jlimit (0.0f, 1.0f, 1 - (e.position.y - 8) / ((float) getHeight() - 16)); if (pitch && ! e.mods.isShiftDown()) v = (float) roundToInt (v * 24) / 24; proc.state.getParameter (id (drag))->setValueNotifyingHost (v); if (onTouch) onTouch ((pitch ? "Tail pitch  " : "Tail volume  ") + shown (proc, id (drag))); repaint(); }
void CurveView::mouseUp (const MouseEvent&) { if (drag >= 0) { proc.state.getParameter (id (drag))->endChangeGesture(); drag = -1; proc.previewWhenReady(); repaint(); } }
void CurveView::mouseDoubleClick (const MouseEvent& e) { proc.setParam (id (nearest (e.position.x)), pitch ? 0.0f : 100.0f); proc.previewWhenReady(); repaint(); }

static const Colour kLayerColours[] { cyan, Colour (0xffe8d44f), Colour (0xffff8a5b), violet, green };
Tile::Tile (TokkProcessor& p, int i) : level (p, "lv" + String (i), "Level", kLayerColours[i]), proc (p), layer (i), link (p.state, "on" + String (i), led)
{
    led.setColour (ToggleButton::tickColourId, kLayerColours[i]); led.setTitle (String (kLayerNames[i]) + " on"); addAndMakeVisible (led); addAndMakeVisible (level); setTitle (String (kLayerNames[i]) + " layer");
}
void Tile::resized() { led.setBounds (0, 0, 28, 26); level.setBounds (getWidth() - 88, 26, 88, 46); }
void Tile::paint (Graphics& g)
{
    const int w = getWidth(), h = getHeight(); g.setGradientFill (ColourGradient (selected ? Colour (0xff4c4a5c) : modTop, 0, 26, selected ? Colour (0xff3b3a48) : modBottom, 0, (float) h, false)); g.fillAll(); g.setColour (strip); g.fillRect (0, 0, w, 26);
    if (selected || over) { g.setColour (over ? green : kLayerColours[layer]); g.fillRect (0, h - 3, w, 3); }
    g.setColour (ink); g.setFont (font (15, true)); g.drawText (kLayerNames[layer], 28, 0, 70, 26, Justification::centredLeft);
    const bool lock = proc.locked (layer); Path body; body.addRectangle ((float) w - 19, 12.0f, 11.0f, 8.0f); Path arc; arc.addCentredArc ((float) w - 13.5f + (lock ? 0.0f : 4.0f), 12, 3.6f, 5, 0, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true); g.setColour (lock ? kLayerColours[layer] : Colour (0xff6d6a7c)); g.fillPath (body); g.strokePath (arc, PathStrokeType (1.6f));
    const auto dice = Rectangle<float> ((float) w - 44, 7, 13, 13); g.setColour (dim); g.drawRoundedRectangle (dice, 2, 1.4f); for (auto pt : { Point<float> (3.5f, 3.5f), { 6.5f, 6.5f }, { 9.5f, 9.5f } }) g.fillEllipse (Rectangle<float> (2.4f, 2.4f).withCentre (dice.getPosition() + pt));
    const auto& s = proc.slot (layer); g.setColour (value (proc, "on" + String (layer)) > 0.5f ? kLayerColours[layer] : Colour (0xff6d6a7c)); g.setFont (font (13.5f)); g.drawFittedText (s.sound ? Library::niceName (s.name) : String ("Synth"), 8, 29, w - 98, 18, Justification::centredLeft, 1, 0.8f);
    g.setColour (dim); for (int i = 0; i < 2; ++i) { Path t; const float x = 12.0f + (float) i * 20, y = (float) h - 12; if (i == 0) t.addTriangle (x + 4, y - 4, x + 4, y + 4, x - 2, y); else t.addTriangle (x - 2, y - 4, x - 2, y + 4, x + 4, y); g.fillPath (t); }
}
void Tile::mouseUp (const MouseEvent& e)
{
    if (onSelect) onSelect(); if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; }
    if (e.y < 26 && e.x > getWidth() - 26) { proc.setLocked (layer, ! proc.locked (layer)); repaint(); } else if (e.y < 26 && e.x > getWidth() - 50) { if (onDice) onDice(); } else if (e.y > getHeight() - 22 && e.x < 44) { if (onStep) onStep (e.x < 22 ? -1 : 1); } else if (e.y >= 26 && e.y < getHeight() - 22 && e.getNumberOfClicks() == 2 && onMenu) onMenu();
}

Browser::Browser (TokkProcessor& p) : proc (p)
{
    addAndMakeVisible (search); search.setFont (font (15)); search.setTextToShowWhenEmpty ("Search", dim); search.setColour (TextEditor::outlineColourId, Colour (0xff3a3945)); search.setTitle ("Search samples"); search.onTextChange = [this] { refresh(); }; search.onEscapeKey = [this] { search.clear(); refresh(); };
    addAndMakeVisible (list); list.setModel (this); list.setRowHeight (21); list.setColour (ListBox::backgroundColourId, screen); list.setTitle ("Samples");
}
void Browser::resized() { search.setBounds (6, 58, getWidth() - 12, 26); list.setBounds (0, 90, getWidth(), getHeight() - 90); }
void Browser::show (int l) { layer = l; refresh(); }
void Browser::refresh()
{
    shown.clear(); const auto words = StringArray::fromTokens (search.getText().toLowerCase(), " ", ""); const int want = Library::kindForLayer (layer), st = proc.style(); seen = proc.library->version;
    for (auto& i : proc.library->items()) { if (! (i.kind & want)) continue; if (st != Library::Any && i.style != st && (layer == 0 || layer == 3)) continue; const auto n = (i.file.getParentDirectory().getFileName() + " " + i.file.getFileName()).toLowerCase(); bool ok = true; for (auto& w : words) ok = ok && n.contains (w); if (ok) shown.push_back (i); }
    filling = true; list.updateContent(); int at = -1; for (size_t i = 0; i < shown.size(); ++i) if (shown[i].file == proc.slot (layer).file) at = (int) i; if (at >= 0) list.selectRow (at); else list.deselectAllRows(); filling = false; repaint(); list.repaint();
}
void Browser::paint (Graphics& g)
{
    g.fillAll (screen); g.setColour (strip); g.fillRect (0, 0, getWidth(), 54); g.setColour (ink); g.setFont (font (15, true)); g.drawText (String (kLayerNames[layer]) + " samples", 10, 4, getWidth() - 70, 22, Justification::centredLeft); g.setFont (font (13)); g.setColour (dim); g.drawText (String ((int) shown.size()), getWidth() - 70, 4, 60, 22, Justification::centredRight);
    const auto f = proc.library->getFolder(); g.setColour (violet); g.drawText (f.isDirectory() ? f.getFileName() + "  (change)" : String ("Choose your sample folder"), 10, 28, getWidth() - 20, 20, Justification::centredLeft);
    if (shown.empty()) { g.setColour (dim); g.setFont (font (14)); g.drawFittedText (proc.library->scanning() ? "Reading folder..." : ! f.isDirectory() ? "No folder yet. Generate uses the built-in synth until you choose one." : "Nothing here for this layer and style.", getLocalBounds().withTrimmedTop (110).withHeight (60).reduced (12, 0), Justification::centredTop, 3); }
}
void Browser::mouseUp (const MouseEvent& e) { if (e.y > 26 && e.y < 54 && onFolder) onFolder(); }
void Browser::paintListBoxItem (int row, Graphics& g, int w, int h, bool sel) { if (! isPositiveAndBelow (row, (int) shown.size())) return; const auto& i = shown[(size_t) row]; if (sel) { g.setColour (kLayerColours[layer]); g.fillRect (0, 0, w, h); } g.setColour (sel ? screen : ink); g.setFont (font (13.5f)); g.drawText (Library::niceName (i.file.getFileNameWithoutExtension()), 10, 0, i.kind == Library::Kick ? w - 70 : w - 16, h, Justification::centredLeft); if (i.kind == Library::Kick) { g.setColour (sel ? screen : dim); g.setFont (font (12.5f)); g.drawText ("full kick", w - 60, 0, 48, h, Justification::centredRight); } }
void Browser::selectedRowsChanged (int row) { if (! filling && isPositiveAndBelow (row, (int) shown.size()) && onPick) onPick (shown[(size_t) row].file); }
} // namespace ui

using namespace ui;
static constexpr int kTop = 54, kTiles = 245, kEdit = 318, kFx = 434, kLow = 544;

TokkEditor::TokkEditor (TokkProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look); addAndMakeVisible (panel); panel.setBounds (0, 0, W, H); auto touched = [this] (const String& s) { say (s); };
    panel.addAndMakeVisible (browser); browser.setBounds (0, kTop, 250, H - kTop); browser.onPick = [this] (const File& f) { result (proc.loadLayer (current, f)); }; browser.onFolder = [this] { chooser = std::make_unique<FileChooser> ("Choose the folder with your kicks and samples", proc.library->getFolder()); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this] (const FileChooser& c) { if (c.getResult().isDirectory()) { proc.library->setFolder (c.getResult()); browser.refresh(); } }); };
    panel.addAndMakeVisible (wave); wave.setBounds (L, kTop, 620, 190); wave.onMenu = [this] { mainMenu(); }; wave.onTouch = touched; panel.addAndMakeVisible (eq); eq.setBounds (L + 621, kTop + 27, W - L - 621, 163); eq.onTouch = touched; led ("oE", green, L + 621, kTop);
    for (int i = 0; i < tokk::kLayers; ++i)
    {
        auto* t = tiles.add (new Tile (proc, i)); panel.addAndMakeVisible (t); const int w = (W - L + 1) / 5; t->setBounds (L + i * w, kTiles, w - 1, 72); t->level.onTouch = touched; t->onSelect = [this, i] { select (i); }; t->onMenu = [this, i] { layerMenu (i); }; t->onStep = [this, i] (int d) { proc.step (i, d); say (Library::niceName (proc.slot (i).name)); }; t->onDice = [this, i] { proc.regenerate (i); say (String ("New ") + String (kLayerNames[i]).toLowerCase()); }; t->onDrop = [this, i] (const File& f) { select (i); result (proc.loadLayer (i, f)); };
    }
    for (int i = 0; i < 3; ++i)
    {
        const String n (i + 1); const int x = L + i * 246; led ("o" + n, violet, x, kFx); auto* t = types.add (new ComboBox()); t->addItemList (TokkProcessor::distNames(), 1); t->setTitle ("Dist " + n + " type"); panel.addAndMakeVisible (t); t->setBounds (x + 84, kFx + 3, 128, 21); typeLinks.add (new AudioProcessorValueTreeState::ComboBoxAttachment (proc.state, "y" + n, *t));
        knob ("d" + n, "Drive", violet, { x, kFx + 27, 82, 80 }); knob ("f" + n, "Freq", violet, { x + 82, kFx + 27, 82, 80 }); knob ("q" + n, "Boost", violet, { x + 164, kFx + 27, 81, 80 });
    }
    knob ("dm", "Dist mix", violet, { L + 740, kFx + 27, 122, 80 }); knob ("br", "Dist tone", violet, { L + 862, kFx + 27, 122, 80 });
    panel.addAndMakeVisible (curves); curves.setBounds (L, kLow + 27, 490, H - kLow - 27); curves.onTouch = touched; led ("oG", cyan, L + 492, kLow); row ({ "gt", "gr", "gw", "gp" }, L + 492, kLow + 27, 245, 80, cyan); row ({ "ott", "fdr", "cl", "wd" }, L + 739, kLow + 27, 250, 80, green);
    knob ("vol", "Output", violet, { W - 184, 0, 92, 54 });
    const double saved = proc.state.state.getProperty ("scale", proc.library->getWindowScale()); setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) W / H); setResizeLimits (W * 7 / 10, H * 7 / 10, W * 2, H * 2); select (0); say ({});
    setSize (roundToInt (W * saved), roundToInt (H * saved)); sizeReady = true; startTimerHz (40);
}
TokkEditor::~TokkEditor() { stopTimer(); proc.library->setWindowScale ((double) getWidth() / W); setLookAndFeel (nullptr); }
Knob* TokkEditor::knob (const String& id, const String& name, Colour c, Rectangle<int> r, bool big) { auto* k = knobs.add (new Knob (proc, id, name, c, big)); k->onTouch = [this] (const String& s) { say (s); }; panel.addAndMakeVisible (k); k->setBounds (r); return k; }
void TokkEditor::led (const String& id, Colour c, int x, int y) { auto* b = leds.add (new ToggleButton()); b->setColour (ToggleButton::tickColourId, c); b->setTitle (proc.state.getParameter (id)->getName (32)); panel.addAndMakeVisible (b); b->setBounds (x, y, 28, 26); ledLinks.add (new AudioProcessorValueTreeState::ButtonAttachment (proc.state, id, *b)); }
static String shortName (const String& id) { for (auto& d : paramDefs()) if (d.id == id) { auto n = d.name; for (auto* w : { "Punch ", "Tok ", "Click ", "Tail ", "Texture ", "Gate " }) if (n.startsWith (w) && n.length() > (int) strlen (w)) n = n.substring ((int) strlen (w)); return n.substring (0, 1).toUpperCase() + n.substring (1); } return id; }
void TokkEditor::row (std::initializer_list<const char*> ids, int x, int y, int w, int h, Colour c) { const int n = (int) ids.size(); int i = 0; for (auto* id : ids) { knob (id, shortName (id), c, { x + w * i / n, y, w / n, h }); ++i; } }
void TokkEditor::resized() { panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) W)); if (sizeReady) proc.state.state.setProperty ("scale", (double) getWidth() / W, nullptr); }
void TokkEditor::say (const String& s) { message = s; panel.repaint (0, 0, W, 54); }
void TokkEditor::result (bool ok) { say (ok ? Library::niceName (proc.slot (current).name) : String ("Could not read that file")); }

// knobs of the selected layer: synth controls, or sample controls
void TokkEditor::select (int layer)
{
    current = layer; seenSample = proc.slot (layer).sound != nullptr; for (int i = 0; i < tiles.size(); ++i) { tiles[i]->selected = i == layer; tiles[i]->repaint(); } layerKnobs.clear(); StringArray ids; const String n (layer);
    if (seenSample) { ids.add ("tn" + n); ids.add ("fr" + n); if (layer == tokk::Tail) ids.add ("bend"); ids.add ("lo" + n); ids.add ("hi" + n); }
    else if (layer == tokk::Tok) ids = { "tkp", "tkd", "tks", "lo1", "hi1" }; else if (layer == tokk::Click) ids = { "ckf", "ckd", "lo2", "hi2" }; else if (layer == tokk::Texture) ids = { "txd", "txl", "lo4", "hi4" };
    else { for (auto& d : tokk::kSynth) if (d.layer == layer) ids.add (d.id); if (layer == tokk::Tail) { ids.insert (0, "tn3"); ids.add ("bend"); } }
    const int w = jmin (84, (W - L) / jmax (1, ids.size())); for (int i = 0; i < ids.size(); ++i) { auto* k = layerKnobs.add (new Knob (proc, ids[i], shortName (ids[i]), kLayerColours[layer])); k->onTouch = [this] (const String& s) { say (s); }; panel.addAndMakeVisible (k); k->setBounds (L + i * w, kEdit + 27, w, 86); } browser.show (layer); panel.repaint();
}

void TokkEditor::paintPanel (Graphics& g)
{
    g.fillAll (Colours::black); g.setGradientFill (ColourGradient (Colour (0xff383743), 0, 0, Colour (0xff26252e), 0, 54, false)); g.fillRect (0, 0, W, 53); g.setColour (Colours::white.withAlpha (0.1f)); g.fillRect (0, 0, W, 1); const Image logo = ImageCache::getFromMemory (BinaryData::Logo_png, BinaryData::Logo_pngSize); g.setOpacity (1.0f); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (logo, Rectangle<float> (12, 8, 226, 38), RectanglePlacement::xLeft | RectanglePlacement::yMid);
    auto tri = [&] (float x, float y, bool left, bool on) { Path p; if (left) p.addTriangle (x + 5, y - 6, x + 5, y + 6, x - 4, y); else p.addTriangle (x - 5, y - 6, x - 5, y + 6, x + 4, y); g.setColour (dim.withAlpha (on ? 1.0f : 0.25f)); g.fillPath (p); };
    const Rectangle<int> lcd (L, 6, 440, 42); g.setColour (screen); g.fillRect (lcd); tri ((float) L + 18, 27, true, proc.canGo (-1)); tri ((float) L + 422, 27, false, proc.canGo (1)); g.setFont (font (19)); g.setColour (Colour (0xffcdb2ff)); g.drawText (proc.title, lcd.withHeight (24).reduced (36, 0), Justification::centred); g.setFont (font (13.5f)); g.setColour (dim); g.drawText (message.isNotEmpty() ? message : "Drag the wave into your DAW to drop the WAV", lcd.withTrimmedTop (23).reduced (36, 0), Justification::centred);
    g.setColour (screen); g.fillRect (L + 448, 6, 150, 42); g.setFont (font (16)); g.setColour (ink); g.drawText (kStyleNames[jlimit (0, 4, proc.style())], L + 460, 6, 110, 24, Justification::centredLeft); g.setFont (font (13)); g.setColour (dim); g.drawText (proc.synthOnly() ? "from synth" : "from samples", L + 460, 28, 110, 16, Justification::centredLeft); Path d; d.addTriangle ((float) L + 577, 24, (float) L + 589, 24, (float) L + 583, 31); g.fillPath (d);
    g.setGradientFill (ColourGradient (Colour (0xffb78cff), 0, 6, Colour (0xff8a4cf0), 0, 48, false)); g.fillRect (L + 606, 6, 150, 42); g.setColour (Colour (0xff140527)); g.setFont (font (19, true)); g.drawText ("Generate", L + 606, 6, 150, 42, Justification::centred);
    g.setColour (screen); g.fillRect (W - 86, 6, 26, 42); const float db = Decibels::gainToDecibels (meter, -60.0f); for (int i = 0; i < 14; ++i) { const float v = -36 + 36 * (float) (i + 1) / 14; g.setColour ((i > 12 ? red : i > 9 ? Colour (0xffe8d44f) : green).withAlpha (db >= v - 2.6f ? 1.0f : 0.13f)); g.fillRect (W - 82, 44 - i * 3 - 2, 8, 2); g.fillRect (W - 72, 44 - i * 3 - 2, 8, 2); } g.setColour (dim); for (int i = 0; i < 3; ++i) g.fillRect (W - 40, 19 + i * 7, 20, 2);
    auto module = [&] (const String& t, int x, int y, int w, int h, bool hasLed) { g.setGradientFill (ColourGradient (modTop, 0, (float) y + 26, modBottom, 0, (float) (y + h), false)); g.fillRect (x, y, w, h); g.setColour (strip); g.fillRect (x, y, w, 26); g.setColour (ink); g.setFont (font (15, true)); g.drawText (t, x + (hasLed ? 28 : 12), y, w - 30, 26, Justification::centredLeft); };
    g.setColour (strip); g.fillRect (L + 621, kTop, W - L - 621, 27); g.setColour (ink); g.setFont (font (15, true)); g.drawText ("EQ", L + 650, kTop, 60, 27, Justification::centredLeft);
    module (String (kLayerNames[current]) + (proc.slot (current).sound ? "   " + Library::niceName (proc.slot (current).name) : String ("   synth")), L, kEdit, W - L, 115, false);
    for (int i = 0; i < 3; ++i) module ("Dist " + String (i + 1), L + i * 246, kFx, 245, 109, true); module ("Tail distortion", L + 738, kFx, W - L - 738, 109, false);
    module ({}, L, kLow, 490, 26, false); for (int i = 0; i < 2; ++i) { const bool on = curves.pitch == (i == 1); g.setColour (on ? (i ? green : violet) : dim); g.setFont (font (15, on)); g.drawText (i ? "Tail pitch" : "Tail volume", L + 12 + i * 100, kLow, 90, 26, Justification::centredLeft); } g.setFont (font (13)); g.setColour (dim); g.drawText ("Drag the points", L + 340, kLow, 138, 26, Justification::centredRight);
    module ("Tail gate", L + 492, kLow, 246, H - kLow, true); module ("Master", L + 739, kLow, W - L - 739, H - kLow, false);
}
void TokkEditor::panelClick (const MouseEvent& e)
{
    const int x = e.x, y = e.y; if (y < 54) { if (x > W - 56) mainMenu(); else if (x > L && x < L + 40) { proc.history (-1); select (current); } else if (x > L + 400 && x < L + 440) { proc.history (1); select (current); } else if (x >= L + 40 && x <= L + 400) mainMenu(); else if (x > L + 448 && x < L + 598) stylesMenu(); else if (x > L + 606 && x < L + 756) { proc.generate(); say ("New kick"); select (current); } }
    else if (y > kLow && y < kLow + 27 && x > L && x < L + 215) { curves.pitch = x > L + 106; curves.repaint(); panel.repaint(); }
}
void TokkEditor::stylesMenu()
{
    PopupMenu m; m.setLookAndFeel (&look); m.addSectionHeader ("Style"); for (int i = 0; i < 5; ++i) m.addItem (kStyleNames[i], true, proc.style() == i, [this, i] { proc.setStyle (i); browser.refresh(); panel.repaint(); }); m.addSectionHeader ("Generate from"); m.addItem ("My samples", true, ! proc.synthOnly(), [this] { proc.setSynthOnly (false); panel.repaint(); }); m.addItem ("Synth only", true, proc.synthOnly(), [this] { proc.setSynthOnly (true); panel.repaint(); }); m.showMenuAsync (PopupMenu::Options().withMousePosition());
}
void TokkEditor::layerMenu (int i)
{
    PopupMenu m; m.setLookAndFeel (&look); m.addSectionHeader (kLayerNames[i]); m.addItem ("Load sample...", [this, i] { browse (i); }); m.addItem ("Use synth", true, ! proc.slot (i).sound, [this, i] { proc.useSynth (i); select (i); }); m.addItem ("New random one", [this, i] { proc.regenerate (i); }); m.addSeparator(); m.addItem ("Keep when generating", true, proc.locked (i), [this, i] { proc.setLocked (i, ! proc.locked (i)); tiles[i]->repaint(); }); m.showMenuAsync (PopupMenu::Options().withMousePosition());
}
void TokkEditor::mainMenu()
{
    PopupMenu m, synth; m.setLookAndFeel (&look); const int count[] { 12, 5, 5, 5 }; for (int s = 1; s < 5; ++s) { PopupMenu sub; for (int i = 0; i < count[s - 1]; ++i) sub.addItem (String (kStyleNames[s]) + " " + String (i + 1), [this, s, i] { proc.startSynthPreset (s, i); select (current); }); synth.addSubMenu (kStyleNames[s], sub); }
    m.addItem ("Generate", [this] { proc.generate(); select (current); }); m.addSubMenu ("Synth presets", synth); m.addItem ("Load finished kick...", [this] { browse (-1); }); m.addSeparator(); m.addItem ("Previous kick", proc.canGo (-1), false, [this] { proc.history (-1); select (current); }); m.addItem ("Next kick", proc.canGo (1), false, [this] { proc.history (1); select (current); });
    m.addSeparator(); m.addItem ("Export WAV, " + ui::noteName (proc.lastNote), [this] { chooser = std::make_unique<FileChooser> ("Export kick", File::getSpecialLocation (File::userMusicDirectory).getChildFile (proc.title + " " + ui::noteName (proc.lastNote) + ".wav"), "*.wav"); chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c) { const auto f = c.getResult(); if (f != File()) say (proc.exportWav (f.withFileExtension ("wav"), proc.lastNote) ? "Exported " + f.getFileName() : String ("Could not write that file")); }); });
    m.addSeparator(); m.addItem ("Tokk " JucePlugin_VersionString, false, false, nullptr); m.showMenuAsync (PopupMenu::Options().withMousePosition());
}
void TokkEditor::browse (int layer) { chooser = std::make_unique<FileChooser> (layer < 0 ? "Load a finished kick" : "Load a sample", proc.library->getFolder(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, layer] (const FileChooser& c) { if (! c.getResult().existsAsFile()) return; if (layer < 0) say (proc.loadWhole (c.getResult()) ? "Split into punch and tail" : "Could not read that file"); else result (proc.loadLayer (layer, c.getResult())); select (current); }); }
void TokkEditor::filesDropped (const StringArray& f, int, int) { over = false; panel.repaint(); if (File (f[0]).isAChildOf (TokkProcessor::dragFolder())) return;   // our own kick, let go over the window
    say (proc.loadWhole (File (f[0])) ? "Split into punch and tail" : "Could not read that file"); select (current); }
void TokkEditor::timerCallback()
{
    std::vector<float> now; for (auto* p : proc.getParameters()) now.push_back (p->getValue()); if (now != seen) { seen = std::move (now); curves.repaint(); eq.repaint(); wave.repaint(); for (auto* t : tiles) t->repaint(); }
    if (proc.soundVersion != seenSound) { seenSound = proc.soundVersion; const double w = preview.windowMs; preview.update (proc, proc.lastNote); if (wave.dragging()) preview.windowMs = w; wave.retarget(); wave.repaint(); eq.repaint(); }
    if (proc.slotVersion != seenSlots) { seenSlots = proc.slotVersion; if ((proc.slot (current).sound != nullptr) != seenSample) select (current); browser.refresh(); for (auto* t : tiles) t->repaint(); panel.repaint(); }
    if (libSeen != proc.library->version) { libSeen = proc.library->version; browser.refresh(); }
    wave.animate(); const float m = jmax (proc.level.exchange (0), meter * 0.88f); if (std::abs (m - meter) > 0.0005f) { meter = m < 0.001f ? 0 : m; panel.repaint (W - 86, 0, 26, 54); }
}
