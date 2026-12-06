#include "Widgets.h"
#include <BinaryData.h>

namespace ui
{
namespace
{
    juce::Typeface::Ptr face (const void* data, size_t size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, size);
    }
    juce::Font make (const juce::Typeface::Ptr& tf, float px)
    {
        return juce::Font (juce::FontOptions (tf).withPointHeight (px));
    }
}

juce::Font sans (float px)
{
    static const auto tf = face (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
    return make (tf, px);
}
juce::Font sansBody (float px)
{
    static const auto tf = face (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize);
    return make (tf, px);
}
juce::Font mono (float px)
{
    static const auto tf = face (BinaryData::IBMPlexMonoMedium_ttf, BinaryData::IBMPlexMonoMedium_ttfSize);
    return make (tf, px);
}
juce::Font tracked (juce::Font f, float em)
{
    f.setExtraKerningFactor (em);
    return f;
}

void drawSection (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
{
    const auto font = tracked (sans (11.0f), 0.12f);
    const auto text = title.toUpperCase();
    g.setFont (font);
    g.setColour (colours::graphite);
    g.drawText (text, r, juce::Justification::centredLeft, false);
    const float w = juce::GlyphArrangement::getStringWidth (font, text);
    g.setColour (colours::brushed);
    g.fillRect (r.getX() + w + 8.0f, r.getCentreY(), juce::jmax (0.0f, r.getWidth() - w - 8.0f), 1.0f);
}

void dropShadow (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    juce::Path p;
    p.addRoundedRectangle (r, corner);
    juce::DropShadow (juce::Colours::black.withAlpha (0.10f), 10, { 0, 4 }).drawForPath (g, p);
    juce::DropShadow (juce::Colours::black.withAlpha (0.16f), 3, { 0, 1 }).drawForPath (g, p);
}

void dropShadowCircle (juce::Graphics& g, juce::Point<float> c, float radius)
{
    juce::Path p;
    p.addEllipse (c.x - radius, c.y - radius, radius * 2, radius * 2);
    juce::DropShadow (juce::Colours::black.withAlpha (0.12f), 9, { 0, 4 }).drawForPath (g, p);
    juce::DropShadow (juce::Colours::black.withAlpha (0.18f), 3, { 0, 1 }).drawForPath (g, p);
}

void drawLabel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Justification j, juce::Colour c)
{
    g.setFont (tracked (mono (10.0f), 0.08f));
    g.setColour (c);
    g.drawText (text.toUpperCase(), r, j, false);
}

//==============================================================================
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, colours::paper);
    setColour (juce::PopupMenu::textColourId, colours::ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::ink);
    setColour (juce::PopupMenu::highlightedTextColourId, colours::paper);
    setColour (juce::BubbleComponent::backgroundColourId, colours::ink);
    setColour (juce::BubbleComponent::outlineColourId, colours::ink);
    setColour (juce::TooltipWindow::textColourId, colours::paper);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider&)
{
    using namespace colours;
    const auto c = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    const float s = (float) juce::jmin (w, h) / 40.0f;                 // drawn on a 40 px grid
    const float start = -0.75f * juce::MathConstants<float>::pi, end = 0.75f * juce::MathConstants<float>::pi;
    const float angle = start + pos * (end - start);
    auto at = [&] (float r, float a) { return juce::Point<float> (c.x + r * s * std::sin (a), c.y - r * s * std::cos (a)); };

    g.setColour (graphite);                                               // 7 ticks over the 270 degree sweep
    for (int k = 0; k < 7; ++k)
    {
        const float a = start + (end - start) * (float) k / 6.0f;
        g.drawLine ({ at (16.5f, a), at (19.5f, a) }, 1.0f);
    }
    juce::Path track, arc;
    track.addCentredArc (c.x, c.y, 14.0f * s, 14.0f * s, 0.0f, start, end, true);
    g.setColour (brushed);
    g.strokePath (track, juce::PathStrokeType (2.0f * s));
    if (pos > 0.001f)
    {
        arc.addCentredArc (c.x, c.y, 14.0f * s, 14.0f * s, 0.0f, start, angle, true);
        g.setColour (ink);
        g.strokePath (arc, juce::PathStrokeType (2.0f * s));
    }
    const float r = 11.0f * s;
    dropShadowCircle (g, c, r);
    g.setColour (silver);
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (brushed);
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.0f);
    juce::Path hi;                                                         // top highlight
    hi.addCentredArc (c.x, c.y, r - 1.0f, r - 1.0f, 0.0f, -0.87f, 0.87f, true);
    g.setColour (white);
    g.strokePath (hi, juce::PathStrokeType (1.0f));
    // Pointer: light blue with a deeper blue edge so it reads on the silver cap
    g.setColour (skyDeep);
    g.drawLine ({ at (2.5f, angle), at (9.0f, angle) }, 4.0f * s);
    g.setColour (sky);
    g.drawLine ({ at (3.0f, angle), at (8.5f, angle) }, 2.2f * s);
}

