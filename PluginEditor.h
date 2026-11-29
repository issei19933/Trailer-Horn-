#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class HornLookAndFeel : public juce::LookAndFeel_V4
{
public:
    HornLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
};

class TrailerHornEditor : public juce::AudioProcessorEditor
{
public:
    explicit TrailerHornEditor (TrailerHornProcessor&);
    ~TrailerHornEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    TrailerHornProcessor& proc;
    HornLookAndFeel lnf;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::ComboBox presetBox;

    Knob* knob (const juce::String& id);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrailerHornEditor)
};
