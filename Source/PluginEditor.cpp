#include "PluginEditor.h"

namespace ui
{
namespace
{
    const juce::String dot = juce::String::fromUTF8 (" \xc2\xb7 ");
    const juce::String arrow = juce::String::fromUTF8 (" \xe2\x86\x92 ");
    const char* kDefaultHelp = "Click an outlined neighbour to extend the walk \xc2\xb7 click the last note to remove it \xc2\xb7 play notes in to walk from them";

    // Live names MIDI 60 as C3
    juce::String noteWithOctave (int midi) { return juce::String (tz::noteName (midi)) + juce::String (midi / 12 - 2); }
    juce::String pad2 (int v) { return juce::String (v).paddedLeft ('0', 2); }
}

Panel::Panel (TonnetzWalkerProcessor& p)
    : proc (p),
      rate (p.apvts, pid::rate, "Rate"), gate (p.apvts, pid::gate, "Gate"), octave (p.apvts, pid::octave, "Octave"),
      tempo (p.apvts, pid::tempo, "Tempo"), level (p.apvts, pid::level, "Level"), tone (p.apvts, pid::tone, "Tone"),
      lattice (p)
{
    setSize (kW, kH);
    footer = juce::String::fromUTF8 (kDefaultHelp);
    auto& s = proc.apvts;

    // Base tone: 12 chips in two rows
    std::vector<Chip*> roots;
    for (int k = 0; k < 12; ++k)
    {
        auto* c = rootChips.add (new Chip (choices::notes[k], false));
        place (*c, 32 + (k % 6) * 48, 214 + (k / 6) * 32, 40, 24);
        roots.push_back (c);
        help[c] = [this] { return "Base tone" + dot + choices::notes[(int) proc.apvts.getRawParameterValue (pid::root)->load()]
                                  + dot + "the walk starts here when no note is coming in (or Follow is off)"; };
    }
    rootGroup = std::make_unique<ParamChips> (*s.getParameter (pid::root), roots);

    // Path slots
    std::vector<Chip*> slotList;
    for (int k = 0; k < tz::kSlots; ++k)
    {
        auto* c = slotChips.add (new Chip (pad2 (k + 1)));
        place (*c, 32 + k * 48, 308, 40, 24);
        slotList.push_back (c);
        help[c] = [this, k] { return "Path slot " + pad2 (k + 1) + dot + proc.getSlot (k).name + dot + "six stored walks, switchable by automation"; };
    }
    slotGroup = std::make_unique<ParamChips> (*s.getParameter (pid::slot), slotList, [this] (int) { lattice.recentre(); });

    // Reverse, clear, mode
    place (revButton, 40, 344, 32, 32);
    revAttach = std::make_unique<juce::ParameterAttachment> (*s.getParameter (pid::reverse), [this] (float v) { revButton.lit = v > 0.5f; revButton.repaint(); });
    revAttach->sendInitialUpdate();
    revButton.onClick = [this] { revAttach->setValueAsCompleteGesture (proc.isReversed() ? 0.0f : 1.0f); };
    help[&revButton] = [this] { return juce::String ("Reverse") + dot + (proc.isReversed() ? "on" : "off") + dot + "keeps the first note and plays the rest backwards (F C A" + arrow.trim() + " F A C)"; };

    place (clearButton, 100, 344, 32, 32);
    clearButton.onClick = [this] { proc.setSlot (proc.currentSlot(), tz::Path {}, "Custom"); lattice.recentre(); };
    help[&clearButton] = [] { return juce::String ("Clear") + dot + "resets this slot to the base tone only"; };

    std::vector<Chip*> modes;
    for (int k = 0; k < 3; ++k)
    {
        auto* c = modeChips.add (new Chip (choices::modes[k]));
        place (*c, 148 + k * 56, 348, 52, 24);
        modes.push_back (c);
        help[c] = [] { return juce::String ("Mode") + dot + "Arp plays the notes one at a time" + dot + "Triad steps through the chords the walk passes" + dot + "Chord strikes it all at once"; };
    }
    modeGroup = std::make_unique<ParamChips> (*s.getParameter (pid::mode), modes, [this] (int m) { rebuildPresets (m); lattice.refresh(); });
    for (int k = 0; k < 3; ++k)
        modeChips[k]->onClick = [this, k]
        {
            modeGroup->click (k);
            // Chords need room to ring: switching away from Arp slows a fast rate to 1/4
            if (k != tz::Arp && (int) proc.apvts.getRawParameterValue (pid::rate)->load() >= choices::kRate16th)
                setParam (pid::rate, (float) choices::kRateQuarter);
        };

    // Play row
    place (rate, 28, 430, 48, 56);
    place (gate, 84, 430, 48, 56);
    place (octave, 140, 430, 48, 56);
    place (tempo, 196, 430, 48, 56);
    place (playButton, 260, 434, 32, 32);
    playAttach = std::make_unique<juce::ParameterAttachment> (*s.getParameter (pid::play), [this] (float v) { playButton.lit = v > 0.5f; playButton.repaint(); });
    playAttach->sendInitialUpdate();
    playButton.onClick = [this] { playAttach->setValueAsCompleteGesture (proc.apvts.getRawParameterValue (pid::play)->load() > 0.5f ? 0.0f : 1.0f); };
    help[&playButton] = [this] { return juce::String ("Play") + dot + (proc.apvts.getRawParameterValue (pid::play)->load() > 0.5f ? "latched" : "off")
                                        + dot + "loops the walk without a key held"; };

    for (auto* k : { &rate, &gate, &octave, &tempo, &level, &tone })
        help[k] = [k] { return k->paramName() + dot + k->valueText(); };
    auto knobHelp = [this] (Knob* k, juce::String extra) { help[k] = [k, extra] { return k->paramName() + dot + k->valueText() + dot + extra; }; };
    knobHelp (&rate, "step length in note values of the tempo" + dot + "1/2 to 1/32, with triplets");
    knobHelp (&gate, "note length as a share of each step" + dot + "100 % plays legato");
    knobHelp (&octave, "register of the base tone from the panel" + dot + "C1 to C5 (Live's naming, C3 = middle C)");
    knobHelp (&tempo, "used when Sync is off, or when Live is stopped and has no tempo" + dot + "60 to 180 BPM");
    knobHelp (&level, "built-in voice volume" + dot + "MIDI out is not affected");
    knobHelp (&tone, "built-in voice brightness");

    // Lattice
    place (lattice, 332, 94, 446, 296);
    lattice.onMessage = [this] (const juce::String& m) { flash (m); };
    lattice.onEdited = [this] { lattice.refresh(); repaint (displayBox.toNearestInt()); };
    lattice.recentre();

    // Output strip
    place (followChip, 332, 436, 68, 24);
    place (syncChip, 408, 436, 52, 24);
    place (voiceChip, 468, 436, 60, 24);
    followGroup = std::make_unique<ParamChips> (*s.getParameter (pid::follow), std::vector<Chip*> { &followChip });
    syncGroup = std::make_unique<ParamChips> (*s.getParameter (pid::sync), std::vector<Chip*> { &syncChip });
    voiceGroup = std::make_unique<ParamChips> (*s.getParameter (pid::voice), std::vector<Chip*> { &voiceChip });
    help[&followChip] = [] { return juce::String ("Follow") + dot + "each incoming note becomes the base tone" + dot + "off: notes only start and stop the walk from the panel's base tone"; };
    help[&syncChip] = [] { return juce::String ("Sync") + dot + "lock the steps to Live's tempo and grid" + dot + "off: run free at the Tempo knob"; };
    help[&voiceChip] = [] { return juce::String ("Voice") + dot + "the built-in sound" + dot + "turn it off when another track plays the MIDI out"; };
    place (level, 548, 430, 48, 56);
    place (tone, 604, 430, 48, 56);

    rebuildPresets (proc.currentMode());

    addMouseListener (this, true);
}

Panel::~Panel() { removeMouseListener (this); }

void Panel::setParam (const char* id, float value)
{
    if (auto* param = proc.apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (value));
        param->endChangeGesture();
    }
}

