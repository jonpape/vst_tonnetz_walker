#pragma once
// Bauhaus Modern design tokens (see the project's design guidelines): warm greys, Ink, one Signal Orange.
#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
namespace colours
{
    const juce::Colour paper    { 0xffF2F2EE };   // window background, panel face
    const juce::Colour silver   { 0xffD4D5D0 };   // control housings
    const juce::Colour brushed  { 0xffB1B0AD };   // dividers, tracks, borders
    const juce::Colour graphite { 0xff85847E };   // secondary labels, ticks
    const juce::Colour ink      { 0xff1E1E1C };   // primary text, displays
    const juce::Colour signal   { 0xffE8552B };   // the single accent
    const juce::Colour white    { 0xffFEFEFE };   // top highlights only
    const juce::Colour shadow   { 0xff565556 };   // hairline hardware edges
    // v2: selected state. A light blue opposite Signal Orange on the colour wheel, plus a deeper edge
    const juce::Colour sky      { 0xff96CEE8 };
    const juce::Colour skyDeep  { 0xff3A8DB8 };
    const juce::Colour keyFace  { 0xffF9F9F6 };   // raised key face (between Paper and Pure White)
}

// Soft drop shadow under raised parts (keys, knobs, panels): short and diffuse, light from above
void dropShadow (juce::Graphics&, juce::Rectangle<float> r, float corner);
void dropShadowCircle (juce::Graphics&, juce::Point<float> centre, float radius);

juce::Font sans (float px);       // Inter SemiBold, size in CSS pixels
juce::Font sansBody (float px);   // Inter Regular
juce::Font mono (float px);       // IBM Plex Mono Medium (tabular figures)
juce::Font tracked (juce::Font f, float em);

// Uppercase section header with a rule running to the section edge
void drawSection (juce::Graphics&, juce::Rectangle<float> r, const juce::String& title);
// 10 px mono uppercase caption
void drawLabel (juce::Graphics&, juce::Rectangle<float> r, const juce::String& text,
                juce::Justification j = juce::Justification::centred, juce::Colour c = colours::ink);
} // namespace ui
