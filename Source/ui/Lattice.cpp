#include "Lattice.h"
#include "Widgets.h"
#include "../PluginProcessor.h"

namespace ui
{
Lattice::Lattice (TonnetzWalkerProcessor& p) : proc (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Point<float> Lattice::toScreen (tz::Coord c) const
{
    return { (float) getWidth() * 0.5f + ((float) c.i + (float) c.j * 0.5f - view.x) * W * zoom,
             ((float) getHeight() - kLegend) * 0.5f - ((float) c.j - view.y) * H * zoom };
}

bool Lattice::inside (juce::Point<float> p) const
{
    return p.x >= R + 4.0f && p.x <= (float) getWidth() - R - 4.0f && p.y >= R + 4.0f && p.y <= (float) getHeight() - kLegend - R - 4.0f;
}

void Lattice::visibleNodes (std::vector<tz::Coord>& out) const
{
    out.clear();
    const int rows = (int) std::ceil ((float) getHeight() / (H * zoom) * 0.5f) + 1;
    const int cols = (int) std::ceil ((float) getWidth() / (W * zoom) * 0.5f) + 2;
    const int j0 = (int) std::round (view.y);
    for (int j = j0 - rows; j <= j0 + rows; ++j)
    {
        const int i0 = (int) std::round (view.x - (float) j * 0.5f);
        for (int i = i0 - cols; i <= i0 + cols; ++i)
            if (inside (toScreen ({ i, j }))) out.push_back ({ i, j });
    }
}

bool Lattice::hit (juce::Point<float> pos, tz::Coord& out) const
{
    std::vector<tz::Coord> nodes;
    visibleNodes (nodes);
    for (auto c : nodes)
        if (toScreen (c).getDistanceFrom (pos) <= R + 2.0f) { out = c; return true; }
    return false;
}

// Zoom to fit: the whole walk plus one ring of neighbours (the notes it could step to next)
void Lattice::recentre()
{
    if (getWidth() <= 0) return;
    const auto path = proc.getSlot (proc.currentSlot()).path;
    float x0 = 1.0e6f, x1 = -1.0e6f, j0 = 1.0e6f, j1 = -1.0e6f;
    for (int k = 0; k < path.n; ++k)
    {
        const float x = (float) path[k].i + (float) path[k].j * 0.5f, j = (float) path[k].j;
        x0 = juce::jmin (x0, x); x1 = juce::jmax (x1, x); j0 = juce::jmin (j0, j); j1 = juce::jmax (j1, j);
    }
    x0 -= 1.0f; x1 += 1.0f; j0 -= 1.0f; j1 += 1.0f;
    constexpr float margin = 22.0f;
    zoom = juce::jmin (1.0f, ((float) getWidth() - 2 * margin) / ((x1 - x0) * W), ((float) getHeight() - kLegend - 2 * margin) / ((j1 - j0) * H));
    view = { (x0 + x1) * 0.5f, (j0 + j1) * 0.5f };
    signature.clear();
    repaint();
}

bool Lattice::walkFits() const
{
    const auto path = proc.getSlot (proc.currentSlot()).path;
    for (int k = 0; k < path.n; ++k)
        for (auto d : { tz::Coord { 0, 0 }, tz::Coord { 1, 0 }, tz::Coord { -1, 0 }, tz::Coord { 0, 1 }, tz::Coord { 0, -1 }, tz::Coord { 1, -1 }, tz::Coord { -1, 1 } })
            if (! inside (toScreen ({ path[k].i + d.i, path[k].j + d.j }))) return false;
    return true;
}

void Lattice::refresh()
{
    const auto slot = proc.getSlot (proc.currentSlot());
    juce::String sig;
    for (int k = 0; k < slot.path.n; ++k) sig << slot.path[k].i << ',' << slot.path[k].j << ';';
    sig << proc.currentSlot() << proc.currentMode() << (proc.isReversed() ? 'r' : 'f') << tz::mod12 (proc.effectiveBase())
        << '|' << (proc.ui.running.load() ? proc.ui.step.load() : -1) << '|' << proc.ui.serial.load() << '|' << view.x << ',' << view.y << ',' << zoom;
    tz::Coord over;
    if (hit (mouse, over)) sig << '|' << over.i << ',' << over.j;
    if (sig != signature) { signature = sig; repaint(); }
}

void Lattice::paint (juce::Graphics& g)
{
    using namespace colours;
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (paper);
    g.fillRoundedRectangle (bounds, 6.0f);

    const auto slot = proc.getSlot (proc.currentSlot());
    const auto order = tz::ordered (slot.path, proc.isReversed());
    const int mode = proc.currentMode();
    const int basePc = tz::mod12 (proc.effectiveBase());
    auto pcOf = [&] (tz::Coord c) { return tz::mod12 (basePc + tz::offsetOf (c)); };

    std::vector<tz::Coord> nodes;
    visibleNodes (nodes);
    auto visible = [&] (tz::Coord c) { return inside (toScreen (c)); };

    // What is sounding: one note (Arp), one triangle (Triad), or the base tone as the chord strikes (Chord)
    bool litNode = false, litTri = false;
    tz::Coord lit;
    std::array<tz::Coord, 3> tri {};
    const int step = proc.ui.running.load() ? proc.ui.step.load() : -1;
    if (step >= 0)
    {
        if (mode == tz::Arp && step < order.n) { lit = order[step]; litNode = true; }
        else if (mode == tz::Triad)
        {
            const auto w = tz::triadWindows (order);
            if (step < w.n)
            {
                const auto& win = w.w[(size_t) step];
                if (win.isTriangle()) { tri = win.q; litTri = true; }
                else { lit = win.q[2]; litNode = true; }
            }
        }
        else if (mode == tz::Chord) { lit = {}; litNode = true; }
    }

    // Edges
    g.setColour (brushed);
    for (auto c : nodes)
    {
        const auto a = toScreen (c);
        for (auto d : { tz::Coord { 1, 0 }, tz::Coord { 0, 1 }, tz::Coord { -1, 1 } })
        {
            const tz::Coord o { c.i + d.i, c.j + d.j };
            if (visible (o)) g.drawLine ({ a, toScreen (o) }, 1.0f);
        }
    }

    // Triad names inside each triangle (upper = major, lower = minor); hidden when zoomed out
    g.setFont (tracked (mono (9.0f), 0.04f));
    g.setColour (graphite);
    const float dx = W * zoom, dy = H * zoom;
    for (auto c : nodes)
    {
        if (zoom <= 0.8f) break;
        const tz::Coord r { c.i + 1, c.j }, up { c.i, c.j + 1 }, dn { c.i + 1, c.j - 1 };
        const auto a = toScreen (c);
        if (visible (r) && visible (up))
            g.drawText (tz::noteName (pcOf (c)), juce::Rectangle<float> (40.0f, 12.0f).withCentre ({ a.x + dx * 0.5f, a.y - dy / 3.0f }), juce::Justification::centred);
        if (visible (r) && visible (dn))
            g.drawText (juce::String (tz::noteName (pcOf (c))) + "m", juce::Rectangle<float> (40.0f, 12.0f).withCentre ({ a.x + dx * 0.5f, a.y + dy / 3.0f }), juce::Justification::centred);
    }

    if (litTri)
    {
        juce::Path p;
        p.addTriangle (toScreen (tri[0]), toScreen (tri[1]), toScreen (tri[2]));
        g.setColour (signal.withAlpha (0.4f));
        g.fillPath (p);
        g.setColour (signal);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
    }

    // The walk, with arrowheads
    g.setColour (ink);
    for (int k = 1; k < order.n; ++k)
    {
        const auto a = toScreen (order[k - 1]), b = toScreen (order[k]);
        const auto d = b - a;
        const float len = juce::jmax (1.0f, d.getDistanceFromOrigin());
        const juce::Point<float> u (d.x / len, d.y / len), nrm (-u.y, u.x);
        const auto s = a + u * (R + 1.0f), e = b - u * (R + 3.0f);
        g.drawLine ({ s, e }, 2.0f);
        juce::Path head;
        head.startNewSubPath (e - u * 6.0f + nrm * 4.0f);
        head.lineTo (e);
        head.lineTo (e - u * 6.0f - nrm * 4.0f);
        g.strokePath (head, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
    }

    // Nodes
    tz::Coord over;
    const bool hovering = hit (mouse, over);
    for (auto c : nodes)
    {
        const auto p = toScreen (c);
        const auto box = juce::Rectangle<float> (2 * R, 2 * R).withCentre (p);
        const bool inPath = order.contains (c), isRoot = c == tz::Coord {};
        const bool isLit = litNode && c == lit;
        const bool candidate = slot.path.canAppend (c);

        juce::Colour fill = silver, edge = brushed, text = ink;
        float edgeW = 1.0f;
        if (candidate) edge = ink;
        if (inPath) { fill = paper; edge = ink; edgeW = 2.0f; }
        if (isRoot) { fill = ink; edge = ink; text = paper; }
        if (isLit)
        {
            for (int k = 3; k >= 1; --k)   // soft 8-12 px glow
            {
                g.setColour (signal.withAlpha (0.13f));
                g.fillEllipse (box.expanded ((float) k * 2.5f));
            }
            fill = signal; edge = signal; text = ink;
        }
        if (hovering && c == over && ! isLit) { edge = ink; edgeW = 2.0f; }

        g.setColour (fill);
        g.fillEllipse (box);
        g.setColour (edge);
        g.drawEllipse (box.reduced (edgeW * 0.5f), edgeW);
        g.setColour (text);
        g.setFont (mono (11.0f));
        g.drawText (tz::noteName (pcOf (c)), box, juce::Justification::centred);
    }

    // Step numbers beside each note of the walk
    if (order.n > 1)
    {
        g.setFont (mono (9.0f));
        g.setColour (ink);
        for (int k = 0; k < order.n; ++k)
        {
            bool first = true;
            for (int m = 0; m < k; ++m) if (order[m] == order[k]) first = false;
            if (! first || ! visible (order[k])) continue;
            const auto p = toScreen (order[k]);
            g.drawText (juce::String (k + 1).paddedLeft ('0', 2), juce::Rectangle<float> (16.0f, 10.0f).withCentre ({ p.x + 19.0f, p.y - 18.0f }), juce::Justification::centred);
        }
    }

    g.setFont (tracked (mono (9.0f), 0.08f));
    g.setColour (graphite);
    g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92 5TH  \xc2\xb7  \xe2\x86\x97 MAJ 3RD  \xc2\xb7  \xe2\x86\x98 MIN 3RD"),
                juce::Rectangle<float> (12.0f, bounds.getBottom() - 16.0f, 240.0f, 12.0f), juce::Justification::centredLeft);
    if (zoom < 0.995f)
        g.drawText ("ZOOM " + juce::String (juce::roundToInt (zoom * 100.0f)) + " %",
                    juce::Rectangle<float> (bounds.getRight() - 112.0f, bounds.getBottom() - 16.0f, 100.0f, 12.0f), juce::Justification::centredRight);

    g.setColour (brushed);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);
}

void Lattice::mouseDown (const juce::MouseEvent& e)
{
    tz::Coord c;
    if (! hit (e.position, c)) return;
    const int index = proc.currentSlot();
    auto slot = proc.getSlot (index);
    auto& path = slot.path;
    const int basePc = tz::mod12 (proc.effectiveBase());
    const juce::String lastName = tz::noteName (basePc + tz::offsetOf (path.last()));

    if (c == path.last())
    {
        if (path.n > 1) { path.removeLast(); proc.editSlot (index, path); if (! walkFits()) recentre(); if (onEdited) onEdited(); }
        return;
    }
    if (path.contains (c))
    {
        if (onMessage) onMessage ("That note is already in the walk. Pick an outlined neighbour of " + lastName + ".");
        return;
    }
    if (path.n >= tz::kMaxNotes)
    {
        if (onMessage) onMessage ("A walk holds up to 8 notes. Click the last note to remove it, or Clear.");
        return;
    }
    if (! tz::adjacent (path.last(), c))
    {
        if (onMessage) onMessage ("Walks move one lattice step at a time: pick an outlined neighbour of " + lastName + ".");
        return;
    }
    path.append (c);
    proc.editSlot (index, path);
    if (! walkFits()) recentre();   // only re-zoom when the walk or its next steps would leave the box
    if (onEdited) onEdited();
}

void Lattice::mouseMove (const juce::MouseEvent& e) { mouse = e.position; refresh(); }
void Lattice::mouseExit (const juce::MouseEvent&) { mouse = { -1000.0f, -1000.0f }; refresh(); }

juce::String Lattice::helpAt (juce::Point<float> pos) const
{
    tz::Coord c;
    if (! hit (pos, c)) return {};
    const auto slot = proc.getSlot (proc.currentSlot());
    const auto& path = slot.path;
    const int basePc = tz::mod12 (proc.effectiveBase());
    const int off = tz::offsetOf (c);
    const auto dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
    juce::String t = juce::String (tz::noteName (basePc + off)) + dot + tz::intervalName (off);
    if (off != 0) t << " above " << tz::noteName (basePc);
    if (c == path.last() && path.n > 1) t << dot << "click to remove this step";
    else if (path.canAppend (c))
        t << dot << tz::moveName (path.last(), c) << " from " << tz::noteName (basePc + tz::offsetOf (path.last())) << dot << "click to add";
    return t;
}
} // namespace ui
