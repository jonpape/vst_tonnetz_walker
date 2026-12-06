#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr int kChannel = 1;

    juce::String pathToString (const tz::Path& path)
    {
        juce::StringArray parts;
        for (int k = 0; k < path.n; ++k) parts.add (juce::String (path[k].i) + "," + juce::String (path[k].j));
        return parts.joinIntoString (";");
    }

    bool pathFromString (const juce::String& text, tz::Path& out)
    {
        tz::Path path;
        path.n = 0;
        for (auto& part : juce::StringArray::fromTokens (text, ";", ""))
        {
            auto ij = juce::StringArray::fromTokens (part, ",", "");
            if (ij.size() != 2 || path.n >= tz::kMaxNotes) return false;
            path.c[(size_t) path.n++] = { ij[0].getIntValue(), ij[1].getIntValue() };
        }
        if (! path.isValid()) return false;
        out = path;
        return true;
    }
}

TonnetzWalkerProcessor::TonnetzWalkerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TonnetzWalker", createParameterLayout())
{
    for (int k = 0; k < tz::kSlots; ++k)
    {
        const auto& preset = tz::presets()[(size_t) tz::presetIndex (tz::defaultSlotPreset (k))];
        slots[(size_t) k] = { preset.path, preset.name };
        audioPaths[(size_t) k] = preset.path;
    }
}

bool TonnetzWalkerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

//==============================================================================
TonnetzWalkerProcessor::SlotData TonnetzWalkerProcessor::getSlot (int index) const
{
    const juce::SpinLock::ScopedLockType lock (slotLock);
    return slots[(size_t) juce::jlimit (0, tz::kSlots - 1, index)];
}

void TonnetzWalkerProcessor::setSlot (int index, const tz::Path& path, const juce::String& name, bool named)
{
    if (! path.isValid()) return;
    const juce::SpinLock::ScopedLockType lock (slotLock);
    slots[(size_t) juce::jlimit (0, tz::kSlots - 1, index)] = { path, name, named };
}

void TonnetzWalkerProcessor::editSlot (int index, const tz::Path& path)
{
    const auto s = getSlot (index);
    setSlot (index, path, s.named ? s.name : juce::String ("Custom"), s.named);
}

void TonnetzWalkerProcessor::renameSlot (int index, const juce::String& name)
{
    const auto s = getSlot (index);
    const auto clean = name.removeCharacters ("\r\n\t").trim().substring (0, kMaxNameLength);
    if (clean.isEmpty()) setSlot (index, s.path, "Custom", false);
    else                 setSlot (index, s.path, clean, true);
}

void TonnetzWalkerProcessor::resetSlot (int index)
{
    loadPreset (tz::presetIndex (tz::defaultSlotPreset (index)), index);
}

void TonnetzWalkerProcessor::loadPreset (int presetIndex, int slotIndex)
{
    if (! juce::isPositiveAndBelow (presetIndex, (int) tz::presets().size())) return;
    const auto& preset = tz::presets()[(size_t) presetIndex];
    setSlot (slotIndex, preset.path, preset.name);
}

int TonnetzWalkerProcessor::panelBase() const
{
    return 12 * ((int) p (pid::octave)->load() + 3) + (int) p (pid::root)->load();
}

//==============================================================================
void TonnetzWalkerProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    synth.prepare (sr);
    level.reset (sr, 0.05);
    level.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p (pid::level)->load()));
    heldCount = 0;
    activeCount = 0;
    stickyNote = -1;
    stepIndex = -1;
    lastIndex = -1;
    triggerNow = false;
    wasRunning = false;
    playWas = p (pid::play)->load() > 0.5f;
    lastRoot = (int) p (pid::root)->load();
}

void TonnetzWalkerProcessor::sendOn (juce::MidiBuffer& out, int sample, int note, float vel)
{
    note = juce::jlimit (0, 127, note);
    out.addEvent (juce::MidiMessage::noteOn (kChannel, note, juce::jlimit (0.01f, 1.0f, vel)), sample);
    if (p (pid::voice)->load() > 0.5f) synth.noteOn (note, vel);
}

void TonnetzWalkerProcessor::sendOff (juce::MidiBuffer& out, int sample, int note)
{
    note = juce::jlimit (0, 127, note);
    out.addEvent (juce::MidiMessage::noteOff (kChannel, note), sample);
    synth.noteOff (note);
}

void TonnetzWalkerProcessor::releaseAll (juce::MidiBuffer& out, int sample)
{
    for (int k = 0; k < activeCount; ++k) sendOff (out, sample, active[(size_t) k].note);
    activeCount = 0;
}

