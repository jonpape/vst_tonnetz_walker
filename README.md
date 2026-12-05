# Tonnetz Walker

A VST3 / AU instrument for Ableton Live 12 that turns each note you play into a walk across the
**Tonnetz**, the lattice of fifths and thirds, and sends the result out as MIDI. Play an F and it might
answer F → C → A. Play an Ab and the same shape answers Ab → Eb → C. It has a small built-in voice so
you can hear it on its own.

Built with JUCE 8 and CMake. The panel follows the project's Bauhaus Modern design guidelines: warm
greys, Inter and IBM Plex Mono, and Signal Orange only on what is sounding.

## Setting it up in Live
Live can't place a VST3 in front of another instrument on the same track, so the walk goes from one
track to another:

1. **Track 1:** load Tonnetz Walker and arm it. Your keyboard or a MIDI clip plays into it.
2. **Track 2:** load any instrument. Set **MIDI From** to *1-Tonnetz Walker*, pick *Tonnetz Walker* in
   the box under it, and set **Monitor** to **In**.
3. Turn **VOICE** off on the panel if you only want to hear track 2. Several tracks can listen to the same
   Walker (say, a bass and a pad).

Pitch bend, mod wheel and other controllers pass straight through to the synth. MIDI goes out on channel 1.

## The panel
- **Lattice:** fifths run left to right, major thirds up-right, minor thirds down-right. The small letters
  in each triangle name the triad it makes (upper = major, lower = minor). Click an **outlined neighbour**
  of the walk's last note to add a step and click the **last note** to remove it. A walk holds up to 8
  notes. The base tone is the black node.
- **Base tone:** the 12 note buttons and the **Octave** knob (C1–C5, named the way Live names notes:
  C3 = middle C). With **FOLLOW** on, each incoming note becomes the base tone. With it off, notes only start
  and stop the walk from the panel's base tone.
- **Path slot 01–06:** six stored walks you can switch while playing (the slot is automatable).
- **Reverse:** keeps the first note and plays the rest backwards (F C A → F A C).
- **Mode:**
  - **Arp** plays the walk one note at a time, each note stacked above the last.
  - **Triad** steps through the chords the walk passes: every three neighbouring notes that make a triad,
    wrapping round the end. The current triangle lights up on the lattice.
  - **Chord** strikes the whole walk at once.
- **Play:** **Rate** (1/2 to 1/32 with triplets), **Gate** (100 % = legato), **Tempo** and **PLAY** (latch:
  loop the walk with no key held). **SYNC** locks the steps to Live's tempo and grid. Turn it off to run
  free at the Tempo knob. The first note plays the moment you press a key and the rest land on the grid. A
  grid line within 30 ms of the key press is skipped, so there are no flams.
- **Output:** **VOICE** on/off, **Level** and **Tone** for the built-in voice.
- **Presets:** the list on the right follows the mode. Clicking one loads it into the selected slot.
  - *Arp:* Major / Minor triad, Major 7, Minor 7, Dominant 7, Major 9, Minor 9, Stacked thirds, Pentatonic,
    Lydian line, Diminished 7, Augmented, Hexatonic roll, Octatonic roll
  - *Triad:* Diatonic rise, Minor rise, Diatonic fall, Hexatonic ladder, Hexatonic rise, Octatonic ladder,
    Octatonic fall
  - *Chord:* the chord shapes plus Fourths stack and Open fifths
- The **help bar** at the bottom explains whatever is under the mouse.

Slots, names and settings are saved with the Live set.

## Building
Push to `main` and GitHub Actions runs the offline test on Linux, builds a macOS **.dmg** (universal
VST3 and AU, with drag-to-install folder links) and a Windows VST3, then runs pluginval on both.
Download them from the run's **Artifacts**. Signing setup is in `docs/SIGNING.md`; install steps are in
`docs/INSTALL-mac.txt`.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# offline test: arp order and voicing, gate, reverse, follow / panel base, triad + chord modes, host grid,
# free tempo, latch, pass-through, built-in voice, presets, state restore, note storm; writes editor.png
cmake -B build -DPLUG_BUILD_RENDER_TEST=ON && cmake --build build --target RenderTest && ./build/RenderTest_artefacts/Release/RenderTest
```

Fonts: Inter and IBM Plex Mono, both under the SIL Open Font License (see `Resources/fonts`).
