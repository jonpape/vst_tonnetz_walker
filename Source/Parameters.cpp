#include "Parameters.h"

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto choice = [&] (const char* id, const char* name, const StringArray& c, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def)); };
    auto toggle = [&] (const char* id, const char* name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    choice (pid::root, "Base Tone", choices::notes, 5);   // F
    choice (pid::mode, "Mode", choices::modes, 0);
    choice (pid::slot, "Path Slot", choices::slots, 0);
    toggle (pid::reverse, "Reverse", false);
    choice (pid::rate, "Rate", choices::rates, choices::kRate16th);

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::gate, 1 }, "Gate", NormalisableRange<float> (0.1f, 1.0f, 0.01f), 0.6f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })
                                       .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; })));
    choice (pid::octave, "Octave", choices::octaves, 2);  // C3
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::tempo, 1 }, "Tempo", NormalisableRange<float> (60.0f, 180.0f, 1.0f), 120.0f,
        AudioParameterFloatAttributes().withLabel ("BPM").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " BPM"; })
                                       .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
    toggle (pid::sync, "Sync To Host", true);
    toggle (pid::play, "Play (Latch)", false);
    toggle (pid::follow, "Follow Input", true);
    toggle (pid::voice, "Built-in Voice", true);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::level, 1 }, "Voice Level", NormalisableRange<float> (-36.0f, 0.0f, 0.1f), -12.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })
                                       .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::tone, 1 }, "Voice Tone", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })
                                       .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; })));
    return layout;
}
