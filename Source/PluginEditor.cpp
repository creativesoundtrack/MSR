// Minimal Simple Reverb by Creative Audio Tools - editor (4 knobs).
#include "PluginEditor.h"

using namespace msr::ui;

MinimalSimpleReverbAudioProcessorEditor::MinimalSimpleReverbAudioProcessorEditor (MinimalSimpleReverbAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      room (p.apvts, msr::ids::room, "Room"),
      stereo (p.apvts, msr::ids::stereo, "Stereo"),
      damping (p.apvts, msr::ids::damping, "Damping"),
      wet (p.apvts, msr::ids::wet, "Wet")
{
    setLookAndFeel (&lnf);
    for (auto* k : { &room, &stereo, &damping, &wet })
        addAndMakeVisible (*k);
    link.setFont (fontOf (11.0f), false, juce::Justification::centredRight);
    link.setColour (juce::HyperlinkButton::textColourId, col::gold);
    link.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (link);
    presetBox.setJustificationType (juce::Justification::centredLeft);
    presetBox.setTextWhenNothingSelected ("Default");
    presetBox.onChange = [this] {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id <= msr::kNumFactory)
            loadFactory (id - 1);
        else if (id >= 1000 && id - 1000 < userFiles.size())
            loadFile (userFiles[id - 1000]);
    };
    saveButton.onClick = [this] { saveDialog(); };
    loadButton.onClick = [this] { loadDialog(); };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (saveButton);
    addAndMakeVisible (loadButton);
    rebuildMenu();
    updateComboText();
    startTimerHz (8);
    setSize (kW, kH);
}

MinimalSimpleReverbAudioProcessorEditor::~MinimalSimpleReverbAudioProcessorEditor()
{
    stopTimer();
    chooser.reset();
    setLookAndFeel (nullptr);
}

void MinimalSimpleReverbAudioProcessorEditor::rebuildMenu()
{
    presetBox.clear (juce::dontSendNotification);
    int id = 1;
    for (const auto& f : msr::factoryPresets())
        presetBox.addItem (f.name, id++);
    userFiles = msr::presetfile::userPresets();
    if (! userFiles.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("User presets");
        for (int i = 0; i < userFiles.size(); ++i)
            presetBox.addItem (userFiles[i].getFileNameWithoutExtension(), 1000 + i);
    }
}

void MinimalSimpleReverbAudioProcessorEditor::loadFactory (int index)
{
    const auto& f = msr::factoryPresets()[(size_t) index];
    proc.applyPreset (f.v, f.name);
    updateComboText();
}

void MinimalSimpleReverbAudioProcessorEditor::loadFile (const juce::File& f)
{
    msr::PresetValues v;
    juce::String name;
    const auto err = msr::presetfile::read (f, v, name);
    if (err.isNotEmpty())
    {
        showMessage (err);
        updateComboText();
        return;
    }
    proc.applyPreset (v, name);
    updateComboText();
}

void MinimalSimpleReverbAudioProcessorEditor::showMessage (const juce::String& text)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Minimal Simple Reverb", text);
}

void MinimalSimpleReverbAudioProcessorEditor::saveDialog()
{
    auto dir = msr::presetfile::userFolder();
    dir.createDirectory();
    const auto base = proc.presetStillMatches() ? proc.presetName() : juce::String ("My Preset");
    chooser = std::make_unique<juce::FileChooser> ("Save preset", dir.getChildFile (base + msr::presetfile::extension),
                                                   msr::presetfile::wildcard);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<MinimalSimpleReverbAudioProcessorEditor> (this)] (const juce::FileChooser& fc) {
                              if (safe == nullptr)
                                  return;
                              auto f = fc.getResult();
                              if (f == juce::File())
                                  return;
                              f = f.withFileExtension (msr::presetfile::extension);
                              const auto name = f.getFileNameWithoutExtension();
                              if (! msr::presetfile::write (f, safe->proc.currentValues(), name))
                              {
                                  safe->showMessage ("The preset could not be saved here.");
                                  return;
                              }
                              safe->proc.tagPreset (name, safe->proc.currentValues());
                              safe->rebuildMenu();
                              safe->updateComboText();
                          });
}

