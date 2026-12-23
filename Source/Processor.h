#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "KickEngine.h"

class TokkProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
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
    bool loadKick (const juce::File&);
    void findTail();
    void resetSound();
    void setParam (const juce::String& id, float value);
    std::shared_ptr<const tokk::Kick> getKick() const { return current; }
    juce::String getKickName() const { return kickName; }
    tokk::Params readParams() const;
    void preview (int note) { previewNote = note; }

    juce::AudioProcessorValueTreeState state;
    // audio thread -> editor
    std::atomic<float> level { 0 };
    std::atomic<double> playMs { -1 }, bpm { 150 };
    std::atomic<int> lastNote { 29 }, kickVersion { 0 };

    static juce::StringArray distNames() { return { "Tube", "Hard clip", "Soft clip", "Foldback", "Fuzz", "Bitcrush" }; }

private:
    void timerCallback() override;
    void setKick (std::shared_ptr<const tokk::Kick>, const juce::String& name);
    void noteOn (int note, float velocity, const tokk::Params&);
    float raw (const char* id) const { return state.getRawParameterValue (id)->load(); }

    std::shared_ptr<const tokk::Kick> current, forAudio;
    juce::SpinLock kickLock;
    std::vector<std::shared_ptr<const tokk::Kick>> retained;   // keeps old kicks alive until no voice uses them, so the audio thread never frees memory
    juce::String kickName;
    std::array<tokk::Voice, 4> voices;
    tokk::Bus bus;
    double sampleRate = 44100;
    std::atomic<int> previewNote { -1 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TokkProcessor)
};
