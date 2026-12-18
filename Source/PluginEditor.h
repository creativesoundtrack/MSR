// Minimal Simple Reverb by Creative Audio Tools - editor (4 knobs).
#pragma once

#include "PluginProcessor.h"
#include "UI/Knob.h"

class MinimalSimpleReverbAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MinimalSimpleReverbAudioProcessorEditor (MinimalSimpleReverbAudioProcessor&);
    ~MinimalSimpleReverbAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 480, kH = 362;

private:
    void timerCallback() override;
    void rebuildMenu();
    void loadFactory (int index);
    void loadFile (const juce::File& f);
    void saveDialog();
    void loadDialog();
    void showMessage (const juce::String& text);
    void updateComboText();

    MinimalSimpleReverbAudioProcessor& proc;
    juce::ComboBox presetBox;
    juce::TextButton saveButton { "SAVE" }, loadButton { "LOAD" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    juce::String shownName;
    msr::ui::MSRLookAndFeel lnf;
    msr::ui::Knob room, stereo, damping, wet;
    juce::HyperlinkButton link { "creativeaudiotools.com", juce::URL ("https://creativeaudiotools.com") };
};