void Panel::rebuildPresets (int mode)
{
    if (mode == listedMode) return;
    listedMode = mode;
    presetChips.clear();
    presetIndex.clear();
    const auto& list = tz::presets();
    int row = 0;
    for (int k = 0; k < (int) list.size(); ++k)
    {
        if (! tz::presetSuits (list[(size_t) k], mode)) continue;
        auto* c = presetChips.add (new Chip (list[(size_t) k].name));
        c->outlineOnly = true;
        c->leftAligned = true;
        place (*c, 794, 94 + row * 26, 134, 24);
        presetIndex.push_back (k);
        c->onClick = [this, k] { proc.loadPreset (k, proc.currentSlot()); lattice.recentre(); repaint (displayBox.toNearestInt()); };
        help[c] = [this, k] { const auto& pr = tz::presets()[(size_t) k];
                              return juce::String (pr.name) + dot + pr.description + dot + "click to load into slot " + pad2 (proc.currentSlot() + 1); };
        ++row;
    }
    repaint (794, 72, 134, 20);
}

void Panel::flash (const juce::String& text)
{
    footer = text;
    flashUntil = juce::Time::getMillisecondCounter() + 2600;
    repaint (0, kH - 32, kW, 32);
}

void Panel::showHelp (juce::Component* c, juce::Point<int> panelPos)
{
    if (juce::Time::getMillisecondCounter() < flashUntil) return;
    juce::String text;
    if (c == &lattice) text = lattice.helpAt ((panelPos - lattice.getPosition()).toFloat());
    for (auto* x = c; text.isEmpty() && x != nullptr && x != this; x = x->getParentComponent())
        if (auto it = help.find (x); it != help.end()) text = it->second();
    if (text.isEmpty()) text = juce::String::fromUTF8 (kDefaultHelp);
    if (text != footer) { footer = text; repaint (0, kH - 32, kW, 32); }
}

