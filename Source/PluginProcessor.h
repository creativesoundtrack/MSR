// Minimal Simple Reverb by Creative Audio Tools - JUCE audio processor.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/MinimalReverb.h"

namespace msr::ids
{
    inline constexpr const char* room = "room";
    inline constexpr const char* stereo = "stereo";
    inline constexpr const char* damping = "damping";
    inline constexpr const char* wet = "wet";
}

class MinimalSimpleReverbAudioProcessor : public juce::AudioProcessor
{
public:
    MinimalSimpleReverbAudioProcessor();
    ~MinimalSimpleReverbAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Minimal Simple Reverb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return tailSeconds.load(); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    msr::Params readParams() const;

    msr::MinimalReverb reverb;
    std::atomic<double> tailSeconds { 2.0 };
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MinimalSimpleReverbAudioProcessor)
};
