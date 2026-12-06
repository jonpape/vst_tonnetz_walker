// Offline test for Tonnetz Walker: MIDI output order, voicings, reverse, follow / base tone, triad and chord
// modes, gate, grid timing, latch, no hanging notes, pass-through, built-in voice, presets and state.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "TestKit.h"
#include "ui/Lattice.h"
#include <set>

using namespace tk;

struct In { double t; int note; bool on; float vel = 0.8f; };
struct Out { double t; int note; bool on; };

struct Result
{
    std::vector<Out> midi;
    std::vector<std::pair<double, juce::MidiMessage>> other;
    juce::AudioBuffer<float> audio;
    std::vector<int> onsAt (double t, double tol = 0.002) const
    {
        std::vector<int> v;
        for (auto& m : midi) if (m.on && std::abs (m.t - t) <= tol) v.push_back (m.note);
        std::sort (v.begin(), v.end());
        return v;
    }
    std::vector<Out> ons() const { std::vector<Out> v; for (auto& m : midi) if (m.on) v.push_back (m); return v; }
};

static Result play (TonnetzWalkerProcessor& p, FakeHost& host, double seconds, std::vector<In> input,
                    std::vector<std::pair<double, juce::MidiMessage>> extra = {}, const std::function<void (double)>& atTime = {})
{
    Result r;
    const int block = 256, total = (int) (seconds * kSr);
    r.audio.setSize (2, total);
    r.audio.clear();
    p.setPlayHead (&host);
    p.setPlayConfigDetails (0, 2, kSr, block);
    p.prepareToPlay (kSr, block);
    host.ppq = 0.0;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        if (atTime) atTime ((double) pos / kSr);
        juce::AudioBuffer<float> buf (2, n);
        juce::MidiBuffer mb;
        for (auto& e : input)
        {
            const long long s = (long long) std::llround (e.t * kSr);
            if (s >= pos && s < pos + n) mb.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, e.vel) : juce::MidiMessage::noteOff (1, e.note), (int) (s - pos));
        }
        for (auto& [t, m] : extra)
        {
            const long long s = (long long) std::llround (t * kSr);
            if (s >= pos && s < pos + n) mb.addEvent (m, (int) (s - pos));
        }
        p.processBlock (buf, mb);
        for (const auto meta : mb)
        {
            const auto m = meta.getMessage();
            const double t = (double) (pos + meta.samplePosition) / kSr;
            if (m.isNoteOn()) r.midi.push_back ({ t, m.getNoteNumber(), true });
            else if (m.isNoteOff()) r.midi.push_back ({ t, m.getNoteNumber(), false });
            else r.other.push_back ({ t, m });
        }
        host.ppq += n * host.bpm / 60.0 / kSr;
        for (int c = 0; c < 2; ++c) r.audio.copyFrom (c, pos, buf, c, 0, n);
    }
    return r;
}

static juce::String list (const std::vector<int>& v)
{
    juce::StringArray s;
    for (int x : v) s.add (juce::String (x));
    return "[" + s.joinIntoString (" ") + "]";
}

static juce::String firstNotes (const Result& r, int count)
{
    std::vector<int> v;
    for (auto& o : r.ons()) if ((int) v.size() < count) v.push_back (o.note);
    return list (v);
}

static bool balanced (const Result& r, double after, juce::String& detail)
{
    std::map<int, int> open;
    int late = 0;
    for (auto& m : r.midi)
    {
        open[m.note] += m.on ? 1 : -1;
        if (m.on && m.t > after) ++late;
    }
    int hanging = 0;
    for (auto& [note, c] : open) hanging += std::abs (c);
    detail = juce::String (hanging) + " hanging, " + juce::String (late) + " notes after release";
    return hanging == 0 && late == 0;
}

static juce::String pad2s (int v) { return juce::String (v).paddedLeft ('0', 2); }

