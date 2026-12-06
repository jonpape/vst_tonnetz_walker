#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Tonnetz.h"
#include "dsp/SimpleVoice.h"
#include <array>
#include <atomic>

// Tonnetz Walker: an instrument that turns each incoming note into a walk across the Tonnetz and sends
// the result out as MIDI (route another track's MIDI From to it), with a small built-in voice to hear it.
class TonnetzWalkerProcessor : public juce::AudioProcessor
{
public:
    struct SlotData
    {
        tz::Path path;
        juce::String name;
        bool named = false;   // the name was typed by the user (kept when the walk is edited)
        // What the pad shows: a typed name, or the factory walk's short name, or CUSTOM
        juce::String padLabel() const { return named ? name.toUpperCase().substring (0, 9) : juce::String (tz::shortName (name.toRawUTF8())); }
    };
    static constexpr int kMaxNameLength = 9;

    TonnetzWalkerProcessor();
    ~TonnetzWalkerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Tonnetz Walker"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Path slots (message thread). Edits reach the audio thread at the next block.
    SlotData getSlot (int index) const;
    void setSlot (int index, const tz::Path& path, const juce::String& name, bool named = false);
    // Edited walk: keeps a typed name, otherwise becomes "Custom"
    void editSlot (int index, const tz::Path& path);
    // Typed name; an empty name goes back to "Custom"
    void renameSlot (int index, const juce::String& name);
    // Puts the slot's original walk and name back
    void resetSlot (int index);
    void loadPreset (int presetIndex, int slotIndex);
    int currentSlot() const { return juce::jlimit (0, tz::kSlots - 1, (int) p (pid::slot)->load()); }
    int currentMode() const { return juce::jlimit (0, 2, (int) p (pid::mode)->load()); }
    bool isReversed() const { return p (pid::reverse)->load() > 0.5f; }
    // Base tone the walk starts from right now: the held note when following input, else the panel's
    int effectiveBase() const { return ui.base.load(); }
    int panelBase() const;

    juce::AudioProcessorValueTreeState apvts;

    struct UiState
    {
        std::atomic<int> step { -1 };        // index of the step now sounding, -1 when idle
        std::atomic<int> serial { 0 };       // counts steps, so the editor can see a new one
        std::atomic<bool> running { false };
        std::atomic<bool> held { false };    // a key is held on the input
        std::atomic<int> base { 65 };
        std::atomic<float> bpm { 120.0f };
        std::atomic<bool> hostSync { false };
    } ui;

private:
    std::atomic<float>* p (const char* id) const { return apvts.getRawParameterValue (id); }
    void fireStep (juce::MidiBuffer& out, int sample, double beat, double rateBeats);
    void releaseAll (juce::MidiBuffer& out, int sample);
    void sendOn (juce::MidiBuffer& out, int sample, int note, float vel);
    void sendOff (juce::MidiBuffer& out, int sample, int note);

    mutable juce::SpinLock slotLock;
    std::array<SlotData, tz::kSlots> slots;
    std::array<tz::Path, tz::kSlots> audioPaths;   // audio thread's copy

    struct Held { int note; float vel; };
    std::array<Held, 16> held {};
    int heldCount = 0;
    int stickyNote = -1;        // last input note, kept while play is latched
    float stickyVel = 0.8f;

    struct Active { int note; double offBeat; };
    std::array<Active, tz::kMaxNotes * 2> active {};
    int activeCount = 0;

    tw::SimpleSynth synth;
    juce::SmoothedValue<float> level;
    double sr = 48000.0, freeBeats = 0.0, lastBeat = 0.0;
    long long sampleClock = 0, triggerSample = -1000000000LL;
    long long lastIndex = -1;
    int stepIndex = -1, lastRoot = -1;
    bool triggerNow = false, wasRunning = false, playWas = false, voiceWas = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonnetzWalkerProcessor)
};
