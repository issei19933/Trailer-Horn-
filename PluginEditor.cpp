#include "PluginEditor.h"

namespace
{
const juce::Colour kBg      (0xff121212);
const juce::Colour kPanel   (0xff1c1c1c);
const juce::Colour kOrange  (0xffff6a13);
const juce::Colour kText    (0xffe8e2d9);
const juce::Colour kDim     (0xff6b655e);

struct Section { const char* title; std::vector<const char*> ids; };
const std::vector<Section> kSections {
    { "SOURCE",     { "fat", "sub", "growl", "brightness", "bend", "width" } },
    { "DISTORTION", { "drive", "saturation", "dirt" } },
    { "ENVELOPE",   { "attack", "release" } },
    { "OUT",        { "output" } },
};
}

HornLookAndFeel::HornLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, kPanel);
    setColour (juce::ComboBox::outlineColourId, kDim);
    setColour (juce::ComboBox::textColourId, kText);
    setColour (juce::ComboBox::arrowColourId, kOrange);
    setColour (juce::PopupMenu::backgroundColourId, kPanel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kOrange);
    setColour (juce::PopupMenu::textColourId, kText);
}

void HornLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float start, float end, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, end, true);
    g.setColour (kDim.withAlpha (0.5f));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, angle, true);
    g.setColour (kOrange);
    g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (kPanel.brighter (0.15f));
    g.fillEllipse (juce::Rectangle<float> (r * 1.25f, r * 1.25f).withCentre (c));

    juce::Path needle;
    needle.addRoundedRectangle (-1.5f, -(r * 0.62f), 3.0f, r * 0.35f, 1.5f);
    g.setColour (kText);
    g.fillPath (needle, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

TrailerHornEditor::TrailerHornEditor (TrailerHornProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    for (auto& info : TrailerHornProcessor::paramInfos())
    {
        auto k = std::make_unique<Knob>();
        k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        k->slider.setComponentID (info.id);
        k->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k->slider.setColour (juce::Slider::textBoxTextColourId, kDim.brighter (0.6f));
        k->label.setText (juce::String (info.name).toUpperCase(), juce::dontSendNotification);
        k->label.setJustificationType (juce::Justification::centred);
        k->label.setColour (juce::Label::textColourId, kText);
        k->label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);
        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, info.id, k->slider);
        knobs.push_back (std::move (k));
    }

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    setSize (900, 460);
}

TrailerHornEditor::~TrailerHornEditor() { setLookAndFeel (nullptr); }

TrailerHornEditor::Knob* TrailerHornEditor::knob (const juce::String& id)
{
    for (auto& k : knobs) if (k->slider.getComponentID() == id) return k.get();
    return nullptr;
}

void TrailerHornEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    auto top = getLocalBounds().removeFromTop (64).reduced (24, 0);
    g.setColour (kText);
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    g.drawText ("TRAILER HORN", top, juce::Justification::centredLeft);
    g.setColour (kOrange);
    g.fillRect (24, 58, 60, 3);

    // panneaux de section
    auto area = getLocalBounds().withTrimmedTop (76).reduced (16, 12);
    const int unit = area.getWidth() / 9;
    int col = 0;
    for (auto& s : kSections)
    {
        const int span = s.ids.size() <= 3 ? (int) s.ids.size() : 3;
        const int rows = (int) (s.ids.size() + span - 1) / span;
        juce::Rectangle<int> r (area.getX() + col * unit, area.getY(), span * unit, area.getHeight());
        r = r.reduced (4, 0);
        g.setColour (kPanel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (kOrange);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (s.title, r.removeFromTop (22).reduced (10, 0), juce::Justification::centredLeft);
        juce::ignoreUnused (rows);
        col += span;
    }
}

void TrailerHornEditor::resized()
{
    presetBox.setBounds (getWidth() - 24 - 220, 18, 220, 28);

    auto area = getLocalBounds().withTrimmedTop (76).reduced (16, 12);
    const int unit = area.getWidth() / 9;
    int col = 0;
    for (auto& s : kSections)
    {
        const int span = s.ids.size() <= 3 ? (int) s.ids.size() : 3;
        const int rows = (int) (s.ids.size() + span - 1) / span;
        juce::Rectangle<int> r (area.getX() + col * unit, area.getY(), span * unit, area.getHeight());
        r = r.reduced (4, 0).withTrimmedTop (24).reduced (0, 4);
        const int rowH = r.getHeight() / 2;
        // une seule rangée -> centrée verticalement
        int y0 = rows == 1 ? r.getY() + rowH / 2 : r.getY();
        for (size_t i = 0; i < s.ids.size(); ++i)
        {
            auto* k = knob (s.ids[i]);
            const int cx = (int) (i % (size_t) span), cy = (int) (i / (size_t) span);
            juce::Rectangle<int> cell (r.getX() + cx * unit, y0 + cy * rowH, unit, rowH);
            k->label.setBounds (cell.removeFromTop (16));
            k->slider.setBounds (cell.reduced (6, 0));
        }
        col += span;
    }
}
