#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace pid
{
    constexpr const char* root    = "root";
    constexpr const char* mode    = "mode";
    constexpr const char* slot    = "slot";
    constexpr const char* reverse = "reverse";
    constexpr const char* rate    = "rate";
    constexpr const char* gate    = "gate";
    constexpr const char* octave  = "octave";
    constexpr const char* tempo   = "tempo";
    constexpr const char* sync    = "sync";
    constexpr const char* play    = "play";
    constexpr const char* follow  = "follow";
    constexpr const char* voice   = "voice";
    constexpr const char* level   = "level";
    constexpr const char* tone    = "tone";
}

namespace choices
{
    inline const juce::StringArray notes { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    inline const juce::StringArray modes { "Arp", "Triad", "Chord" };
    inline const juce::StringArray slots { "01", "02", "03", "04", "05", "06", "07", "08", "09", "10", "11", "12", "13", "14", "15", "16" };
    inline const juce::StringArray rates { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    constexpr double rateBeats[] { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    // Octave of the base tone, named the way Live names notes (C3 = MIDI 60)
    inline const juce::StringArray octaves { "C1", "C2", "C3", "C4", "C5" };
    constexpr int kRateQuarter = 1, kRate16th = 4;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