void TonnetzWalkerProcessor::fireStep (juce::MidiBuffer& out, int sample, double beat, double rateBeats)
{
    releaseAll (out, sample);
    const int slot = currentSlot(), mode = currentMode();
    const auto order = tz::ordered (audioPaths[(size_t) slot], isReversed());
    const int base = ui.base.load();

    // Find the length of the cycle first so the step index wraps cleanly when the path or mode changes
    const auto probe = tz::stepAt (order, mode, base, 0);
    if (probe.length <= 0) { ui.step.store (-1); return; }
    stepIndex = (stepIndex + 1) % probe.length;
    const auto step = tz::stepAt (order, mode, base, stepIndex);

    const float gate = p (pid::gate)->load();
    const double offBeat = gate >= 0.99f ? 1.0e12 : beat + gate * rateBeats;
    const float vel = heldCount > 0 ? held[(size_t) heldCount - 1].vel : stickyVel;
    for (int k = 0; k < step.count && activeCount < (int) active.size(); ++k)
    {
        sendOn (out, sample, step.notes[(size_t) k], vel);
        active[(size_t) activeCount++] = { juce::jlimit (0, 127, step.notes[(size_t) k]), offBeat };
    }
    ui.step.store (stepIndex);
    ui.serial.fetch_add (1);
}

void TonnetzWalkerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    // Pick up slot edits from the editor (skip this block if the editor holds the lock)
    if (slotLock.tryEnter())
    {
        for (int k = 0; k < tz::kSlots; ++k) audioPaths[(size_t) k] = slots[(size_t) k].path;
        slotLock.exit();
    }

    // Transport and tempo
    const bool sync = p (pid::sync)->load() > 0.5f;
    double bpm = p (pid::tempo)->load(), ppq = 0.0;
    bool hostPlaying = false, havePpq = false;
    if (sync)
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = *b;
                if (auto q = pos->getPpqPosition()) { ppq = *q; havePpq = true; }
                hostPlaying = pos->getIsPlaying();
            }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    const double beatsPerSample = bpm / 60.0 / sr;
    const bool onHostGrid = sync && hostPlaying && havePpq;
    const double beat0 = onHostGrid ? ppq : freeBeats;
    freeBeats = beat0 + beatsPerSample * n;
    ui.bpm.store ((float) bpm);
    ui.hostSync.store (onHostGrid);

    const double rateBeats = choices::rateBeats[juce::jlimit (0, 6, (int) p (pid::rate)->load())];
    // A grid line within 30 ms of a fresh trigger is skipped (no flams). Measured in samples, never in song
    // position, because Live's song position jumps backwards at every loop point.
    const long long minGapSamples = (long long) (0.03 * sr);
    const bool follow = p (pid::follow)->load() > 0.5f;
    const bool play = p (pid::play)->load() > 0.5f;
    const bool voiceOn = p (pid::voice)->load() > 0.5f;
    if (voiceWas && ! voiceOn) synth.allOff (true);
    voiceWas = voiceOn;

    // A new base tone on the panel replaces the last input note
    const int root = (int) p (pid::root)->load();
    if (root != lastRoot) { stickyNote = -1; lastRoot = root; }
    if (play && ! playWas) { triggerNow = true; stepIndex = -1; }
    playWas = play;

    juce::MidiBuffer out;
    auto updateBase = [&]
    {
        int base = panelBase();
        if (follow)
        {
            if (heldCount > 0) base = held[(size_t) heldCount - 1].note;
            else if (stickyNote >= 0) base = stickyNote;
        }
        ui.base.store (base);
    };
    updateBase();

    if (beat0 < lastBeat - 1.0e-6) // host jumped backwards (loop): let nothing hang
    {
        releaseAll (out, 0);
        lastIndex = -1;
    }

    auto it = midi.begin();
    for (int i = 0; i < n; ++i)
    {
        const double beat = beat0 + beatsPerSample * i;
        const long long now = sampleClock + i;

        // Events at this sample: note-offs first, so a clip note that ends exactly where the next one
        // starts never cancels the new note
        const auto first = it;
        while (it != midi.end() && (*it).samplePosition <= i) ++it;
        for (int pass = 0; pass < 2; ++pass)
        for (auto e = first; e != it; ++e)
        {
            const auto m = (*e).getMessage();
            const bool isOff = m.isNoteOff() || m.isAllNotesOff() || m.isAllSoundOff();
            if ((pass == 0) != isOff) continue;
            if (m.isNoteOn())
            {
                const int note = m.getNoteNumber();
                for (int k = 0; k < heldCount; ++k)
                    if (held[(size_t) k].note == note) { std::copy (held.begin() + k + 1, held.begin() + heldCount, held.begin() + k); --heldCount; break; }
                if (heldCount < (int) held.size()) held[(size_t) heldCount++] = { note, m.getFloatVelocity() };
                stickyNote = note;
                stickyVel = m.getFloatVelocity();
                updateBase();
                triggerNow = true;
                stepIndex = -1;
            }
            else if (m.isNoteOff())
            {
                const int note = m.getNoteNumber();
                for (int k = 0; k < heldCount; ++k)
                    if (held[(size_t) k].note == note) { std::copy (held.begin() + k + 1, held.begin() + heldCount, held.begin() + k); --heldCount; break; }
                updateBase();
            }
            else if (m.isAllNotesOff() || m.isAllSoundOff())
            {
                heldCount = 0;
                releaseAll (out, i);
                synth.allOff (m.isAllSoundOff());
                out.addEvent (m, i);
            }
            else
            {
                out.addEvent (m, i);   // pitch bend, mod wheel, CCs pass straight through to the synth
            }
        }

        const bool running = heldCount > 0 || play;
        if (! running)
        {
            if (wasRunning) { releaseAll (out, i); stepIndex = -1; ui.step.store (-1); }
            wasRunning = false;
            triggerNow = false;
        }
        else
        {
            const long long idx = (long long) std::floor (beat / rateBeats + 1.0e-9);
            if (triggerNow)
            {
                fireStep (out, i, beat, rateBeats);
                triggerSample = now;
                triggerNow = false;
            }
            else if (idx != lastIndex)
            {
                if (now - triggerSample >= minGapSamples) fireStep (out, i, beat, rateBeats);
            }
            lastIndex = idx;
            wasRunning = true;

            for (int k = 0; k < activeCount;)
            {
                if (beat >= active[(size_t) k].offBeat)
                {
                    sendOff (out, i, active[(size_t) k].note);
                    active[(size_t) k] = active[(size_t) --activeCount];
                }
                else ++k;
            }
        }
    }
    lastBeat = beat0 + beatsPerSample * n;
    sampleClock += n;
    ui.running.store (heldCount > 0 || play);
    ui.held.store (heldCount > 0);

    // Built-in voice
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    const float tone = p (pid::tone)->load();
    level.setTargetValue (juce::Decibels::decibelsToGain (p (pid::level)->load()));
    for (int i = 0; i < n; ++i)
    {
        const float s = std::tanh (synth.tick (tone) * 0.5f * level.getNextValue());
        l[i] = s;
        if (r) r[i] = s;
    }

    midi.swapWith (out);
}

