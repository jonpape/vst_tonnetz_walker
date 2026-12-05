#pragma once
// A small built-in voice so the plugin can be heard on its own: triangle + sine sub, a gentle
// low-pass whose cutoff follows the Tone knob, and a short attack / medium release envelope.
#include <array>
#include <cmath>

namespace tw
{
class SimpleSynth
{
public:
    static constexpr int kVoices = 12;

    void prepare (double sampleRate) { sr = (float) sampleRate; for (auto& v : voices) v = {}; }

    void noteOn (int note, float vel)
    {
        Voice* chosen = nullptr;
        for (auto& v : voices) if (v.active && v.note == note) { chosen = &v; break; }
        if (! chosen) for (auto& v : voices) if (! v.active) { chosen = &v; break; }
        if (! chosen) for (auto& v : voices) if (! chosen || v.age < chosen->age) chosen = &v;
        chosen->note = note;
        chosen->inc = 440.0f * std::pow (2.0f, (float) (note - 69) / 12.0f) / sr;
        chosen->vel = 0.35f + 0.65f * vel;
        chosen->gate = true;
        if (! chosen->active) { chosen->phase = 0.0f; chosen->env = 0.0f; chosen->lp = 0.0f; }
        chosen->active = true;
        chosen->age = ++counter;
    }

    void noteOff (int note)
    {
        for (auto& v : voices) if (v.active && v.gate && v.note == note) v.gate = false;
    }

    void allOff (bool hard)
    {
        for (auto& v : voices) { v.gate = false; if (hard) v.active = false; }
    }

    int activeCount() const
    {
        int n = 0;
        for (auto& v : voices) n += v.active ? 1 : 0;
        return n;
    }

    // tone 0..1 sets the low-pass cutoff relative to each note's pitch
    float tick (float tone)
    {
        const float att = 1.0f / (0.004f * sr), rel = std::exp (-1.0f / (0.18f * sr));
        float sum = 0.0f;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            if (v.gate) v.env = std::min (1.0f, v.env + att);
            else
            {
                v.env *= rel;
                if (v.env < 1.0e-4f) { v.active = false; continue; }
            }
            v.phase += v.inc;
            if (v.phase >= 1.0f) v.phase -= 1.0f;
            const float tri = 1.0f - 4.0f * std::abs (v.phase - 0.5f);
            const float sub = std::sin (6.2831853f * (v.phase * 0.5f + (v.subFlip ? 0.5f : 0.0f)));
            if (v.phase < v.inc) v.subFlip = ! v.subFlip;
            const float raw = tri + 0.35f * sub;
            const float cutoff = std::min (0.45f, v.inc * (2.0f + 30.0f * tone * tone));
            const float a = 1.0f - std::exp (-6.2831853f * cutoff);
            v.lp += a * (raw - v.lp);
            sum += v.lp * v.env * v.vel;
        }
        return sum;
    }

private:
    struct Voice
    {
        int note = -1;
        float inc = 0.0f, phase = 0.0f, env = 0.0f, vel = 1.0f, lp = 0.0f;
        bool gate = false, active = false, subFlip = false;
        long long age = 0;
    };
    std::array<Voice, kVoices> voices {};
    float sr = 48000.0f;
    long long counter = 0;
};
} // namespace tw