static void slotPreset (TonnetzWalkerProcessor& p, const char* name, int slot = 0)
{
    setParam (p.apvts, pid::slot, (float) slot);
    p.loadPreset (tz::presetIndex (name), slot);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "render-out");
    dir.createDirectory();
    bool ok = true;
    FakeHost host;
    const double e8 = 0.25;   // an eighth note at 120 BPM

    // 1. Arp: hold F3 on Major triad (F -> C -> A) at 1/8: F3 C4 A4, one every 250 ms, stacked upwards
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);
        auto r = play (p, host, 1.1, { { 0.0, 65, true }, { 1.0, 65, false } });
        const bool good = r.onsAt (0.0) == std::vector<int> { 65 } && r.onsAt (e8) == std::vector<int> { 72 }
                       && r.onsAt (2 * e8) == std::vector<int> { 81 } && r.onsAt (3 * e8) == std::vector<int> { 65 };
        ok &= check ("arp F C A on the 1/8 grid", good, "first notes " + firstNotes (r, 4));
        juce::String d;
        const bool clean = balanced (r, 1.0, d);
        ok &= check ("no hanging notes after release", clean, d);
    }

    // 2. Gate: 50 % at 1/8 -> each note lasts 125 ms
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);
        setParam (p.apvts, pid::gate, 0.5f);
        auto r = play (p, host, 0.6, { { 0.0, 65, true }, { 0.55, 65, false } });
        double offT = -1;
        for (auto& m : r.midi) if (! m.on && m.note == 65) { offT = m.t; break; }
        ok &= check ("gate 50 % = 125 ms notes", std::abs (offT - 0.125) < 0.002, "first note off at " + juce::String (offT * 1000.0, 1) + " ms");
    }

    // 3. Reverse keeps the first note: F C A -> F A C
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);
        setParam (p.apvts, pid::reverse, 1.0f);
        auto r = play (p, host, 0.7, { { 0.0, 65, true }, { 0.65, 65, false } });
        ok &= check ("reverse plays F A C", r.onsAt (0.0) == std::vector<int> { 65 } && r.onsAt (e8) == std::vector<int> { 69 } && r.onsAt (2 * e8) == std::vector<int> { 72 },
                     "first notes " + firstNotes (r, 3));
    }

    // 4. Follow: the incoming note is the base tone (D3 -> D A F#)
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);
        auto r = play (p, host, 0.7, { { 0.0, 62, true }, { 0.65, 62, false } });
        ok &= check ("follow: D3 walks D A F#", r.onsAt (0.0) == std::vector<int> { 62 } && r.onsAt (e8) == std::vector<int> { 69 } && r.onsAt (2 * e8) == std::vector<int> { 78 },
                     "first notes " + firstNotes (r, 3));
    }

    // 5. Follow off: any key starts the walk from the panel's base tone (G, octave C3 -> G3 D4 B4)
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);
        setParam (p.apvts, pid::follow, 0.0f);
        setParam (p.apvts, pid::root, 7.0f);
        auto r = play (p, host, 0.7, { { 0.0, 48, true }, { 0.65, 48, false } });
        ok &= check ("panel base G3 walks G D B", r.onsAt (0.0) == std::vector<int> { 67 } && r.onsAt (e8) == std::vector<int> { 74 } && r.onsAt (2 * e8) == std::vector<int> { 83 },
                     "first notes " + firstNotes (r, 3));
    }

    // 6. Triad mode: the hexatonic ladder from F steps Db, C#m, A, Am, F, Fm (three notes each, close voicing)
    {
        TonnetzWalkerProcessor p;
        slotPreset (p, "Hexatonic ladder");
        setParam (p.apvts, pid::mode, (float) tz::Triad);
        setParam (p.apvts, pid::rate, 1.0f);   // 1/4
        auto r = play (p, host, 3.2, { { 0.0, 65, true }, { 3.1, 65, false } });
        const int expect[6][3] { { 1, 5, 8 }, { 1, 4, 8 }, { 1, 4, 9 }, { 0, 4, 9 }, { 0, 5, 9 }, { 0, 5, 8 } };
        bool good = true;
        juce::String got;
        for (int k = 0; k < 6; ++k)
        {
            auto v = r.onsAt (0.5 * k);
            std::set<int> pcs;
            for (int x : v) pcs.insert (x % 12);
            good &= v.size() == 3 && pcs == std::set<int> (expect[k], expect[k] + 3);
            for (int x : v) good &= std::abs (x - 70) <= 6;   // within a tritone of the centre
            got << list (v) << " ";
        }
        ok &= check ("triad mode: hexatonic ladder chords", good, got.trim());
    }

    // 7. Chord mode: Minor 9 from F3 strikes F Ab C Eb G at once, stacked upwards
    {
        TonnetzWalkerProcessor p;
        slotPreset (p, "Minor 9");
        setParam (p.apvts, pid::mode, (float) tz::Chord);
        setParam (p.apvts, pid::rate, 1.0f);
        auto r = play (p, host, 0.4, { { 0.0, 65, true }, { 0.3, 65, false } });
        ok &= check ("chord mode: Fm9 voicing", r.onsAt (0.0) == std::vector<int> { 65, 68, 72, 75, 79 }, list (r.onsAt (0.0)));
    }

    // 8. Grid: at 100 BPM a key pressed off the grid plays at once, then the next step lands on the grid.
    //    A grid line within 30 ms of the key press is skipped so there is no flam.
    {
        FakeHost h100;
        h100.bpm = 100.0;
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);   // 1/8 = 0.3 s at 100 BPM
        auto r = play (p, h100, 1.0, { { 0.1, 65, true }, { 0.95, 65, false } });
        auto ons = r.ons();
        const bool good = ons.size() >= 3 && std::abs (ons[0].t - 0.1) < 0.002 && std::abs (ons[1].t - 0.3) < 0.002 && std::abs (ons[2].t - 0.6) < 0.002;
        ok &= check ("host grid at 100 BPM", good, ons.size() >= 3 ? juce::String (ons[0].t, 3) + " / " + juce::String (ons[1].t, 3) + " / " + juce::String (ons[2].t, 3) + " s" : "too few notes");

        TonnetzWalkerProcessor q;
        setParam (q.apvts, pid::rate, 2.0f);
        auto r2 = play (q, h100, 1.0, { { 0.29, 65, true }, { 0.95, 65, false } });
        auto ons2 = r2.ons();
        ok &= check ("no flam right before a grid line", ons2.size() >= 2 && std::abs (ons2[1].t - 0.6) < 0.002,
                     ons2.size() >= 2 ? "second note at " + juce::String (ons2[1].t, 3) + " s" : "too few notes");
    }

    // 8b. Looping in Live: the song position jumps back every 4 beats (2 s at 120 BPM) while a clip retriggers the
    //     note at each loop start. Every loop must keep stepping (v1 went silent for whole loops after a jump).
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);   // 1/8 -> 8 steps per 2 s loop
        std::vector<In> clip;
        for (int loop = 0; loop < 4; ++loop)
        {
            clip.push_back ({ loop * 2.0 + 0.0, 65, true });
            clip.push_back ({ loop * 2.0 + 1.99, 65, false });   // note ends just before the loop point
        }
        auto r = play (p, host, 8.0, clip, {}, [&] (double t) { host.ppq = std::fmod (t, 2.0) * 2.0; });
        int perLoop[4] {};
        for (auto& o : r.ons()) if (o.t < 8.0) perLoop[(int) (o.t / 2.0)]++;
        ok &= check ("Live loop: every loop keeps stepping", perLoop[0] == 8 && perLoop[1] == 8 && perLoop[2] == 8 && perLoop[3] == 8,
                     juce::String (perLoop[0]) + " / " + juce::String (perLoop[1]) + " / " + juce::String (perLoop[2]) + " / " + juce::String (perLoop[3]) + " notes per loop");

        // Same loop with a note held right across the loop point (pressed just before it)
        TonnetzWalkerProcessor q;
        setParam (q.apvts, pid::rate, 2.0f);
        auto r2 = play (q, host, 6.0, { { 1.9, 65, true }, { 5.9, 65, false } }, {}, [&] (double t) { host.ppq = std::fmod (t, 2.0) * 2.0; });
        int after = 0;
        for (auto& o : r2.ons()) if (o.t > 2.05 && o.t < 3.95) ++after;
        ok &= check ("Live loop: held note survives the jump", after >= 7, juce::String (after) + " notes in the loop after the jump");
    }

    // 8c. A clip note that ends exactly where the next one starts: off and on land on the same sample
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);
        auto r = play (p, host, 1.0, { { 0.0, 65, true }, { 0.5, 65, true }, { 0.5, 65, false }, { 0.95, 65, false } });
        int late = 0;
        for (auto& o : r.ons()) if (o.t > 0.6 && o.t < 0.9) ++late;
        ok &= check ("back-to-back notes keep the walk going", late >= 1, juce::String (late) + " notes after the retrigger");
    }

    // 9. Free tempo: Sync off runs at the Tempo knob (90 BPM -> 1/8 = 333 ms) even though the host says 120
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);
        setParam (p.apvts, pid::sync, 0.0f);
        setParam (p.apvts, pid::tempo, 90.0f);
        auto r = play (p, host, 1.2, { { 0.0, 65, true }, { 1.1, 65, false } });
        auto ons = r.ons();
        const double gap = ons.size() >= 3 ? ons[2].t - ons[1].t : 0.0;
        ok &= check ("tempo knob when sync is off", std::abs (gap - 1.0 / 3.0) < 0.002, "step " + juce::String (gap * 1000.0, 1) + " ms");
    }

    // 10. Latch: Play on with no key held walks from the panel base; switching it off stops cleanly
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 2.0f);
        auto r = play (p, host, 1.5, {}, {}, [&] (double t)
        {
            if (t < 0.01) setParam (p.apvts, pid::play, 1.0f);
            if (t >= 1.0) setParam (p.apvts, pid::play, 0.0f);
        });
        juce::String d;
        const bool clean = balanced (r, 1.01, d);
        ok &= check ("latched play from the panel", r.ons().size() >= 3 && r.ons()[0].note == 65, juce::String ((int) r.ons().size()) + " notes, first " + juce::String (r.ons().empty() ? -1 : r.ons()[0].note));
        ok &= check ("latch off releases everything", clean, d);
    }

    // 11. Pitch bend and mod wheel pass through to the synth on the next track
    {
        TonnetzWalkerProcessor p;
        auto r = play (p, host, 0.3, { { 0.0, 65, true }, { 0.25, 65, false } },
                       { { 0.05, juce::MidiMessage::pitchWheel (1, 12000) }, { 0.06, juce::MidiMessage::controllerEvent (1, 1, 64) } });
        bool bend = false, mod = false;
        for (auto& [t, m] : r.other) { bend |= m.isPitchWheel(); mod |= m.isControllerOfType (1); }
        ok &= check ("pitch bend + mod wheel pass through", bend && mod, juce::String ((int) r.other.size()) + " other messages");
    }

    // 12. Built-in voice: sounds at the walked pitch; off = silent while MIDI still flows
    {
        TonnetzWalkerProcessor p;
        setParam (p.apvts, pid::rate, 0.0f);   // 1/2: the first note rings for a while
        setParam (p.apvts, pid::gate, 1.0f);
        auto r = play (p, host, 0.9, { { 0.0, 57, true }, { 0.85, 57, false } });   // A2 = 110 Hz
        save (dir.getChildFile ("voice.wav"), r.audio);
        const double f = peakFrequency (r.audio, 100.0, 120.0, 0.25, 0.2, 0.8);
        ok &= check ("built-in voice plays A2", std::abs (f - 110.0) < 1.0 && finite (r.audio), "peak " + juce::String (f, 1) + " Hz, level " + juce::String (db (rms (r.audio, 0.2, 0.8)), 1) + " dB");

        TonnetzWalkerProcessor q;
        setParam (q.apvts, pid::voice, 0.0f);
        auto r2 = play (q, host, 0.5, { { 0.0, 57, true }, { 0.45, 57, false } });
        ok &= check ("voice off: silent, MIDI still out", rms (r2.audio, 0.0, 0.5) < 1.0e-6f && ! r2.ons().empty(), juce::String ((int) r2.ons().size()) + " notes out");
    }

    // 13. Presets: every walk is valid; triad presets form a triad at every step (ladders close their cycle)
    {
        bool good = true;
        juce::String detail;
        for (auto& pr : tz::presets())
        {
            good &= pr.path.isValid();
            if (tz::presetSuits (pr, tz::Triad))
            {
                const auto w = tz::triadWindows (pr.path);
                good &= w.n >= pr.path.n - 2;
                detail << pr.name << " " << w.n << "  ";
            }
        }
        ok &= check ("presets valid, triads at every step", good && tz::presets().size() == 23, detail.trim());

        // v2: 16 numbered slots, each filled with a different walk and a short pad name
        TonnetzWalkerProcessor p;
        juce::StringArray names;
        bool filled = p.getParameters().size() > 0;
        for (int k = 0; k < tz::kSlots; ++k)
        {
            const auto sl = p.getSlot (k);
            filled &= sl.path.isValid() && sl.path.n >= 3 && juce::String (tz::shortName (sl.name.toRawUTF8())) != "CUSTOM";
            names.addIfNotAlreadyThere (sl.name);
        }
        auto* slotParam = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (pid::slot));
        ok &= check ("slot order: 01 Major, 02 Minor, 03 Diatonic rise, 16 Octatonic",
                     p.getSlot (0).name == "Major triad" && p.getSlot (1).name == "Minor triad" && p.getSlot (2).name == "Diatonic rise"
                     && p.getSlot (15).name == "Octatonic ladder", p.getSlot (2).name + " / " + p.getSlot (15).name);
        ok &= check ("16 slots, all filled and different", filled && names.size() == 16 && slotParam && slotParam->choices.size() == 16,
                     juce::String (names.size()) + " different walks");
    }

    // 13b. v2.1: Reset, naming, and names that survive edits
    {
        TonnetzWalkerProcessor p;
        p.setSlot (2, tz::Path {}, "Custom");
        p.resetSlot (2);
        const bool reset = p.getSlot (2).name == "Diatonic rise" && p.getSlot (2).path.n == 7 && p.getSlot (2).padLabel() == "DIATONIC";
        ok &= check ("reset brings the original walk back", reset, p.getSlot (2).padLabel());

        p.setSlot (1, tz::Path {}, "Custom");
        p.renameSlot (1, "Dark walk with a long name");
        tz::Path edited { { 0, 0 }, { 1, 0 } };
        p.editSlot (1, edited);
        const bool named = p.getSlot (1).padLabel() == "DARK WALK" && p.getSlot (1).named && p.getSlot (1).path == edited;
        ok &= check ("pad name: 9 characters, kept when the walk is edited", named, p.getSlot (1).padLabel());

        p.editSlot (4, edited);
        p.renameSlot (6, "   ");
        ok &= check ("unnamed edits read CUSTOM, empty name goes back", p.getSlot (4).padLabel() == "CUSTOM" && p.getSlot (6).padLabel() == "CUSTOM",
                     p.getSlot (4).padLabel() + " / " + p.getSlot (6).padLabel());

        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        TonnetzWalkerProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        ok &= check ("pad names saved with the set", q.getSlot (1).padLabel() == "DARK WALK" && q.getSlot (1).named && ! q.getSlot (2).named,
                     q.getSlot (1).padLabel());
        for (int k = 0; k < tz::kSlots; ++k) q.resetSlot (k);
        ok &= check ("shift-reset: all 16 back", q.getSlot (1).name == "Minor triad" && ! q.getSlot (1).named && q.getSlot (4).name == "Minor 7", q.getSlot (1).padLabel());
    }

    // 13c. v2.1: the lattice zooms so every walk and all its next steps fit the box
    {
        juce::ScopedJuceInitialiser_GUI gui;
        TonnetzWalkerProcessor p;
        ui::Lattice lat (p);
        lat.setBounds (0, 0, 446, 398);
        bool all = true;
        juce::String detail;
        for (int k = 0; k < tz::kSlots; ++k)
        {
            setParam (p.apvts, pid::slot, (float) k);
            lat.recentre();
            all &= lat.walkFits();
            if (lat.zoomLevel() < 0.995f) detail << pad2s (k + 1) << " " << juce::roundToInt (lat.zoomLevel() * 100.0f) << "%  ";
        }
        ok &= check ("all 16 walks fit the lattice", all, detail.trim());

        // the widest possible walks: 8 fifths in a row, and 8 notes straight up the minor thirds
        tz::Path wide { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 5, 0 }, { 6, 0 }, { 7, 0 } };
        tz::Path tall { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 }, { 0, 4 }, { 0, 5 }, { 0, 6 }, { 0, 7 } };
        setParam (p.apvts, pid::slot, 0.0f);
        p.setSlot (0, wide, "Custom");
        lat.recentre();
        const bool w = lat.walkFits();
        const float zw = lat.zoomLevel();
        p.setSlot (0, tall, "Custom");
        lat.recentre();
        ok &= check ("8-note custom walks fit too", w && lat.walkFits(),
                     "fifths line " + juce::String (juce::roundToInt (zw * 100.0f)) + "%, thirds line " + juce::String (juce::roundToInt (lat.zoomLevel() * 100.0f)) + "%");
    }

    // 14. State: edited slots, names and every parameter come back after save/load
    {
        TonnetzWalkerProcessor p;
        tz::Path custom { { 0, 0 }, { 0, -1 }, { 1, -1 }, { 1, -2 } };
        p.setSlot (3, custom, "Custom");
        p.setSlot (14, custom, "Custom");
        p.loadPreset (tz::presetIndex ("Octatonic ladder"), 5);
        setParam (p.apvts, pid::mode, 1.0f);
        setParam (p.apvts, pid::tempo, 97.0f);
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        TonnetzWalkerProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool good = q.getSlot (3).path == custom && q.getSlot (3).name == "Custom" && q.getSlot (5).name == "Octatonic ladder"
                       && q.getSlot (5).path.n == 8 && q.getSlot (14).path == custom && q.currentMode() == 1 && std::abs (q.apvts.getRawParameterValue (pid::tempo)->load() - 97.0f) < 0.01f;
        ok &= check ("slots + parameters restore", good, "slot 04 " + juce::String (q.getSlot (3).path.n) + " notes, slot 06 " + q.getSlot (5).name);
        ok &= check ("parameter state round trip", stateRoundTrip (q), "pluginval-style restore test");
    }

    // 15. Stability: random notes, slots, modes and rates for 20 s
    {
        TonnetzWalkerProcessor p;
        juce::Random rng (7);
        std::vector<In> ev;
        for (double t = 0.0; t < 19.5; t += 0.07 + rng.nextDouble() * 0.3)
        {
            const int note = 36 + rng.nextInt (48);
            ev.push_back ({ t, note, true, rng.nextFloat() });
            ev.push_back ({ t + rng.nextDouble() * 0.6, note, false });
        }
        auto r = play (p, host, 20.5, ev, {}, [&] (double t)
        {
            if (std::fmod (t, 0.8) < 0.006)
            {
                setParam (p.apvts, pid::slot, (float) rng.nextInt (tz::kSlots));
                setParam (p.apvts, pid::mode, (float) rng.nextInt (3));
                setParam (p.apvts, pid::rate, (float) rng.nextInt (7));
                setParam (p.apvts, pid::reverse, (float) rng.nextInt (2));
            }
        });
        juce::String d;
        const bool good = finite (r.audio) && balanced (r, 20.2, d);
        ok &= check ("note storm: finite, nothing hangs", good, d + ", " + juce::String ((int) r.ons().size()) + " notes");
    }

    // Editor snapshot (mid-walk so the lit note shows)
    {
        TonnetzWalkerProcessor p;
        slotPreset (p, "Hexatonic ladder");
        setParam (p.apvts, pid::mode, (float) tz::Triad);
        setParam (p.apvts, pid::rate, 1.0f);
        play (p, host, 1.1, { { 0.0, 65, true } });
        snapshot (p, dir.getChildFile ("editor.png"));
        TonnetzWalkerProcessor q;
        setParam (q.apvts, pid::rate, 2.0f);
        play (q, host, 0.3, { { 0.0, 65, true } });
        snapshot (q, dir.getChildFile ("editor-arp.png"));
    }

    std::cout << (ok ? "ALL PASS" : "SOME TESTS FAILED") << std::endl;
    return ok ? 0 : 1;
}
