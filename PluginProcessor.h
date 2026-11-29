#pragma once
#include <JuceHeader.h>
#include "HornEngine.h"

class TrailerHornProcessor : public juce::AudioProcessor
{
public:
    TrailerHornProcessor();
    ~TrailerHornProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct ParamInfo { const char* id; const char* name; float def; };
    static const std::vector<ParamInfo>& paramInfos();

private:
    static constexpr int kChunk = 256;
    horn::Engine engine;
    int currentProgram = 0;
    std::array<std::atomic<float>*, 12> raw {};

    horn::Params readParams() const;
    void renderRange (juce::AudioBuffer<float>& buffer, int start, int num);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrailerHornProcessor)
};