void Panel::mouseMove (const juce::MouseEvent& e)
{
    showHelp (e.eventComponent, e.getEventRelativeTo (this).getPosition());
}

void Panel::mouseExit (const juce::MouseEvent& e)
{
    if (e.eventComponent == this) showHelp (nullptr, {});
}

//==============================================================================
juce::String Panel::displaySignature() const
{
    const auto slot = proc.getSlot (proc.currentSlot());
    juce::String sig;
    for (int k = 0; k < slot.path.n; ++k) sig << slot.path[k].i << ',' << slot.path[k].j << ';';
    sig << slot.name << proc.currentMode() << (proc.isReversed() ? 'r' : 'f') << proc.effectiveBase()
        << '|' << (proc.ui.running.load() ? proc.ui.step.load() : -1) << '|' << juce::roundToInt (proc.ui.bpm.load())
        << '|' << (int) proc.apvts.getRawParameterValue (pid::rate)->load() << proc.currentSlot();
    return sig;
}

void Panel::refresh()
{
    lattice.refresh();
    const auto sig = displaySignature();
    if (sig != lastDisplay) { lastDisplay = sig; repaint (displayBox.toNearestInt()); }

    const auto name = proc.getSlot (proc.currentSlot()).name;
    for (size_t k = 0; k < presetIndex.size(); ++k)
    {
        const bool on = name == tz::presets()[(size_t) presetIndex[k]].name;
        if (presetChips[(int) k]->selected != on) { presetChips[(int) k]->selected = on; presetChips[(int) k]->repaint(); }
    }
    if (flashUntil != 0 && juce::Time::getMillisecondCounter() >= flashUntil)
    {
        flashUntil = 0;
        footer = juce::String::fromUTF8 (kDefaultHelp);
        repaint (0, kH - 32, kW, 32);
    }
}

void Panel::paintDisplay (juce::Graphics& g, juce::Rectangle<float> box)
{
    using namespace colours;
    g.setColour (ink);
    g.fillRoundedRectangle (box, 4.0f);
    auto r = box.reduced (12.0f);

    const int mode = proc.currentMode();
    const auto slot = proc.getSlot (proc.currentSlot());
    const auto order = tz::ordered (slot.path, proc.isReversed());
    const int base = proc.effectiveBase(), basePc = tz::mod12 (base);
    const bool running = proc.ui.running.load();
    const int step = running ? proc.ui.step.load() : -1;
    const int rateIdx = juce::jlimit (0, 6, (int) proc.apvts.getRawParameterValue (pid::rate)->load());

    juce::String status = pad2 (proc.currentSlot() + 1) + dot + choices::modes[mode].toUpperCase() + dot + (proc.isReversed() ? "REV" : "FWD")
                          + dot + choices::rates[rateIdx] + dot + juce::String (juce::roundToInt (proc.ui.bpm.load())) + " BPM";
    juce::String big, counter, line;
    if (mode == tz::Arp)
    {
        const auto v = tz::stackVoicing (order, base);
        big = noteWithOctave (step >= 0 && step < order.n ? v[(size_t) step] : base);
        counter = step >= 0 ? "STEP " + pad2 (step + 1) + "/" + pad2 (order.n) : juce::String (order.n) + (order.n == 1 ? " NOTE" : " NOTES");
        juce::StringArray names;
        for (int k = 0; k < order.n; ++k) names.add (tz::noteName (basePc + tz::offsetOf (order[k])));
        line = names.joinIntoString (arrow);
    }
    else if (mode == tz::Triad)
    {
        const auto w = tz::triadWindows (order);
        auto chordName = [&] (int k) { const auto& win = w.w[(size_t) k]; return juce::String (tz::noteName (basePc + win.rootPc)) + tz::qualitySuffix (win.quality); };
        const int k = step >= 0 && step < w.n ? step : 0;
        big = w.n > 0 ? chordName (k) : juce::String::fromUTF8 ("\xe2\x80\x94");
        counter = w.n == 0 ? "NO TRIADS" : (step >= 0 ? "CHORD " + pad2 (k + 1) + "/" + pad2 (w.n) : juce::String (w.n) + " CHORDS");
        juce::StringArray names;
        for (int m = 0; m < w.n; ++m) names.add (chordName (m));
        line = w.n > 0 ? names.joinIntoString (arrow) : "Zigzag so each 3 notes make a triangle";
    }
    else
    {
        const int pi = tz::presetIndex (slot.name.toRawUTF8());
        const char* sym = pi >= 0 ? tz::presets()[(size_t) pi].symbol : nullptr;
        big = sym != nullptr ? juce::String (tz::noteName (basePc)) + sym : noteWithOctave (base);
        counter = juce::String (order.n) + (order.n == 1 ? " NOTE" : " NOTES");
        juce::StringArray names;
        for (int k = 0; k < order.n; ++k) names.add (tz::noteName (basePc + tz::offsetOf (order[k])));
        line = names.joinIntoString (" + ");
    }

    g.setColour (paper);
    g.setFont (tracked (mono (10.0f), 0.08f));
    g.drawText (status, r.removeFromTop (12.0f), juce::Justification::centredLeft, true);
    auto bottom = r.removeFromBottom (16.0f);
    auto right = r.removeFromRight (128.0f);
    g.setFont (mono (big.length() > 6 ? 20.0f : 28.0f));
    g.drawText (big, r, juce::Justification::centredLeft, true);
    auto rc = right.withSizeKeepingCentre (right.getWidth(), 26.0f);
    g.setFont (tracked (mono (10.0f), 0.08f));
    g.drawText (counter, rc.removeFromTop (12.0f), juce::Justification::centredRight, true);
    rc.removeFromTop (2.0f);
    g.setColour (brushed);
    g.setFont (tracked (mono (9.0f), 0.08f));
    g.drawText (slot.name.toUpperCase(), rc, juce::Justification::centredRight, true);
    g.setColour (paper);
    g.setFont (mono (12.0f));
    g.drawText (line, bottom, juce::Justification::centredLeft, true);
}

