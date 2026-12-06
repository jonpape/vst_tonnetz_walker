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
        place (*c, 32 + (k % 6) * 48, 222 + (k / 6) * 32, 40, 24);
        roots.push_back (c);
        help[c] = [this] { return "Base tone" + dot + choices::notes[(int) proc.apvts.getRawParameterValue (pid::root)->load()]
                                  + dot + "the walk starts here when no note is coming in (or Follow is off)"; };
    }
    rootGroup = std::make_unique<ParamChips> (*s.getParameter (pid::root), roots);

    // 16 numbered path slots: two columns of raised pads on the right
    for (int k = 0; k < tz::kSlots; ++k)
    {
        auto* pad = slotPads.add (new Pad (k + 1));
        place (*pad, 794 + (k % 2) * 71, 94 + (k / 2) * 34, 63, 28);
        pad->onClick = [this, k] { slotAttach->setValueAsCompleteGesture ((float) k); };
        pad->onDoubleClick = [this, k] { startRename (k); };
        help[pad] = [this, k] { return "Path slot " + pad2 (k + 1) + dot + proc.getSlot (k).name + dot + "click to play and edit this walk" + dot + "double-click to name it"; };
    }
    slotAttach = std::make_unique<juce::ParameterAttachment> (*s.getParameter (pid::slot), [this] (float v)
    {
        const int k = juce::roundToInt (v);
        for (int m = 0; m < slotPads.size(); ++m) { slotPads[m]->selected = m == k; slotPads[m]->repaint(); }
        lattice.recentre();
    });
    slotAttach->sendInitialUpdate();

    // Reverse, clear, reset, mode
    place (revButton, 38, 324, 32, 32);
    revAttach = std::make_unique<juce::ParameterAttachment> (*s.getParameter (pid::reverse), [this] (float v) { revButton.lit = v > 0.5f; revButton.repaint(); });
    revAttach->sendInitialUpdate();
    revButton.onClick = [this] { revAttach->setValueAsCompleteGesture (proc.isReversed() ? 0.0f : 1.0f); };
    help[&revButton] = [this] { return juce::String ("Reverse") + dot + (proc.isReversed() ? "on" : "off") + dot + "keeps the first note and plays the rest backwards (F C A" + arrow.trim() + " F A C)"; };

    place (clearButton, 85, 324, 32, 32);
    clearButton.onClick = [this] { proc.setSlot (proc.currentSlot(), tz::Path {}, "Custom"); lattice.recentre(); };
    help[&clearButton] = [] { return juce::String ("Clear") + dot + "empties this slot to the base tone only, so you can draw a new walk"; };

    place (resetButton, 132, 324, 32, 32);
    resetButton.onClick = [this]
    {
        if (juce::ModifierKeys::currentModifiers.isShiftDown())
        {
            for (int k = 0; k < tz::kSlots; ++k) proc.resetSlot (k);
            flash ("All 16 slots are back to their original walks.");
        }
        else
        {
            proc.resetSlot (proc.currentSlot());
            flash ("Slot " + pad2 (proc.currentSlot() + 1) + " is back to " + tz::defaultSlotPreset (proc.currentSlot()) + ".");
        }
        lattice.recentre();
        refresh();
    };
    help[&resetButton] = [this] { return "Reset" + dot + "puts slot " + pad2 (proc.currentSlot() + 1) + "'s original walk (" + tz::defaultSlotPreset (proc.currentSlot())
                                         + ") back" + dot + "Shift-click resets all 16 slots"; };

    std::vector<Chip*> modes;
    for (int k = 0; k < 3; ++k)
    {
        auto* c = modeChips.add (new Chip (choices::modes[k]));
        place (*c, 178 + k * 48, 328, 42, 24);
        modes.push_back (c);
        help[c] = [] { return juce::String ("Mode") + dot + "Arp plays the notes one at a time" + dot + "Triad steps through the chords the walk passes" + dot + "Chord strikes it all at once"; };
    }
    modeGroup = std::make_unique<ParamChips> (*s.getParameter (pid::mode), modes, [this] (int) { lattice.refresh(); });
    for (int k = 0; k < 3; ++k)
        modeChips[k]->onClick = [this, k]
        {
            modeGroup->click (k);
            // Chords need room to ring: switching away from Arp slows a fast rate to 1/4
            if (k != tz::Arp && (int) proc.apvts.getRawParameterValue (pid::rate)->load() >= choices::kRate16th)
                setParam (pid::rate, (float) choices::kRateQuarter);
        };

    // Play row
    place (rate, 28, 414, 48, 56);
    place (gate, 84, 414, 48, 56);
    place (octave, 140, 414, 48, 56);
    place (tempo, 196, 414, 48, 56);
    place (playButton, 260, 418, 32, 32);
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
    place (lattice, 332, 94, 446, 398);
    lattice.onMessage = [this] (const juce::String& m) { flash (m); };
    lattice.onEdited = [this] { lattice.refresh(); repaint (displayBox.toNearestInt()); };
    lattice.recentre();

    // Output, under the slot pads
    place (followChip, 794, 398, 64, 24);
    place (syncChip, 864, 398, 64, 24);
    place (voiceChip, 794, 438, 46, 24);
    followGroup = std::make_unique<ParamChips> (*s.getParameter (pid::follow), std::vector<Chip*> { &followChip });
    syncGroup = std::make_unique<ParamChips> (*s.getParameter (pid::sync), std::vector<Chip*> { &syncChip });
    voiceGroup = std::make_unique<ParamChips> (*s.getParameter (pid::voice), std::vector<Chip*> { &voiceChip });
    help[&followChip] = [] { return juce::String ("Follow") + dot + "each incoming note becomes the base tone" + dot + "off: notes only start and stop the walk from the panel's base tone"; };
    help[&syncChip] = [] { return juce::String ("Sync") + dot + "lock the steps to Live's tempo and grid" + dot + "off: run free at the Tempo knob"; };
    help[&voiceChip] = [] { return juce::String ("Voice") + dot + "the built-in sound" + dot + "turn it off when another track plays the MIDI out (channel 1)"; };
    place (level, 842, 430, 44, 56);
    place (tone, 886, 430, 44, 56);

    // Pad naming: a small text field over the pad
    nameField.setFont (tracked (mono (10.0f), 0.08f));
    nameField.setJustification (juce::Justification::centred);
    nameField.setInputRestrictions (TonnetzWalkerProcessor::kMaxNameLength);
    nameField.setColour (juce::TextEditor::backgroundColourId, colours::white);
    nameField.setColour (juce::TextEditor::textColourId, colours::ink);
    nameField.setColour (juce::TextEditor::outlineColourId, colours::skyDeep);
    nameField.setColour (juce::TextEditor::focusedOutlineColourId, colours::skyDeep);
    nameField.setColour (juce::TextEditor::highlightColourId, colours::sky);
    nameField.setColour (juce::CaretComponent::caretColourId, colours::ink);
    nameField.setIndents (2, 4);
    nameField.onReturnKey = [this] { finishRename (true); };
    nameField.onEscapeKey = [this] { finishRename (false); };
    nameField.onFocusLost = [this] { finishRename (true); };
    addChildComponent (nameField);


    addMouseListener (this, true);
    refresh();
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


