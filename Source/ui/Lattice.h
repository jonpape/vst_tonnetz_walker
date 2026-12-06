#pragma once
#include "Theme.h"
#include "Tonnetz.h"
#include <functional>

class TonnetzWalkerProcessor;

namespace ui
{
// The Tonnetz itself: fifths left to right, major thirds up-right, minor thirds down-right. Click an
// outlined neighbour of the path's last note to extend the walk; click the last note to remove it.
class Lattice : public juce::Component
{
public:
    explicit Lattice (TonnetzWalkerProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    // Re-centres the view on the current slot's path (after loading a preset or switching slot)
    void recentre();
    // Called by the editor's timer: repaints only when something it draws has changed
    void refresh();
    juce::String helpAt (juce::Point<float>) const;
    // true when every note of the walk and all its neighbours are inside the box
    bool walkFits() const;
    float zoomLevel() const { return zoom; }

    std::function<void (const juce::String&)> onMessage;   // short notices for the help footer
    std::function<void()> onEdited;

private:
    static constexpr float W = 60.0f, H = 51.96f, R = 16.0f, kLegend = 14.0f;
    juce::Point<float> toScreen (tz::Coord c) const;
    bool hit (juce::Point<float> pos, tz::Coord& out) const;
    void visibleNodes (std::vector<tz::Coord>& out) const;
    bool inside (juce::Point<float> p) const;

    TonnetzWalkerProcessor& proc;
    juce::Point<float> view;     // lattice-space centre of the view (in units of W horizontally, H vertically)
    float zoom = 1.0f;
    juce::Point<float> mouse { -1000.0f, -1000.0f };
    juce::String signature;
};
} // namespace ui
