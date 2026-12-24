#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Library.h"

struct ParamDef { juce::String id, name; float lo, hi, step, def; juce::String unit; bool log; };
const std::vector<ParamDef>& paramDefs();   // every numeric control, once
inline const char* const kLayerNames[] { "Punch", "Tok", "Click", "Tail", "Texture" };
inline const char* const kStyleNames[] { "Any style", "Euphoric", "Raw", "Anticlimax", "Gated" };

class TokkProcessor final : public juce::AudioProcessor, private juce::Timer, private juce::Thread
{
public:
    struct Slot { std::shared_ptr<const tokk::Kick> sound; juce::String name; juce::File file; double trim = 1; };
    struct Snapshot { std::vector<float> values; std::array<Slot, tokk::kLayers> slots; juce::String title; };

    TokkProcessor();
    ~TokkProcessor() override;
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& b) const override { return b.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Tokk"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // message thread
    void generate();                                        // new kick; locked layers stay
    void regenerate (int layer);                            // only one layer
    void step (int layer, int direction);                   // next or previous sample for a layer
    bool loadLayer (int layer, const juce::File&, bool play = true);
    bool loadWhole (const juce::File&);                     // one finished kick, split into punch and tail
    void useSynth (int layer);
    void history (int direction); bool canGo (int d) const { return d < 0 ? place > 0 : place + 1 < (int) past.size(); }
    void startSynthPreset (int style, int index);
    void setParam (const juce::String& id, float value); float value (const juce::String& id) const { return state.getRawParameterValue (id)->load(); }
    const Slot& slot (int i) const { return slots[(size_t) i]; }
    bool locked (int i) const { return (bool) state.state.getProperty ("lock" + juce::String (i), false); } void setLocked (int i, bool b) { state.state.setProperty ("lock" + juce::String (i), b, nullptr); }
    int style() const { return state.state.getProperty ("style", (int) Library::Euphoric); } void setStyle (int s) { state.state.setProperty ("style", s, nullptr); }
    bool synthOnly() const { return state.state.getProperty ("synthOnly", false); } void setSynthOnly (bool b) { state.state.setProperty ("synthOnly", b, nullptr); }
    void preview (int note) { previewNote = note; } void previewWhenReady() { wantPreview = true; touch(); }
    tokk::Model model() const;
    std::shared_ptr<const tokk::Rendered> rendered (int note) const { const juce::SpinLock::ScopedLockType l (cacheLock); return cache[(size_t) (note % 12)]; }
    bool exportWav (const juce::File&, int note) const;
    static juce::File dragFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tokk/Kicks"); }
    juce::File wavForDrag() const;                           // writes the current kick and returns the file

    juce::AudioProcessorValueTreeState state; juce::SharedResourcePointer<Library> library; juce::String title { "Init" };
    std::atomic<float> level { 0 }; std::atomic<double> playMs { -1 }, bpm { 150 }; std::atomic<int> lastNote { 41 }, soundVersion { 0 }, slotVersion { 0 };
    static juce::StringArray distNames() { return { "Tube", "Hard clip", "Soft clip", "Foldback", "Fuzz", "Bitcrush" }; }
    static int renderNote (int note) { return 28 + ((note - 28) % 12 + 12) % 12; }     // E1 to D#2

private:
    void timerCallback() override; void run() override; void touch(); void noteOn (int, float, std::shared_ptr<const tokk::Rendered>);
    void place_ (int layer, std::shared_ptr<const tokk::Kick>, const juce::File&, bool whole); bool pick (int layer, int avoidStyle = -1); void seed (int style, int index, bool vary); void remember(); void restore (const Snapshot&); bool haveParts() const;
    void defaultsFor (int layer);

    std::array<Slot, tokk::kLayers> slots; std::vector<Snapshot> past; int place = -1; juce::Random rng;
    tokk::Model job; juce::CriticalSection jobLock; std::atomic<int> jobVersion { 0 }; std::vector<float> seen; int seenSlots = -1;
    mutable juce::SpinLock cacheLock; std::array<std::shared_ptr<const tokk::Rendered>, 12> cache; std::vector<std::shared_ptr<const tokk::Rendered>> retained; juce::CriticalSection retainLock;
    struct Voice { std::shared_ptr<const tokk::Rendered> k; double pos = 0, gain = 1, fade = 1, step = 0; }; std::array<Voice, 4> voices;
    double sampleRate = 44100; std::atomic<int> previewNote { -1 }; std::atomic<bool> wantPreview { false }; std::vector<float> offline; int offlineSlots = -1, ticks = 0; std::atomic<bool> fresh { true }; std::array<bool, 12> offlineDone {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TokkProcessor)
};
