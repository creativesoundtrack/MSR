// Minimal Simple Reverb by Creative Audio Tools - JUCE audio processor.
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace msr;

namespace
{
juce::String percentText (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
float percentValue (const juce::String& t) { return t.getFloatValue(); }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout MinimalSimpleReverbAudioProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using A = juce::AudioParameterFloatAttributes;
    const auto attrs = A().withStringFromValueFunction (percentText).withValueFromStringFunction (percentValue);
    const juce::NormalisableRange<float> pct (0.0f, 100.0f, 0.1f);

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    // IDs are part of the saved-project / automation contract: never rename them.
    layout.add (std::make_unique<P> (juce::ParameterID { ids::room, 1 }, "Room", pct, 50.0f, attrs));
    layout.add (std::make_unique<P> (juce::ParameterID { ids::stereo, 1 }, "Stereo", pct, 80.0f, attrs));
    layout.add (std::make_unique<P> (juce::ParameterID { ids::damping, 1 }, "Damping", pct, 40.0f, attrs));
    layout.add (std::make_unique<P> (juce::ParameterID { ids::wet, 1 }, "Wet", pct, 25.0f, attrs));
    return layout;
}

MinimalSimpleReverbAudioProcessor::MinimalSimpleReverbAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool MinimalSimpleReverbAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
           && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

msr::Params MinimalSimpleReverbAudioProcessor::readParams() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load() * 0.01f; };
    msr::Params p;
    p.room = get (ids::room);
    p.stereo = get (ids::stereo);
    p.damping = get (ids::damping);
    p.wet = get (ids::wet);
    return p;
}

msr::PresetValues MinimalSimpleReverbAudioProcessor::currentValues() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    return { get (ids::room), get (ids::stereo), get (ids::damping), get (ids::wet) };
}

void MinimalSimpleReverbAudioProcessor::applyPreset (const msr::PresetValues& v, const juce::String& name)
{
    auto set = [this] (const char* id, float value) {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    };
    set (ids::room, v.room);
    set (ids::stereo, v.stereo);
    set (ids::damping, v.damping);
    set (ids::wet, v.wet);
    tagPreset (name, v);
}

void MinimalSimpleReverbAudioProcessor::tagPreset (const juce::String& name, const msr::PresetValues& v)
{
    apvts.state.setProperty ("preset", name, nullptr);
    apvts.state.setProperty ("presetVals", juce::String (v.room) + "," + juce::String (v.stereo) + ","
                                               + juce::String (v.damping) + "," + juce::String (v.wet), nullptr);
}

bool MinimalSimpleReverbAudioProcessor::presetStillMatches() const
{
    msr::PresetValues ref = msr::factoryPresets()[0].v;
    const auto tok = juce::StringArray::fromTokens (apvts.state.getProperty ("presetVals", {}).toString(), ",", "");
    if (tok.size() == 4)
        ref = { tok[0].getFloatValue(), tok[1].getFloatValue(), tok[2].getFloatValue(), tok[3].getFloatValue() };
    return ref.nearlyEquals (currentValues());
}

void MinimalSimpleReverbAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    reverb.prepare (sampleRate, std::max (samplesPerBlock, 512));
    reverb.setParams (readParams());
    tailSeconds.store (reverb.tailSeconds());
    prepared = true;
}

void MinimalSimpleReverbAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (! prepared || buffer.getNumChannels() < 2 || n <= 0)
        return;

    const auto p = readParams();
    reverb.setParams (p);
    tailSeconds.store (reverb.tailSeconds());
    reverb.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
}

juce::AudioProcessorEditor* MinimalSimpleReverbAudioProcessor::createEditor()
{
    return new MinimalSimpleReverbAudioProcessorEditor (*this);
}

void MinimalSimpleReverbAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MinimalSimpleReverbAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MinimalSimpleReverbAudioProcessor();
}
