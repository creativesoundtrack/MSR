// Minimal Simple Reverb by Creative Audio Tools - editor (4 knobs).
#include "PluginEditor.h"

using namespace msr::ui;

MinimalSimpleReverbAudioProcessorEditor::MinimalSimpleReverbAudioProcessorEditor (MinimalSimpleReverbAudioProcessor& p)
    : AudioProcessorEditor (&p),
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
    setSize (kW, kH);
}

MinimalSimpleReverbAudioProcessorEditor::~MinimalSimpleReverbAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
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
    const juce::Rectangle<float> panel (20.0f, 90.0f, (float) kW - 40.0f, 190.0f);
    g.setColour (col::panel);
    g.fillRoundedRectangle (panel, 8.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (panel.reduced (0.5f), 8.0f, 1.0f);

    // footer
    g.setColour (col::textDim);
    g.setFont (fontOf (11.0f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9")) + " 2026 Creative Audio Tools. All rights reserved.",
                20, 292, 280, 24, juce::Justification::centredLeft);
}

void MinimalSimpleReverbAudioProcessorEditor::resized()
{
    auto area = juce::Rectangle<int> (20, 90, kW - 40, 190).reduced (8, 14);
    link.setBounds (kW - 20 - 170, 292, 170, 24);
    const int w = area.getWidth() / 4;
    for (auto* k : { &room, &stereo, &damping, &wet })
        k->setBounds (area.removeFromLeft (w).reduced (4, 0));
}
