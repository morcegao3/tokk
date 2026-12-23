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
    std::function<void()> onMenu, onLoad;
private:
    int hit (juce::Point<float>) const; float xFor (double ms) const { return (float) (ms / preview.windowMs * getWidth()); }
    TokkProcessor& proc; Preview& preview; std::vector<float> lo, hi, toLo, toHi; int drag = 0; float grab = 0; double playhead = -1; bool moved = false;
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

struct Curve final : juce::Component   // transfer curve and pre-EQ of one distortion stage
{
    Curve (TokkProcessor& p, int i) : proc (p), index (i) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override; TokkProcessor& proc; int index;
};
} // namespace ui

class TokkEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit TokkEditor (TokkProcessor&);
    ~TokkEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray& f) override { return f.size() > 0; }
    void fileDragEnter (const juce::StringArray&, int, int) override { over = true; panel.repaint(); }
    void fileDragExit (const juce::StringArray&) override { over = false; panel.repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;
    static constexpr int W = 980, H = 482;

private:
    struct Panel final : juce::Component { TokkEditor& e; explicit Panel (TokkEditor& o) : e (o) {} void paint (juce::Graphics& g) override { e.paintPanel (g); } void paintOverChildren (juce::Graphics& g) override { if (e.over) { g.setColour (ui::green); g.drawRect (0, 54, W, 190, 3); } } void mouseUp (const juce::MouseEvent& m) override { e.panelClick (m); } };
    void timerCallback() override; void paintPanel (juce::Graphics&); void panelClick (const juce::MouseEvent&);
    void load (const juce::File&); void browse(); void showMenu(); void say (const juce::String&);
    ui::Knob& knob (const juce::String& id, const juce::String& name, juce::Colour, juce::Rectangle<int>, bool big = false);
    void led (const juce::String& id, juce::Colour, int x, int y);

    TokkProcessor& proc; ui::Look look; Panel panel { *this }; ui::Preview preview; ui::WaveView wave { proc, preview }; ui::EqView eq { proc, preview };
    juce::OwnedArray<ui::Knob> knobs; juce::OwnedArray<juce::ToggleButton> leds; juce::OwnedArray<juce::ComboBox> types; juce::OwnedArray<ui::Curve> curves;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> ledLinks; juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeLinks;
    juce::TooltipWindow tips { this, 900 }; std::unique_ptr<juce::FileChooser> chooser;
    juce::String message; float meter = 0; bool over = false; std::vector<float> seen; int seenKick = -1, seenNote = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TokkEditor)
};