void Panel::paint (juce::Graphics& g)
{
    using namespace colours;
    g.fillAll (paper);

    // Header
    g.setColour (ink);
    g.setFont (tracked (sans (20.0f), -0.01f));
    g.drawText ("Tonnetz Walker", 32, 16, 400, 24, juce::Justification::centredLeft);
    g.setFont (tracked (mono (10.0f), 0.08f));
    g.drawText (juce::String::fromUTF8 ("TW-1 \xc2\xb7 TONNETZ PATH SEQUENCER"), kW - 432, 22, 400, 12, juce::Justification::centredRight);
    g.setColour (brushed);
    g.fillRect (0, 55, kW, 1);
    g.fillRect (0, kH - 33, kW, 1);

    paintDisplay (g, displayBox);

    drawSection (g, { 32, 192, 284, 14 }, "Base tone");
    drawSection (g, { 32, 286, 284, 14 }, "Path slot");
    drawLabel (g, { 16, 380, 80, 12 }, "Reverse");
    drawLabel (g, { 92, 380, 48, 12 }, "Clear");
    drawLabel (g, { 148, 380, 164, 12 }, "Mode");
    drawSection (g, { 32, 408, 284, 14 }, "Play");
    drawLabel (g, { 252, 474, 48, 12 }, "Play");

    drawSection (g, { 332, 72, 446, 14 }, "Lattice");
    drawSection (g, { 332, 406, 446, 14 }, "Output");
    g.setFont (tracked (mono (9.0f), 0.08f));
    g.setColour (graphite);
    g.drawText ("MIDI OUT", 676, 436, 102, 12, juce::Justification::centredRight);
    g.drawText ("CHANNEL 1", 676, 450, 102, 12, juce::Justification::centredRight);
    drawSection (g, { 794, 72, 134, 14 }, choices::modes[juce::jmax (0, listedMode)] + " presets");

    // Footer help
    g.setColour (ink);
    g.setFont (sansBody (12.0f));
    g.drawText (footer, 32, kH - 32, kW - 64, 32, juce::Justification::centredLeft, true);

    // Hairline hardware edge
    g.setColour (shadow);
    g.drawRect (getLocalBounds(), 1);
}
} // namespace ui

//==============================================================================
TonnetzWalkerEditor::TonnetzWalkerEditor (TonnetzWalkerProcessor& p) : AudioProcessorEditor (&p), panel (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (ui::Panel::kW / 2, ui::Panel::kH / 2, ui::Panel::kW * 2, ui::Panel::kH * 2);
    getConstrainer()->setFixedAspectRatio ((double) ui::Panel::kW / (double) ui::Panel::kH);
    setSize (ui::Panel::kW, ui::Panel::kH);
    startTimerHz (30);
}

TonnetzWalkerEditor::~TonnetzWalkerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TonnetzWalkerEditor::resized()
{
    const float scale = (float) getWidth() / (float) ui::Panel::kW;
    panel.setTransform (juce::AffineTransform::scale (scale));
    panel.setBounds (0, 0, ui::Panel::kW, ui::Panel::kH);
}
