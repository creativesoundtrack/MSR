// Minimal Simple Reverb by Creative Audio Tools - look & feel shared with Scoring Stage Reverb 2
// (black/anthracite with amber accents, JUCE system font).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace msr::ui
{
namespace col
{
    inline const juce::Colour bg { 0xff0b0b0d };
    inline const juce::Colour panel { 0xff15161a };
    inline const juce::Colour panelHi { 0xff1d1e23 };
    inline const juce::Colour border { 0xff2b2c32 };
    inline const juce::Colour text { 0xffdcd8cf };
    inline const juce::Colour textDim { 0xff8d8a82 };
    inline const juce::Colour amber { 0xffe8a33d };
    inline const juce::Colour orange { 0xfff0782a };
    inline const juce::Colour gold { 0xffc9a45c };
} // namespace col

inline juce::Font fontOf (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

class MSRLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MSRLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, col::bg);
        setColour (juce::Slider::textBoxTextColourId, col::text);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, col::amber.withAlpha (0.4f));
        setColour (juce::Label::textColourId, col::text);
        setColour (juce::TextEditor::backgroundColourId, col::bg);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::TextEditor::outlineColourId, col::border);
        setColour (juce::TextEditor::focusedOutlineColourId, col::amber);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (fontOf (13.0f));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
                           juce::Slider& s) override
    {
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = start + pos * (end - start);
        const bool active = s.isEnabled();

        juce::Path track;
        track.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, end, true);
        g.setColour (col::border);
        g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, start, angle, true);
        juce::ColourGradient grad (col::gold, c.x - r, c.y + r, col::orange, c.x + r, c.y - r, false);
        g.setGradientFill (grad);
        g.strokePath (arc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float br = r - 8.0f;
        juce::ColourGradient body (juce::Colour (0xff34353b), c.x - br * 0.4f, c.y - br * 0.6f, juce::Colour (0xff131417),
                                   c.x + br * 0.5f, c.y + br * 0.7f, false);
        g.setGradientFill (body);
        g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        g.setColour ((s.isMouseOverOrDragging() ? col::amber : col::border).withAlpha (active ? 1.0f : 0.4f));
        g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.2f);

        juce::Path p;
        p.addRoundedRectangle (-1.6f, -br + 4.0f, 3.2f, br * 0.45f, 1.5f);
        g.setColour (active ? col::amber : col::textDim);
        g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }
};
} // namespace msr::ui
