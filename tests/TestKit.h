// Shared helpers for the offline render tests
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <functional>
#include <iostream>

namespace tk
{
constexpr double kSr = 48000.0;
constexpr double kTwoPi = 6.283185307179586;

struct FakeHost : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        info.setIsPlaying (playing);
        return info;
    }
};

inline void setParam (juce::AudioProcessorValueTreeState& s, const juce::String& id, float value)
{
    auto* param = s.getParameter (id);
    jassert (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

using InputFn = std::function<float (long long i, int channel)>;
using MidiFn  = std::function<void (long long blockStart, int n, juce::MidiBuffer&)>;

// Runs a processor offline; returns a stereo buffer of the output
inline juce::AudioBuffer<float> run (juce::AudioProcessor& p, FakeHost& host, double seconds, const InputFn& input,
                                     const std::function<void (double)>& atTime = {}, int channels = 2,
                                     const MidiFn& midiFn = {}, int block = 256)
{
    const int total = (int) (seconds * kSr);
    juce::AudioBuffer<float> out (2, total);
    out.clear();
    p.setPlayHead (&host);
    p.setPlayConfigDetails (p.getTotalNumInputChannels() > 0 ? channels : 0, channels, kSr, block);
    p.prepareToPlay (kSr, block);
    host.ppq = 0.0;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        if (atTime) atTime ((double) pos / kSr);
        juce::AudioBuffer<float> buf (channels, n);
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < n; ++i) buf.setSample (c, i, input ? input (pos + i, c) : 0.0f);
        juce::MidiBuffer midi;
        if (midiFn) midiFn (pos, n, midi);
        p.processBlock (buf, midi);
        host.ppq += n * host.bpm / 60.0 / kSr;
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, juce::jmin (c, channels - 1), 0, n);
    }
    return out;
}

inline float rms (const juce::AudioBuffer<float>& b, double t0, double t1, int ch = 0)
{
    const int a = (int) (t0 * kSr), e = std::min (b.getNumSamples(), (int) (t1 * kSr));
    double s = 0;
    for (int i = a; i < e; ++i) s += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return (float) std::sqrt (s / std::max (1, e - a));
}

inline float db (float x) { return 20.0f * std::log10 (std::max (1e-9f, x)); }

inline bool finite (const juce::AudioBuffer<float>& b, float limit = 1.01f)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > limit) return false;
    return true;
}

// Magnitude of one frequency (Goertzel-style DFT bin) over a time range
inline float toneLevel (const juce::AudioBuffer<float>& b, double hz, double t0, double t1, int ch = 0)
{
    const int a = (int) (t0 * kSr), e = std::min (b.getNumSamples(), (int) (t1 * kSr));
    double re = 0, im = 0;
    for (int i = a; i < e; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (kTwoPi * (i - a) / (e - a)); // Hann
        re += w * b.getSample (ch, i) * std::cos (kTwoPi * hz * i / kSr);
        im += w * b.getSample (ch, i) * std::sin (kTwoPi * hz * i / kSr);
    }
    return (float) (2.0 * std::sqrt (re * re + im * im) / ((e - a) * 0.5));
}

// Frequency with the strongest energy in [lo, hi]
inline double peakFrequency (const juce::AudioBuffer<float>& b, double lo, double hi, double step, double t0, double t1, int ch = 0)
{
    double best = lo, bestV = -1;
    for (double f = lo; f <= hi; f += step)
    {
        const float v = toneLevel (b, f, t0, t1, ch);
        if (v > bestV) { bestV = v; best = f; }
    }
    return best;
}

inline void save (const juce::File& f, const juce::AudioBuffer<float>& b)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    if (auto stream = f.createOutputStream())
        if (auto* w = wav.createWriterFor (stream.get(), kSr, 2, 24, {}, 0))
        {
            stream.release();
            std::unique_ptr<juce::AudioFormatWriter> writer (w);
            writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
}

inline bool check (const juce::String& name, bool good, const juce::String& detail)
{
    std::cout << (good ? "PASS " : "FAIL ") << name.paddedRight (' ', 36) << detail << std::endl;
    return good;
}

inline void snapshot (juce::AudioProcessor& p, const juce::File& f)
{
    if (auto* ed = p.createEditor())
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        f.deleteFile();
        if (auto s = f.createOutputStream()) png.writeImageToStream (img, *s);
        delete ed;
        std::cout << "editor snapshot written" << std::endl;
    }
}

// Synthetic drum loop: kick on beats, click on off-16ths, plus a low drone
inline float beatSample (long long i, double bpm, float drone = 0.1f)
{
    const double t = (double) i / kSr;
    const double beat = t * bpm / 60.0;
    const double inBeat = (beat - std::floor (beat)) * 60.0 / bpm;
    const double six = beat * 4.0, inSix = (six - std::floor (six)) * 15.0 / bpm;
    float v = (float) (std::sin (kTwoPi * (50.0 + 100.0 * std::exp (-inBeat * 35.0)) * inBeat) * std::exp (-inBeat * 8.0) * 0.6);
    if (((long long) std::floor (six)) % 2 == 1) v += (float) (std::sin (kTwoPi * 7000.0 * inSix) * std::exp (-inSix * 200.0) * 0.3);
    v += (float) (std::sin (kTwoPi * 110.0 * t) * drone);
    return v;
}
// Mirrors pluginval's "Plugin state restoration" test: save, restore once, then for each parameter
// set a random value, restore the saved state, and check the parameter returns to its value
inline bool stateRoundTrip (juce::AudioProcessor& p, int rounds = 20)
{
    juce::Random rng (99);
    bool good = true;
    auto params = p.getParameters();
    for (int round = 0; round < rounds; ++round)
    {
        for (auto* q : params) q->setValueNotifyingHost (rng.nextFloat()); // start from a random state
        juce::MemoryBlock state;
        p.getStateInformation (state);
        p.setStateInformation (state.getData(), (int) state.getSize());
        for (auto* q : params)
        {
            const float original = q->getValue();
            q->setValue (rng.nextFloat());
            p.setStateInformation (state.getData(), (int) state.getSize());
            if (std::abs (q->getValue() - original) > 0.1f)
            {
                std::cout << "  state mismatch: " << q->getName (40) << " want " << original << " got " << q->getValue() << std::endl;
                good = false;
            }
        }
    }
    return good;
}
} // namespace tk
