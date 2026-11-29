#include "PluginProcessor.h"
#include "PluginEditor.h"

// Ordre = ordre des champs de horn::Params
const std::vector<TrailerHornProcessor::ParamInfo>& TrailerHornProcessor::paramInfos()
{
    static const std::vector<ParamInfo> infos {
        { "drive",      "Drive",      0.70f },
        { "saturation", "Saturation", 0.65f },
        { "dirt",       "Dirt",       0.55f },
        { "fat",        "Fat",        0.75f },
        { "sub",        "Sub",        0.60f },
        { "growl",      "Growl",      0.45f },
        { "brightness", "Brightness", 0.55f },
        { "bend",       "Bend",       0.50f },
        { "attack",     "Attack",     0.35f },
        { "release",    "Release",    0.35f },
        { "width",      "Width",      0.70f },
        { "output",     "Output",     0.70f },
    };
    return infos;
}

namespace
{
struct Preset { const char* name; std::array<float, 12> v; };
//                           drive sat  dirt fat  sub  growl brt  bend atk  rel  width out
const Preset kPresets[] = {
    { "Dirty Braam",        { .70f, .65f, .55f, .75f, .60f, .45f, .55f, .50f, .35f, .35f, .70f, .70f } },
    { "Warm Tube Horn",     { .40f, .80f, .15f, .60f, .55f, .20f, .45f, .40f, .40f, .40f, .60f, .70f } },
    { "Apocalypse",         { 1.0f, .90f, 1.0f, 1.0f, .75f, .75f, .65f, .70f, .30f, .45f, .85f, .65f } },
    { "Staccato Hits",      { .85f, .75f, .80f, .80f, .65f, .40f, .70f, .35f, .02f, .12f, .70f, .70f } },
    { "Low Growl Swell",    { .80f, .70f, .60f, .85f, .80f, .85f, .35f, .60f, .75f, .60f, .75f, .70f } },
};
constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));

juce::String percent (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
}

juce::AudioProcessorValueTreeState::ParameterLayout TrailerHornProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& p : paramInfos())
    {
        auto attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction (percent);
        const juce::String id (p.id);
        if (id == "attack")
            attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                    { return juce::String (juce::roundToInt (5.0 * std::pow (120.0, (double) v))) + " ms"; });
        else if (id == "release")
            attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                    { auto s = 0.05 * std::pow (80.0, (double) v); return s < 1.0 ? juce::String (juce::roundToInt (s * 1000.0)) + " ms" : juce::String (s, 2) + " s"; });
        else if (id == "output")
            attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                    { return juce::String (-24.0f + v * 30.0f, 1) + " dB"; });

        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { p.id, 1 }, p.name,
                                                                 juce::NormalisableRange<float> (0.0f, 1.0f), p.def, attrs));
    }
    return layout;
}

TrailerHornProcessor::TrailerHornProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (size_t i = 0; i < paramInfos().size(); ++i)
        raw[i] = apvts.getRawParameterValue (paramInfos()[i].id);
}

bool TrailerHornProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TrailerHornProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare ((float) sampleRate, kChunk);
}

horn::Params TrailerHornProcessor::readParams() const
{
    horn::Params p;
    float* fields[] = { &p.drive, &p.saturation, &p.dirt, &p.fat, &p.sub, &p.growl,
                        &p.brightness, &p.bend, &p.attack, &p.release, &p.width, &p.output };
    for (size_t i = 0; i < raw.size(); ++i) *fields[i] = raw[i]->load();
    return p;
}

void TrailerHornProcessor::renderRange (juce::AudioBuffer<float>& buffer, int start, int num)
{
    const auto params = readParams();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    while (num > 0)
    {
        const int n = std::min (num, kChunk);
        engine.render (params, L + start, R + start, n);
        start += n; num -= n;
    }
}

void TrailerHornProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    int pos = 0;
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int when = juce::jlimit (0, buffer.getNumSamples(), meta.samplePosition);
        if (when > pos) { renderRange (buffer, pos, when - pos); pos = when; }

        if (msg.isNoteOn())                 engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff())           engine.noteOff (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
        else if (msg.isPitchWheel())        engine.setPitchBend ((msg.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
        else if (msg.isControllerOfType (1)) engine.setModWheel (msg.getControllerValue() / 127.0f);
    }
    if (pos < buffer.getNumSamples()) renderRange (buffer, pos, buffer.getNumSamples() - pos);
}

int TrailerHornProcessor::getNumPrograms() { return kNumPresets; }

const juce::String TrailerHornProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, kNumPresets) ? kPresets[index].name : "";
}

void TrailerHornProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, kNumPresets)) return;
    currentProgram = index;
    for (size_t i = 0; i < paramInfos().size(); ++i)
        if (auto* param = apvts.getParameter (paramInfos()[i].id))
            param->setValueNotifyingHost (kPresets[index].v[i]);
}

void TrailerHornProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void TrailerHornProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* TrailerHornProcessor::createEditor() { return new TrailerHornEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TrailerHornProcessor(); }