//==============================================================================
void TonnetzWalkerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::ValueTree slotTree ("Slots");
    for (int k = 0; k < tz::kSlots; ++k)
    {
        const auto s = getSlot (k);
        juce::ValueTree t ("Slot");
        t.setProperty ("index", k, nullptr);
        t.setProperty ("path", pathToString (s.path), nullptr);
        t.setProperty ("name", s.name, nullptr);
        t.setProperty ("named", s.named, nullptr);
        slotTree.appendChild (t, nullptr);
    }
    state.appendChild (slotTree, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void TonnetzWalkerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);

    auto slotTree = tree.getChildWithName ("Slots");
    if (slotTree.isValid())
    {
        for (auto t : slotTree)
        {
            const int k = t.getProperty ("index", -1);
            tz::Path path;
            if (juce::isPositiveAndBelow (k, tz::kSlots) && pathFromString (t.getProperty ("path").toString(), path))
                setSlot (k, path, t.getProperty ("name", "Custom").toString(), (bool) t.getProperty ("named", false));
        }
        tree.removeChild (slotTree, nullptr);
    }

    apvts.replaceState (tree);
    // Push every value to its parameter explicitly: replaceState skips values that round to the
    // current one (e.g. switches), which can leave a parameter slightly off the saved value
    for (auto* param : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            auto child = apvts.state.getChildWithProperty ("id", ranged->getParameterID());
            const float v = child.isValid() ? (float) child.getProperty ("value", ranged->convertFrom0to1 (ranged->getDefaultValue()))
                                            : ranged->convertFrom0to1 (ranged->getDefaultValue());
            ranged->setValueNotifyingHost (ranged->convertTo0to1 (v));
        }
}

juce::AudioProcessorEditor* TonnetzWalkerProcessor::createEditor() { return new TonnetzWalkerEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TonnetzWalkerProcessor(); }