//==============================================================================
Chip::Chip (const juce::String& caption, bool uppercase) : juce::Button (caption), upper (uppercase)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Chip::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    using namespace colours;
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    // A raised key: light face, white top highlight, brushed edge (the shadow is drawn by the panel)
    g.setColour (selected ? sky : keyFace);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (selected ? skyDeep : (highlighted ? ink : brushed));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (selected ? sky.brighter (0.35f) : white);
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 3.0f, r.getRight() - 3.0f);
    g.setFont (tracked (mono (10.0f), outlineOnly ? 0.06f : 0.08f));
    g.setColour (ink);
    const auto shown = upper ? getButtonText().toUpperCase() : getButtonText();
    if (leftAligned) g.drawText (shown, r.reduced (8.0f, 0.0f), juce::Justification::centredLeft, true);
    else             g.drawText (shown, r, juce::Justification::centred, false);
    if (hasKeyboardFocus (false))
    {
        g.setColour (ink);
        g.drawRoundedRectangle (r.expanded (1.5f), 3.0f, 1.0f);
    }
}

Pad::Pad (int n) : juce::Button (juce::String (n).paddedLeft ('0', 2)), number (n)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Pad::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    using namespace colours;
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (down) r = r.translated (0.0f, 1.0f);
    g.setColour (selected ? sky : keyFace);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (selected ? skyDeep : (highlighted ? ink : brushed));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (selected ? sky.brighter (0.35f) : white);
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 3.0f, r.getRight() - 3.0f);
    g.setColour (ink);
    g.setFont (tracked (mono (11.0f), 0.04f));
    g.drawText (juce::String (number).paddedLeft ('0', 2), r.withHeight (14.0f).translated (0.0f, 2.0f), juce::Justification::centred);
    g.setFont (tracked (mono (9.0f), 0.08f));
    g.setColour (selected ? ink : graphite.darker (0.25f));
    g.drawText (shortName, r.withTrimmedTop (15.0f).withHeight (10.0f).reduced (3.0f, 0.0f), juce::Justification::centred, true);
}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    using namespace colours;
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = lit || down;
    g.setColour (on ? sky : silver);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (on ? skyDeep : (highlighted ? ink : brushed));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (on ? sky.brighter (0.35f) : white);
    g.drawHorizontalLine (1, r.getX() + 3.0f, r.getRight() - 3.0f);
    const auto glyph = ink;
    const auto c = r.getCentre();
    juce::Path p;
    juce::PathStrokeType stroke (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (glyph);
    switch (icon)
    {
        case Reverse:
            p.startNewSubPath (c.x - 6, c.y - 3); p.lineTo (c.x + 5, c.y - 3);
            p.startNewSubPath (c.x + 2, c.y - 6); p.lineTo (c.x + 5, c.y - 3); p.lineTo (c.x + 2, c.y);
            p.startNewSubPath (c.x + 6, c.y + 3); p.lineTo (c.x - 5, c.y + 3);
            p.startNewSubPath (c.x - 2, c.y);     p.lineTo (c.x - 5, c.y + 3); p.lineTo (c.x - 2, c.y + 6);
            g.strokePath (p, stroke);
            break;
        case Clear:
            p.startNewSubPath (c.x - 4, c.y - 4); p.lineTo (c.x + 4, c.y + 4);
            p.startNewSubPath (c.x + 4, c.y - 4); p.lineTo (c.x - 4, c.y + 4);
            g.strokePath (p, stroke);
            break;
        case Reset:   // circular arrow
            p.addCentredArc (c.x, c.y, 5.0f, 5.0f, 0.0f, -2.2f, 2.9f, true);
            p.startNewSubPath (c.x - 5.5f, c.y - 6.0f);
            p.lineTo (c.x - 5.5f, c.y - 2.0f);
            p.lineTo (c.x - 1.5f, c.y - 2.0f);
            g.strokePath (p, stroke);
            break;
        case Play:
            p.addTriangle (c.x - 3, c.y - 5, c.x - 3, c.y + 5, c.x + 5, c.y);
            g.fillPath (p);
            break;
    }
}

//==============================================================================
ParamChips::ParamChips (juce::RangedAudioParameter& param, std::vector<Chip*> c, std::function<void (int)> cb)
    : chips (std::move (c)), onChange (std::move (cb))
{
    attachment = std::make_unique<juce::ParameterAttachment> (param, [this] (float v)
    {
        current = juce::roundToInt (v);
        if (chips.size() == 1) chips[0]->selected = current != 0;
        else for (size_t k = 0; k < chips.size(); ++k) chips[k]->selected = (int) k == current;
        for (auto* chip : chips) chip->repaint();
        if (onChange) onChange (current);
    });
    for (size_t k = 0; k < chips.size(); ++k)
        chips[k]->onClick = [this, k] { click (chips.size() == 1 ? (current != 0 ? 0 : 1) : (int) k); };
    attachment->sendInitialUpdate();
}

void ParamChips::click (int index) { attachment->setValueAsCompleteGesture ((float) index); }

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& cap)
    : caption (cap), param (state.getParameter (paramId))
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setMouseDragSensitivity (160);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
    slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void Knob::resized() { slider.setBounds (getLocalBounds().withHeight (40).withSizeKeepingCentre (40, 40)); }

void Knob::paint (juce::Graphics& g)
{
    drawLabel (g, { 0.0f, 44.0f, (float) getWidth(), 12.0f }, caption);
}
} // namespace ui
