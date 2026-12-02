#pragma once
// AutoRoll styles: one click sets the roll's rate curve, length, rises, extras and built-in sounds. Free = TECH HOUSE
// (Features.h).
//
// APPEND ONLY. The style index is saved in sessions; new styles go on the end and the browser groups them by `group`.
//
// 1.2 (2 Dec 2026): every style re-made from Sam's library (Desktop/TO CHECK/94 - AutoRoll 1.2/research.md):
// 137 Splice + pack build files measured layer by layer (snare, kick, crash, filter, level per bar) and 16 producer
// projects (Sample World hard house, hard dance, speed garage, minimal) read note by note, automation included.
// No style plays a 4/4 kick any more (Sam: "you've added a 4/4 kick beat at the end, that's not needed").
// The five 1.0 styles changed on purpose (Test/Main.cpp goldens are now 1.2's).
#include "RollPlan.h"

namespace roll
{
enum StyleGroup : int { groupHouse = 0, groupGarage, groupHard, groupBig, groupBreaks, numGroups };
inline const char* const groupNames[] = { "HOUSE", "GARAGE", "HARD + TECHNO", "BIG BUILDS", "BREAKS" };

struct Style
{
    const char* name;
    const char* line;        // one line under the name
    int lengthIdx;           // lengthChoices
    int curveType;
    int startIdx, endIdx;    // startChoices / endChoices
    float curve, velDb, swing, pitch, filter, space, width;
    bool clap, crash;
    int kick, fill, fillLen;
    float riser;
    float bpm;               // the tempo it's made for (demo / audition default when the host has none)
    // 1.1
    int triplet;             // Triplets
    int voice;               // what plays the roll: snare, clap or fill (percussion)
    bool kickRoll;
    int snareSnd, clapSnd, fillSnd;   // built-in sounds (only replace a built-in: your own files stay)
    int group;
    const char* note;        // the browser's short note (plain words)
    // 1.2
    int velShape;            // FEEL: ramp / accents / wave
    int filterMode;          // FILTER: high-pass up / low-pass opens
    int crashBuild;          // bars of 1/4-note crashes before the drop (0 off)
    int kickRollBars;        // KICK ROLL length (kick = ROLL)
};

inline constexpr Style styles[] = {
    // name            line                                                                 len curve   st en  curve  vel     swing  pitch  filt   space  width  clap   crash  kick         fill         fl riser  bpm   triplet      voice  kroll  sn cl fi group        note                          feel        filter          cr kb
    { "TECH HOUSE",    "Snare steps up 1/8 > 1/16 > 1/32, kick roll + 1/4 crashes at the end", 3, steps,  2, 2, 0.45f, -12.0f, 0.50f,  0.0f, 0.55f, 0.35f, 0.35f, false, true,  kickRollEnd, fillNone,    1, 0.30f, 126, tripletOff, snare, false, 0, 0, 0, groupHouse,  "Steps, kick roll, 1/4 crash",  velAccents, filterLowPass,  2, 2 },
    { "HOUSE",         "1/8 to 1/16 snare + clap, flam into the drop",                         2, steps,  2, 1, 0.40f, -12.0f, 0.50f,  0.0f, 0.30f, 0.55f, 0.25f, true,  true,  kickOff,     fillFlam,    1, 0.00f, 124, tripletOff, snare, false, 0, 0, 0, groupHouse,  "Snare + clap, flam fill",      velAccents, filterHighPass, 0, 2 },
    { "UK GARAGE",     "Shuffled 1/8 to 1/16 snares, reverse snare into the drop",             1, steps,  2, 1, 0.50f, -10.0f, 0.60f,  0.0f, 0.20f, 0.35f, 0.30f, true,  true,  kickOff,     fillReverse, 1, 0.00f, 132, tripletOff, snare, false, 0, 0, 0, groupGarage, "Shuffled, reverse snare",      velAccents, filterHighPass, 0, 2 },
    { "TRANCE BUILD",  "16 bars speeding up to 1/32, +12 st, riser, quiet last half bar",      4, smooth, 2, 2, 0.62f, -16.0f, 0.50f, 12.0f, 0.80f, 0.60f, 0.60f, false, true,  kickOff,     fillGap,     2, 0.55f, 138, tripletOff, snare, false, 0, 0, 0, groupBig,    "16 bars, smooth, +12 st",      velAccents, filterHighPass, 0, 2 },
    { "HARD HOUSE",    "1/16 snare all the way, opening from a filter, up-and-down velocity",  3, steps,  3, 1, 0.50f, -16.0f, 0.50f,  2.0f, 0.85f, 0.30f, 0.40f, false, true,  kickOff,     fillNone,    1, 0.20f, 145, tripletOff, snare, false, 3, 0, 0, groupHard,   "Steady 1/16 out of a filter",  velWave,    filterLowPass,  0, 2 },
    { "SPEED GARAGE",  "8 bars, shuffled 1/8 to 1/16T out of a filter, 1/8 kick roll",         3, steps,  2, 1, 0.30f, -12.0f, 0.62f,  2.0f, 0.65f, 0.30f, 0.35f, false, true,  kickRollEnd, fillNone,    1, 0.60f, 135, tripletEnd, snare, false, 4, 0, 0, groupGarage, "Shuffle, filter, kick roll",   velAccents, filterLowPass,  1, 1 },
    { "BASSLINE",      "4 bars, swung 1/8 to 1/32, snare + snappy clap, half-beat gap",        2, steps,  2, 2, 0.50f, -10.0f, 0.58f,  5.0f, 0.45f, 0.20f, 0.30f, true,  true,  kickOff,     fillGap,     0, 0.25f, 138, tripletOff, snare, false, 1, 1, 0, groupGarage, "Swung, clap, short gap",       velAccents, filterHighPass, 0, 2 },
    { "HARD DANCE",    "8 bars of hard clap at a steady 1/16, kick roll, +12 st",              3, steps,  3, 1, 0.80f, -14.0f, 0.50f, 12.0f, 0.55f, 0.45f, 0.50f, false, true,  kickRollEnd, fillNone,    1, 0.45f, 150, tripletOff, clap,  false, 0, 3, 0, groupHard,   "1/16 clap, kick roll, +12 st", velRamp,    filterHighPass, 1, 1 },
    { "TECHNO",        "Steady 1/16 claps, big reverb + filter, 1-beat gap, no crash",         3, steps,  3, 1, 0.50f, -20.0f, 0.50f,  3.0f, 0.70f, 0.80f, 0.50f, false, false, kickOff,     fillGap,     1, 0.50f, 132, tripletOff, clap,  false, 0, 2, 0, groupHard,   "Steady 1/16, big reverb",      velAccents, filterHighPass, 0, 2 },
    { "JUNGLE / DNB",  "2 bars of break snare, 1/8 to 1/32, tom fill",                         1, steps,  2, 2, 0.40f,  -8.0f, 0.50f,  7.0f, 0.20f, 0.25f, 0.35f, false, true,  kickOff,     fillToms,    1, 0.30f, 172, tripletOff, snare, false, 5, 0, 0, groupBreaks, "Break snare, tom fill",        velAccents, filterHighPass, 0, 2 },
    { "BREAKS",        "4 bars of crunchy snare, 1/8 into 1/16 triplets, half-beat gap",       2, steps,  2, 1, 0.45f, -11.0f, 0.54f,  4.0f, 0.35f, 0.30f, 0.40f, false, true,  kickOff,     fillGap,     0, 0.35f, 132, tripletEnd, snare, false, 7, 0, 0, groupBreaks, "Triplet end, short gap",       velAccents, filterHighPass, 0, 2 },
    { "AFRO HOUSE",    "Conga roll 1/8 to 1/16, a long level rise, no crash",                  2, steps,  2, 1, 0.50f, -18.0f, 0.55f,  0.0f, 0.15f, 0.40f, 0.60f, false, false, kickOff,     fillToms,    2, 0.15f, 122, tripletOff, fill,  false, 0, 0, 3, groupHouse,  "Congas, long rise",            velAccents, filterHighPass, 0, 2 },
    { "DEEP / MINIMAL","4 bars of rim at 1/16, 1/32 late, opening from a filter",              2, steps,  3, 2, 0.75f, -14.0f, 0.50f,  0.0f, 0.70f, 0.60f, 0.40f, false, false, kickOff,     fillGap,     0, 0.00f, 124, tripletOff, snare, false, 6, 0, 0, groupHouse,  "Rim 1/16, filter opens",       velAccents, filterLowPass,  0, 2 },
    { "BIG ROOM",      "8 bars 1/4 to 1/64, 1/8 > 1/16 kick roll, +12 st, huge riser, gap",    3, steps,  1, 3, 0.40f, -16.0f, 0.50f, 12.0f, 0.60f, 0.50f, 0.60f, true,  true,  kickRollEnd, fillGap,     0, 0.80f, 128, tripletOff, snare, false, 1, 2, 0, groupBig,    "To 1/64, kick roll, riser",    velAccents, filterHighPass, 2, 2 },
};
inline constexpr int numStyles = 14;
static_assert (sizeof (styles) / sizeof (styles[0]) == numStyles, "numStyles");
inline constexpr int numOriginalStyles = 5;   // 1.0's styles (re-tuned in 1.2; the tests pin their renders)

inline const char* const kickNames[] = { "OFF", "DROP HIT", "BUILD", "ROLL", "ROLL + HIT" };
inline const char* const kickMenuNames[] = { "Off", "One hit on the drop", "Build: single kicks that come closer (hard house)",
                                           "Roll: 1/8 then 1/16 near the end (tech house)", "Roll, then one hit on the drop" };
inline const char* const feelNames[] = { "RAMP", "ACCENTS", "WAVE" };
inline const char* const crashBuildNames[] = { "OFF", "1 BAR", "2 BARS" };
inline const char* const kickRollNames[] = { "1 BAR", "2 BARS", "4 BARS" };
inline const char* const fillNames[] = { "NONE", "FLAM", "TOM RUN", "REVERSE", "GAP" };
inline const char* const fillLenNames[] = { "1/2 BEAT", "1 BEAT", "2 BEATS", "1 BAR" };
inline const char* const slotNames[] = { "SNARE", "CLAP", "CRASH", "KICK", "FILL / TOM" };
inline const char* const tripletNames[] = { "OFF", "END", "ALL" };
inline const char* const voiceNames[] = { "SNARE", "CLAP", "", "", "PERC" };   // by slot: snare, clap, fill
} // namespace roll
