// Minimal Simple Reverb by Creative Audio Tools - editor (4 knobs).
#pragma once

#include "PluginProcessor.h"
#include "UI/Knob.h"

class MinimalSimpleReverbAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit MinimalSimpleReverbAudioProcessorEditor (MinimalSimpleReverbAudioProcessor&);
    ~MinimalSimpleReverbAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 480, kH = 330;

private:
    msr::ui::MSRLookAndFeel lnf;
    msr::ui::Knob room, stereo, damping, wet;
    juce::HyperlinkButton link { "creativeaudiotools.com", juce::URL ("https://creativeaudiotools.com") };
};