void Panel::startRename (int slotIndex)
{
    renaming = slotIndex;
    const auto s = proc.getSlot (slotIndex);
    nameField.setText (s.named ? s.name : juce::String(), false);
    nameField.setBounds (slotPads[slotIndex]->getBounds().reduced (3, 4).withTrimmedTop (10));
    nameField.setVisible (true);
    nameField.toFront (true);
    nameField.grabKeyboardFocus();
    nameField.selectAll();
}

void Panel::finishRename (bool save)
{
    if (renaming < 0) return;
    const int k = renaming;
    renaming = -1;
    if (save)
    {
        proc.renameSlot (k, nameField.getText());
        flash ("Slot " + pad2 (k + 1) + " is now " + proc.getSlot (k).padLabel() + ".");
    }
    nameField.setVisible (false);
    refresh();
    repaint (displayBox.toNearestInt());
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

    for (int k = 0; k < slotPads.size(); ++k)
    {
        const juce::String shortName = proc.getSlot (k).padLabel();
        if (slotPads[k]->shortName != shortName) { slotPads[k]->shortName = shortName; slotPads[k]->repaint(); }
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
    g.drawText (juce::String::fromUTF8 ("TW-2 \xc2\xb7 TONNETZ PATH SEQUENCER"), kW - 432, 22, 400, 12, juce::Justification::centredRight);
    g.setColour (brushed);
    g.fillRect (0, 55, kW, 1);
    g.fillRect (0, kH - 33, kW, 1);

    // Soft shadows under every raised part: display, lattice panel, keys and buttons (knobs draw their own)
    dropShadow (g, displayBox, 4.0f);
    dropShadow (g, lattice.getBounds().toFloat(), 6.0f);
    for (auto* child : getChildren())
        if (child->isVisible() && (dynamic_cast<juce::Button*> (child) != nullptr))
            dropShadow (g, child->getBounds().toFloat().reduced (0.5f), 3.0f);

    paintDisplay (g, displayBox);

    drawSection (g, { 32, 200, 284, 14 }, "Base tone");
    drawSection (g, { 32, 302, 284, 14 }, "Path");
    drawLabel (g, { 24, 360, 60, 12 }, "Reverse");
    drawLabel (g, { 71, 360, 60, 12 }, "Clear");
    drawLabel (g, { 118, 360, 60, 12 }, "Reset");
    drawLabel (g, { 178, 360, 138, 12 }, "Mode");
    drawSection (g, { 32, 392, 284, 14 }, "Play");
    drawLabel (g, { 252, 458, 48, 12 }, "Play");

    drawSection (g, { 332, 72, 446, 14 }, "Lattice");
    drawSection (g, { 794, 376, 134, 14 }, "Output");
    drawSection (g, { 794, 72, 134, 14 }, "Path slots");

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
