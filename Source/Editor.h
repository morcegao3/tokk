#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Processor.h"

namespace ui
{
const juce::Colour chassis { 0xff24232b }, modTop { 0xff3b3a47 }, modBottom { 0xff2d2c36 }, strip { 0xff1a1920 }, screen { 0xff0a090e }, gridCol { 0xff1f1e27 },
                   ink { 0xffeceaf2 }, dim { 0xffb3b0c0 }, cyan { 0xff35cfe8 }, violet { 0xffa877ff }, green { 0xff58e08a }, red { 0xffff5b6b };
juce::Font font (float size, bool bold = false);

struct Look final : juce::LookAndFeel_V4
{
    Look();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (4, 0, b.getWidth() - 20, b.getHeight()); l.setFont (font (15)); }
    juce::Font getPopupMenuFont() override { return font (16); }
};

// a rotary control with its name and value; right-click to type a value
class Knob final : public juce::Component
{
public:
    Knob (TokkProcessor&, const juce::String& id, const juce::String& name, juce::Colour, bool big = false);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void (const juce::String&)> onTouch;
private:
    struct Dial final : juce::Slider { std::function<void()> menu; void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (menu) menu(); } else Slider::mouseDown (e); } void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseDrag (e); } };
    void showMenu();
    juce::String title; bool large; Dial dial; juce::TextEditor entry;
    juce::AudioProcessorValueTreeState::SliderAttachment link;
};

// computes what the current settings sound like, for the displays
struct Preview
{
    std::vector<float> l, r; std::array<float, 64> spectrum {}; double windowMs = 500;
    void update (const TokkProcessor&, int note);
    static float hzToX (double hz) { return (float) (std::log (hz / 30.0) / std::log (16000.0 / 30.0)); }
    static double xToHz (double x) { return 30.0 * std::pow (16000.0 / 30.0, x); }
};

class WaveView final : public juce::Component
{
public:
    WaveView (TokkProcessor& p, Preview& v) : proc (p), preview (v) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void retarget(); bool animate();
    bool dragging() const { return drag != 0; }
    std::function<void()> onMenu; std::function<void (const juce::String&)> onTouch; juce::uint32 dragEnded = 0;
private:
    int hit (juce::Point<float>) const; float xFor (double ms) const { return (float) (ms / preview.windowMs * getWidth()); }
    TokkProcessor& proc; Preview& preview; std::vector<float> lo, hi, toLo, toHi; int drag = 0; float grab = 0; double playhead = -1; bool dragOut = false;
};

class EqView final : public juce::Component
{
public:
    EqView (TokkProcessor& p, Preview& v) : proc (p), preview (v) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<void (const juce::String&)> onTouch;
private:
    float plotHeight() const { return (float) getHeight() - 19; }
    juce::Point<float> node (int) const; int nearest (juce::Point<float>) const; void tell (int);
    TokkProcessor& proc; Preview& preview; int hover = -1, drag = -1;
};

// drawable volume and pitch over the tail: drag the five points
class CurveView final : public juce::Component
{
public:
    explicit CurveView (TokkProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
    std::function<void (const juce::String&)> onTouch; bool pitch = false;
private:
    juce::String id (int i) const { return (pitch ? "cp" : "cv") + juce::String (i + 1); } float yFor (const juce::String&) const; float xFor (int i) const { return 10 + (float) i * ((float) getWidth() - 20) / 4; } int nearest (float x) const { return juce::jlimit (0, 4, juce::roundToInt ((x - 10) / (((float) getWidth() - 20) / 4))); }
    TokkProcessor& proc; int drag = -1;
};

// one layer of the kick: on/off, lock, source, level
class Tile final : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    Tile (TokkProcessor&, int layer); void paint (juce::Graphics&) override; void resized() override; void mouseUp (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; } void fileDragEnter (const juce::StringArray&, int, int) override { over = true; repaint(); } void fileDragExit (const juce::StringArray&) override { over = false; repaint(); }
    void filesDropped (const juce::StringArray& f, int, int) override { over = false; repaint(); if (onDrop) onDrop (juce::File (f[0])); }
    std::function<void()> onSelect, onMenu; std::function<void (int)> onStep; std::function<void()> onDice; std::function<void (const juce::File&)> onDrop; bool selected = false; Knob level;
private:
    TokkProcessor& proc; int layer; bool over = false; juce::ToggleButton led; juce::AudioProcessorValueTreeState::ButtonAttachment link;
};

// the user's sample folder, filtered to the selected layer
class Browser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit Browser (TokkProcessor&); void paint (juce::Graphics&) override; void resized() override; void mouseUp (const juce::MouseEvent&) override; void show (int layer); void refresh(); std::function<void (const juce::File&)> onPick; std::function<void()> onFolder;
private:
    int getNumRows() override { return (int) shown.size(); } void paintListBoxItem (int, juce::Graphics&, int, int, bool) override; void selectedRowsChanged (int) override; juce::String getNameForRow (int r) override { return juce::isPositiveAndBelow (r, (int) shown.size()) ? shown[(size_t) r].file.getFileNameWithoutExtension() : juce::String(); }
    TokkProcessor& proc; juce::TextEditor search; juce::ListBox list; std::vector<Library::Item> shown; int layer = 0, seen = -1; bool filling = false;
};
} // namespace ui

class TokkEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit TokkEditor (TokkProcessor&); ~TokkEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); } void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() > 0; } void fileDragEnter (const juce::StringArray&, int, int) override { over = true; panel.repaint(); } void fileDragExit (const juce::StringArray&) override { over = false; panel.repaint(); } void filesDropped (const juce::StringArray&, int, int) override;
    void select (int layer);
    static constexpr int W = 1240, H = 652, L = 251;
private:
    struct Panel final : juce::Component { TokkEditor& e; explicit Panel (TokkEditor& o) : e (o) {} void paint (juce::Graphics& g) override { e.paintPanel (g); } void paintOverChildren (juce::Graphics& g) override { if (e.over) { g.setColour (ui::green); g.drawRect (L, 54, 620, 190, 3); } } void mouseUp (const juce::MouseEvent& m) override { e.panelClick (m); } };
    void timerCallback() override; void paintPanel (juce::Graphics&); void panelClick (const juce::MouseEvent&); void mainMenu(); void layerMenu (int); void stylesMenu(); void browse (int layer); void say (const juce::String&); void result (bool ok);
    ui::Knob* knob (const juce::String& id, const juce::String& name, juce::Colour, juce::Rectangle<int>, bool big = false); void led (const juce::String& id, juce::Colour, int x, int y); void row (std::initializer_list<const char*> ids, int x, int y, int w, int h, juce::Colour);
    TokkProcessor& proc; ui::Look look; Panel panel { *this }; ui::Preview preview; ui::WaveView wave { proc, preview }; ui::EqView eq { proc, preview }; ui::Browser browser { proc }; ui::CurveView curves { proc };
    juce::OwnedArray<ui::Tile> tiles; juce::OwnedArray<ui::Knob> knobs, layerKnobs; juce::OwnedArray<juce::ToggleButton> leds; juce::OwnedArray<juce::ComboBox> types; juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> ledLinks; juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeLinks;
    std::unique_ptr<juce::FileChooser> chooser; juce::String message; float meter = 0; bool over = false, sizeReady = false; int current = 0, seenSound = -1, seenSlots = -1, libSeen = -1; bool seenSample = false; std::vector<float> seen;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TokkEditor)
};
