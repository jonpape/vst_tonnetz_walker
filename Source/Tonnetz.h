#pragma once
// Tonnetz maths shared by the audio engine and the editor. No allocation: safe on the audio thread.
//
// A lattice point (i, j) is i steps along the fifths axis and j steps along the major-thirds axis from the
// base tone, so its pitch class is base + 7i + 4j. The six neighbours of a point are a fifth up/down
// (i +/- 1), a major third up/down (j +/- 1) and a minor third up/down (i + 1, j - 1 / i - 1, j + 1).
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace tz
{
constexpr int kMaxNotes = 8;
constexpr int kSlots = 16;

enum Mode { Arp = 0, Triad = 1, Chord = 2 };

struct Coord
{
    int i = 0, j = 0;
    bool operator== (const Coord& o) const { return i == o.i && j == o.j; }
    bool operator!= (const Coord& o) const { return ! (*this == o); }
};

inline int mod12 (int a) { return ((a % 12) + 12) % 12; }
inline int offsetOf (Coord c) { return mod12 (7 * c.i + 4 * c.j); }

// Interval name for the move from a to b, or nullptr when the points are not neighbours
inline const char* moveName (Coord a, Coord b)
{
    const int di = b.i - a.i, dj = b.j - a.j;
    if (di == 1 && dj == 0)   return "up a 5th";
    if (di == -1 && dj == 0)  return "down a 5th";
    if (di == 0 && dj == 1)   return "up a major 3rd";
    if (di == 0 && dj == -1)  return "down a major 3rd";
    if (di == 1 && dj == -1)  return "up a minor 3rd";
    if (di == -1 && dj == 1)  return "down a minor 3rd";
    return nullptr;
}
inline bool adjacent (Coord a, Coord b) { return moveName (a, b) != nullptr; }

inline const char* noteName (int pc)
{
    static const char* n[] { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    return n[mod12 (pc)];
}
inline const char* intervalName (int semis)
{
    static const char* n[] { "root", "minor 2nd", "major 2nd", "minor 3rd", "major 3rd", "perfect 4th", "tritone",
                             "perfect 5th", "minor 6th", "major 6th", "minor 7th", "major 7th" };
    return n[mod12 (semis)];
}

// A walk on the lattice: always starts at the base tone (0, 0), at most 8 points, no point twice
struct Path
{
    std::array<Coord, kMaxNotes> c {};
    int n = 1;

    Path() = default;
    Path (std::initializer_list<Coord> list)
    {
        n = 0;
        for (auto& x : list) if (n < kMaxNotes) c[(size_t) n++] = x;
        if (n == 0) n = 1;
    }
    const Coord& operator[] (int k) const { return c[(size_t) k]; }
    const Coord& last() const { return c[(size_t) (n - 1)]; }
    bool contains (Coord x) const
    {
        for (int k = 0; k < n; ++k) if (c[(size_t) k] == x) return true;
        return false;
    }
    bool canAppend (Coord x) const { return n < kMaxNotes && ! contains (x) && adjacent (last(), x); }
    void append (Coord x) { if (n < kMaxNotes) c[(size_t) n++] = x; }
    void removeLast() { if (n > 1) --n; }
    bool operator== (const Path& o) const
    {
        if (n != o.n) return false;
        for (int k = 0; k < n; ++k) if (c[(size_t) k] != o.c[(size_t) k]) return false;
        return true;
    }
    // A path is valid when it starts at the base tone and every step goes to a new neighbour
    bool isValid() const
    {
        if (n < 1 || n > kMaxNotes || c[0] != Coord {}) return false;
        for (int k = 1; k < n; ++k)
        {
            if (! adjacent (c[(size_t) k - 1], c[(size_t) k])) return false;
            for (int m = 0; m < k; ++m) if (c[(size_t) m] == c[(size_t) k]) return false;
        }
        return true;
    }
};

// Reverse keeps the first note and plays the rest backwards: F C A -> F A C
inline Path ordered (const Path& p, bool reverse)
{
    if (! reverse || p.n < 3) return p;
    Path o;
    o.n = p.n;
    o.c[0] = p.c[0];
    for (int k = 1; k < p.n; ++k) o.c[(size_t) k] = p.c[(size_t) (p.n - k)];
    return o;
}

// Arp and Chord voicing: each note is the next one up from the note before, kept within two octaves
inline std::array<int, kMaxNotes> stackVoicing (const Path& o, int baseMidi)
{
    std::array<int, kMaxNotes> out {};
    int prev = baseMidi - 1;
    for (int k = 0; k < o.n; ++k)
    {
        int m = baseMidi + offsetOf (o[k]);
        while (m <= prev) m += 12;
        while (m > baseMidi + 24) m -= 12;
        out[(size_t) k] = m;
        prev = m;
    }
    return out;
}

// Triad voicing: every note within a tritone of a centre just above the base, so chords move smoothly
inline int closeVoice (Coord c, int baseMidi)
{
    const int centre = baseMidi + 5;
    int m = baseMidi + offsetOf (c);
    while (m > centre + 6) m -= 12;
    while (m < centre - 6) m += 12;
    return m;
}

enum Quality { Major, Minor, Diminished, Augmented };
inline const char* qualitySuffix (int q)
{
    switch (q) { case Minor: return "m"; case Diminished: return "dim"; case Augmented: return "+"; default: return ""; }
}

struct Window
{
    std::array<Coord, 3> q {};
    int rootPc = 0;  // relative to the base tone
    int quality = Major;
    // true when the three points form one triangle of the lattice (drawn lit in the editor)
    bool isTriangle() const { return adjacent (q[0], q[1]) && adjacent (q[1], q[2]) && adjacent (q[0], q[2]); }
};

inline bool nameTriad (const std::array<Coord, 3>& q, int& rootPc, int& quality)
{
    int pcs[3] { offsetOf (q[0]), offsetOf (q[1]), offsetOf (q[2]) };
    if (pcs[0] == pcs[1] || pcs[1] == pcs[2] || pcs[0] == pcs[2]) return false;
    auto has = [&] (int r, int a, int b) {
        auto in = [&] (int x) { x = mod12 (x); return pcs[0] == x || pcs[1] == x || pcs[2] == x; };
        return in (r) && in (r + a) && in (r + b);
    };
    for (int r = 0; r < 12; ++r)
    {
        if (has (r, 4, 7)) { rootPc = r; quality = Major; return true; }
        if (has (r, 3, 7)) { rootPc = r; quality = Minor; return true; }
        if (has (r, 3, 6)) { rootPc = r; quality = Diminished; return true; }
    }
    // Augmented triads are symmetrical: name them from the first note of the window
    if (has (pcs[0], 4, 8)) { rootPc = pcs[0]; quality = Augmented; return true; }
    return false;
}

// Every run of three neighbouring notes (wrapping round the end) that forms a triad
struct Windows
{
    std::array<Window, kMaxNotes> w {};
    int n = 0;
};
inline Windows triadWindows (const Path& o)
{
    Windows out;
    if (o.n < 3) return out;
    const int count = o.n > 3 ? o.n : 1;
    for (int k = 0; k < count; ++k)
    {
        Window win;
        win.q = { o[k], o[(k + 1) % o.n], o[(k + 2) % o.n] };
        if (nameTriad (win.q, win.rootPc, win.quality)) out.w[(size_t) out.n++] = win;
    }
    return out;
}

// What one step of the sequence plays
struct Step
{
    std::array<int, kMaxNotes> notes {};
    int count = 0;
    int length = 0;   // steps in the full cycle (notes for Arp, chords for Triad, 1 for Chord)
};
inline Step stepAt (const Path& o, int mode, int baseMidi, int index)
{
    Step s;
    if (mode == Arp)
    {
        s.length = o.n;
        const auto v = stackVoicing (o, baseMidi);
        s.notes[0] = v[(size_t) (index % o.n)];
        s.count = 1;
    }
    else if (mode == Triad)
    {
        const auto w = triadWindows (o);
        s.length = w.n;
        if (w.n == 0) return s;
        const auto& win = w.w[(size_t) (index % w.n)];
        for (int k = 0; k < 3; ++k) s.notes[(size_t) k] = closeVoice (win.q[(size_t) k], baseMidi);
        s.count = 3;
    }
    else
    {
        s.length = 1;
        const auto v = stackVoicing (o, baseMidi);
        for (int k = 0; k < o.n; ++k) s.notes[(size_t) k] = v[(size_t) k];
        s.count = o.n;
    }
    return s;
}

//==============================================================================
// Preset walks. modes lists where each works best: A = Arp, T = Triad, C = Chord.
struct Preset
{
    const char* name;
    const char* symbol;   // chord suffix shown in Chord mode, nullptr for scales and ladders
    const char* modes;
    Path path;
    const char* description;
};

inline const std::vector<Preset>& presets()
{
    static const Path hex { { 0, 0 }, { 1, -1 }, { 0, -1 }, { 1, -2 }, { 0, -2 }, { 1, -3 } };
    static const Path oct { { 0, 0 }, { 1, 0 }, { 1, -1 }, { 2, -1 }, { 2, -2 }, { 3, -2 }, { 3, -3 }, { 4, -3 } };
    static const std::vector<Preset> list {
        { "Major triad",      "",      "AC", { { 0, 0 }, { 1, 0 }, { 0, 1 } }, "Root, fifth and major third: the plain, bright starting point" },
        { "Minor triad",      "m",     "AC", { { 0, 0 }, { 1, 0 }, { 1, -1 } }, "Root, fifth and minor third: the major shape flipped across the fifth" },
        { "Major 7",          "maj7",  "AC", { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } }, "A major triad plus the major 7th: soft and open" },
        { "Minor 7",          "m7",    "AC", { { 0, 0 }, { 1, -1 }, { 1, 0 }, { 2, -1 } }, "Zigzags up the lattice in minor and major thirds: warm and moody" },
        { "Dominant 7",       "7",     "AC", { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 2, -1 } }, "A major triad plus a flat 7th: a bluesy pull" },
        { "Major 9",          "maj9",  "AC", { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 }, { 2, 0 } }, "Major 7 with the 9th on top: airy" },
        { "Minor 9",          "m9",    "AC", { { 0, 0 }, { 1, -1 }, { 1, 0 }, { 2, -1 }, { 2, 0 } }, "Minor 7 with the 9th on top: neo-soul and deep house colour" },
        { "Stacked thirds",   "maj13", "AC", { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 }, { 2, 0 }, { 2, 1 }, { 3, 0 } }, "Every note of the scale built up in thirds (major 13, sharp 11)" },
        { "Pentatonic",       nullptr, "A",  { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 } }, "Five fifths in a row: hard to make it sound wrong" },
        { "Lydian line",      nullptr, "A",  { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 5, 0 }, { 6, 0 } }, "Seven fifths in a row: the whole scale, bright and floating" },
        { "Diminished 7",     "dim7",  "AC", { { 0, 0 }, { 1, -1 }, { 2, -2 }, { 3, -3 } }, "Straight along the minor-thirds line: tense and symmetrical" },
        { "Augmented",        "+",     "AC", { { 0, 0 }, { 0, 1 }, { 0, 2 } }, "Straight along the major-thirds line: dreamlike and unresolved" },
        { "Hexatonic roll",   nullptr, "A",  hex, "The hexatonic ladder as a fast arp: rolling, never settling in one key" },
        { "Octatonic roll",   nullptr, "A",  oct, "The octatonic ladder as a fast arp: restless and cinematic" },
        { "Fourths stack",    " quartal", "C", { { 0, 0 }, { -1, 0 }, { -2, 0 }, { -3, 0 } }, "Stacked fourths: the dub techno chord" },
        { "Open fifths",      "5add9", "C",  { { 0, 0 }, { 1, 0 }, { 2, 0 } }, "Root, fifth and 9th with no third: open and neutral" },
        { "Diatonic rise",    nullptr, "T",  { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 }, { 2, 0 }, { 2, 1 }, { 3, 0 } }, "Climbs through one major key a third at a time, then home" },
        { "Minor rise",       nullptr, "T",  { { 0, 0 }, { 1, -1 }, { 1, 0 }, { 2, -1 }, { 2, 0 }, { 3, -1 }, { 3, 0 } }, "The same climb starting from the minor chord" },
        { "Diatonic fall",    nullptr, "T",  { { 0, 0 }, { -1, 1 }, { -1, 0 }, { -2, 1 }, { -2, 0 }, { -3, 1 }, { -3, 0 } }, "Falls toward the flat keys a third at a time" },
        { "Hexatonic ladder", nullptr, "T",  hex, "Slides between major and minor chords a major third apart: the dark film-score sound" },
        { "Hexatonic rise",   nullptr, "T",  { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 }, { 0, 2 }, { 1, 2 } }, "The hexatonic cycle climbing the other way round" },
        { "Octatonic ladder", nullptr, "T",  oct, "Eight chords in two-step moves, a minor third apart: very cinematic" },
        { "Octatonic fall",   nullptr, "T",  { { 0, 0 }, { -1, 0 }, { 0, -1 }, { -1, -1 }, { 0, -2 }, { -1, -2 } }, "The octatonic cycle running the other way" },
    };
    return list;
}