void MinimalSimpleReverbAudioProcessorEditor::loadDialog()
{
    auto dir = msr::presetfile::userFolder();
    chooser = std::make_unique<juce::FileChooser> ("Load preset", dir.isDirectory() ? dir : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   msr::presetfile::wildcard);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<MinimalSimpleReverbAudioProcessorEditor> (this)] (const juce::FileChooser& fc) {
                              if (safe == nullptr)
                                  return;
                              const auto f = fc.getResult();
                              if (f != juce::File())
                                  safe->loadFile (f);
                          });
}

// Shows the preset name while the knobs still match it, "Custom" as soon as a knob is moved.
void MinimalSimpleReverbAudioProcessorEditor::updateComboText()
{
    const juce::String text = proc.presetStillMatches() ? proc.presetName() : juce::String ("Custom");
    if (text != shownName)
    {
        shownName = text;
        presetBox.setText (text, juce::dontSendNotification);
    }
}

void MinimalSimpleReverbAudioProcessorEditor::timerCallback()
{
    updateComboText();
}

void MinimalSimpleReverbAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);

    // header
    juce::ColourGradient hg (col::panelHi, 0, 0, col::bg, 0, 70.0f, false);
    g.setGradientFill (hg);
    g.fillRect (0, 0, kW, 70);
    g.setColour (col::border);
    g.drawHorizontalLine (70, 0.0f, (float) kW);

    // logo: a gold ring with a reverb-decay stroke (same as Scoring Stage Reverb 2)
    const juce::Rectangle<float> logo (22.0f, 14.0f, 42.0f, 42.0f);
    g.setColour (col::amber);
    g.drawEllipse (logo, 2.2f);
    juce::Path wave;
    wave.startNewSubPath (logo.getX() + 8.0f, logo.getCentreY());
    for (int i = 1; i <= 24; ++i)
    {
        const float x = logo.getX() + 8.0f + (float) i * 1.1f;
        const float amp = 13.0f * std::exp (-0.13f * (float) i);
        wave.lineTo (x, logo.getCentreY() + amp * std::sin ((float) i * 1.2f));
    }
    g.setColour (col::gold);
    g.strokePath (wave, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (col::text);
    g.setFont (fontOf (24.0f, true));
    g.drawText ("MINIMAL SIMPLE REVERB", 78, 12, 390, 30, juce::Justification::centredLeft);
    g.setColour (col::gold);
    g.setFont (fontOf (12.0f));
    g.drawText (juce::String ("BY CREATIVE AUDIO TOOLS  -  v") + JucePlugin_VersionString, 80, 40, 360, 16,
                juce::Justification::centredLeft);

    // knob panel
    const juce::Rectangle<float> panel (20.0f, 124.0f, (float) kW - 40.0f, 190.0f);
    g.setColour (col::panel);
    g.fillRoundedRectangle (panel, 8.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (panel.reduced (0.5f), 8.0f, 1.0f);

    // footer
    g.setColour (col::textDim);
    g.setFont (fontOf (11.0f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9")) + " 2026 Creative Audio Tools. All rights reserved.",
                20, 324, 280, 24, juce::Justification::centredLeft);
}

void MinimalSimpleReverbAudioProcessorEditor::resized()
{
    presetBox.setBounds (20, 84, 250, 28);
    saveButton.setBounds (kW - 20 - 160 - 8, 84, 76, 28);
    loadButton.setBounds (kW - 20 - 76, 84, 76, 28);
    auto area = juce::Rectangle<int> (20, 124, kW - 40, 190).reduced (8, 14);
    link.setBounds (kW - 20 - 170, 324, 170, 24);
    const int w = area.getWidth() / 4;
    for (auto* k : { &room, &stereo, &damping, &wet })
        k->setBounds (area.removeFromLeft (w).reduced (4, 0));
}
