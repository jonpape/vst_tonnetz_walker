#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"
#include <functional>

namespace ui
{
// Draws knobs to the guide: silver cap, white top highlight, Ink indicator, Brushed track with Ink arc, 7 ticks
class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Font getPopupMenuFont() override { return mono (12.0f); }
};

// Rectangular chip: Paper fill with an Ink border; selected = Ink fill with Paper text
class Chip : public juce::Button
{
public:
    explicit Chip (const juce::String& caption, bool uppercase = true);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    bool selected = false;
    bool outlineOnly = false;   // brushed border instead of Ink (preset rows)
    bool leftAligned = false;
private:
    bool upper;
};

// 32 px hardware button with a line icon; pressed = Ink face with Paper glyph
class IconButton : public juce::Button
{
public:
    enum Icon { Reverse, Clear, Reset, Play };
    explicit IconButton (Icon i) : juce::Button ({}), icon (i) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    bool lit = false;
private:
    Icon icon;
};

// Numbered slot pad: a raised key with the slot number and the walk's short name
class Pad : public juce::Button
{
public:
    explicit Pad (int number);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }
    std::function<void()> onDoubleClick;
    bool selected = false;
    juce::String shortName;
private:
    int number;
};

// A choice or bool parameter driving a group of chips (or one toggle chip)
class ParamChips
{
public:
    ParamChips (juce::RangedAudioParameter& param, std::vector<Chip*> chips, std::function<void (int)> onChange = {});
    void click (int index);
    int value() const { return current; }
private:
    std::vector<Chip*> chips;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    std::function<void (int)> onChange;
    int current = 0;
};

// Knob with its caption underneath, bound to a parameter
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& caption);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::String valueText() const { return param->getCurrentValueAsText(); }
    juce::String paramName() const { return param->getName (40); }
    juce::Slider slider;
private:
    juce::String caption;
    juce::RangedAudioParameter* param;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};
} // namespace ui