inline int presetIndex (const char* name)
{
    const auto& p = presets();
    for (size_t k = 0; k < p.size(); ++k) if (std::strcmp (p[k].name, name) == 0) return (int) k;
    return -1;
}

inline bool presetSuits (const Preset& p, int mode)
{
    const char tag = mode == Arp ? 'A' : mode == Triad ? 'T' : 'C';
    return std::strchr (p.modes, tag) != nullptr;
}

// Short name printed on a slot pad
inline const char* shortName (const char* name)
{
    static const char* const table[][2] {
        { "Major triad", "MAJOR" }, { "Minor triad", "MINOR" }, { "Major 7", "MAJ 7" }, { "Minor 7", "MIN 7" },
        { "Dominant 7", "DOM 7" }, { "Major 9", "MAJ 9" }, { "Minor 9", "MIN 9" }, { "Stacked thirds", "13TH" },
        { "Pentatonic", "PENTA" }, { "Lydian line", "LYDIAN" }, { "Diminished 7", "DIM 7" }, { "Augmented", "AUG" },
        { "Hexatonic roll", "HEX" }, { "Octatonic roll", "OCTA" }, { "Fourths stack", "4THS" }, { "Open fifths", "5THS" },
        { "Diatonic rise", "DIATONIC" }, { "Minor rise", "MIN RISE" }, { "Diatonic fall", "FALL" }, { "Hexatonic ladder", "HEX" },
        { "Hexatonic rise", "HEX RISE" }, { "Octatonic ladder", "OCTA" }, { "Octatonic fall", "OCT FALL" } };
    for (auto& row : table) if (std::strcmp (row[0], name) == 0) return row[1];
    return "CUSTOM";
}

// What the 16 slots hold on a fresh instance: the walks that work best, most useful first
inline const char* defaultSlotPreset (int slot)
{
    static const char* const names[kSlots] {
        "Major triad", "Minor triad", "Major 7", "Minor 7", "Dominant 7", "Major 9", "Minor 9", "Stacked thirds",
        "Pentatonic", "Lydian line", "Diminished 7", "Augmented", "Fourths stack", "Hexatonic ladder", "Octatonic ladder", "Diatonic rise" };
    return names[(slot % kSlots + kSlots) % kSlots];
}

// Default mode for a preset: the first one it suits
inline int presetMode (const Preset& p)
{
    return p.modes[0] == 'T' ? Triad : p.modes[0] == 'C' ? Chord : Arp;
}
} // namespace tz
