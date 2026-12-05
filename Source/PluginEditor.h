#pragma once
#include "PluginProcessor.h"
#include "ui/Widgets.h"
#include "ui/Lattice.h"
#include <map>

namespace ui
{
// The 960 x 540 panel, drawn at design size and scaled by the editor
class Panel : public juce::Component
{
public:
    static constexpr int kW = 960, kH = 540;
    explicit Panel (TonnetzWalkerProcessor&);
    ~Panel() override;
    void paint (juce::Graphics&) override;
    void resized() override {}
    void refresh();

    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override { }
    void mouseExit (const juce::MouseEvent&) override;

private:
    void place (juce::Component& c, int x, int y, int w, int h) { addAndMakeVisible (c); c.setBounds (x, y, w, h); }
    void paintDisplay (juce::Graphics&, juce::Rectangle<float>);
    juce::String displaySignature() const;
    void rebuildPresets (int mode);
    void showHelp (juce::Component* c, juce::Point<int> panelPos);
    void flash (const juce::String& text);
    void setParam (const char* id, float value);

    TonnetzWalkerProcessor& proc;
    juce::OwnedArray<Chip> rootChips, slotChips, modeChips, presetChips;
    Chip followChip { "Follow" }, syncChip { "Sync" }, voiceChip { "Voice" };
    std::unique_ptr<ParamChips> rootGroup, slotGroup, modeGroup, followGroup, syncGroup, voiceGroup;
    IconButton revButton { IconButton::Reverse }, clearButton { IconButton::Clear }, playButton { IconButton::Play };
    std::unique_ptr<juce::ParameterAttachment> revAttach, playAttach;
    Knob rate, gate, octave, tempo, level, tone;
    Lattice lattice;
    std::vector<int> presetIndex;
    int listedMode = -1;

    std::map<juce::Component*, std::function<juce::String()>> help;
    juce::String footer, lastDisplay;
    juce::uint32 flashUntil = 0;
    const juce::Rectangle<float> displayBox { 32.0f, 72.0f, 284.0f, 104.0f };
};
} // namespace ui

class TonnetzWalkerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TonnetzWalkerEditor (TonnetzWalkerProcessor&);
    ~TonnetzWalkerEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (ui::colours::paper); }
    void resized() override;

private:
    void timerCallback() override { panel.refresh(); }
    ui::Look look;
    ui::Panel panel;
};
