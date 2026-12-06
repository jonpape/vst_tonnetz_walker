# Tonnetz Walker v2.1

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
- **Lattice:** zooms so the whole walk and every note it could step to next always fit (the zoom shows bottom
  right); while you edit it only re-zooms when the walk would run off the edge. Fifths run left to right, major thirds up-right, minor thirds down-right. The small letters
  in each triangle name the triad it makes (upper = major, lower = minor). Click an **outlined neighbour**
  of the walk's last note to add a step and click the **last note** to remove it. A walk holds up to 8
  notes. The base tone is the black node.
- **Base tone:** the 12 note buttons and the **Octave** knob (C1–C5, named the way Live names notes:
  C3 = middle C). With **FOLLOW** on, each incoming note becomes the base tone. With it off, notes only start
  and stop the walk from the panel's base tone.
- **Path slots 01–16:** sixteen numbered pads, each holding a walk you can switch while playing (the slot is
  automatable). They start filled with the walks that work best: 01 Major, 02 Minor, 03 Diatonic rise,
  04 Maj 7, 05 Min 7, 06 Dom 7, 07 Maj 9, 08 Min 9, 09 13th (stacked thirds), 10 Pentatonic, 11 Lydian,
  12 Dim 7, 13 Augmented, 14 Fourths, 15 Hexatonic ladder, 16 Octatonic ladder. Edit any of them on the
  lattice (the pad then reads CUSTOM).
  - **Double-click a pad** to name it (up to 9 characters; Enter saves, Esc cancels, an empty name goes back
    to CUSTOM). A named walk keeps its name when you edit it.
  - **Clear** empties the slot to the base tone. **Reset** puts the slot's original walk and name back;
    **Shift-click Reset** restores all 16.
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
- The **help bar** at the bottom explains whatever is under the mouse.

Slots, names and settings are saved with the Live set. Sets saved with v1 open in v2 (their six slots load
into 01–06).

## What changed in v2.1
- The lattice is taller (Output moved under the slot pads) and zooms to fit long walks
- Diatonic rise moved to pad 03, beside Major and Minor
- **Reset** (Shift-click for all 16) and double-click **pad names**, saved with the Live set

## What changed in v2
- **Fixed the stutter in Live:** the walk could go silent for whole loops and then come back. The guard that
  stops doubled notes measured time in song position, which jumps backwards at Live's loop point. It now
  measures real time. Note-offs are also handled before note-ons that land on the same sample, so a clip
  note that ends where the next one starts no longer stops the walk.
- The preset list is gone; the slots grew from 6 to 16 numbered pads, pre-filled with the best walks.
- Raised keys with soft drop shadows; selected keys and the knob pointers are light blue (Signal Orange
  stays on the note that is sounding).

## Building
Push to `main` and GitHub Actions runs the offline test on Linux, builds a macOS **.dmg** (universal
VST3 and AU, with drag-to-install folder links) and a Windows VST3, then runs pluginval on both.
Download them from the run's **Artifacts**. Signing setup is in `docs/SIGNING.md`; install steps are in
`docs/INSTALL-mac.txt`.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# offline test: arp order and voicing, gate, reverse, follow / panel base, triad + chord modes, host grid,
# Live loop jumps, back-to-back notes, free tempo, latch, pass-through, built-in voice, 16 slots, state
# restore, note storm; writes editor.png
cmake -B build -DPLUG_BUILD_RENDER_TEST=ON && cmake --build build --target RenderTest && ./build/RenderTest_artefacts/Release/RenderTest
```

Fonts: Inter and IBM Plex Mono, both under the SIL Open Font License (see `Resources/fonts`).
