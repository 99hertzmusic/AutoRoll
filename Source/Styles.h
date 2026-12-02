#pragma once
// AutoRoll styles: one click sets the roll's rate curve, length, rises, extras and built-in sounds. Free = TECH HOUSE
// (Features.h).
//
// APPEND ONLY. The style index is saved in sessions and the original five (0-4) must render bit-identically forever
// (Test/Main.cpp "golden"). New styles go on the end; the browser groups them by `group`, not by index.
//
// 1.1 styles come from onset measurements of 116 build / roll / fill loops in Sam's Splice library plus his own
// jungle fills (Desktop/TO CHECK/91 - AutoRoll styles/README.md has the table). Where the data is thin (bassline,
// breaks, afro house, big room, techno) the settings follow well-known production conventions.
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
};

inline constexpr Style styles[] = {
    // name            line                                                              len  curve   st en  curve  vel     swing  pitch  filt   space  width  clap   crash  kick         fill         fl  riser  bpm   triplet      voice  kroll  sn cl fi group         note
    { "TECH HOUSE",    "1/4 to 1/32 over 8 bars, kick out, gap, kick + crash drop",       3, steps,  1, 2, 0.50f, -10.0f, 0.50f,  3.0f, 0.60f, 0.40f, 0.35f, false, true,  kickAround,  fillGap,     1, 0.30f, 126, tripletOff, snare, false, 0, 0, 0, groupHouse,  "8 bars, gap, kick + crash" },
    { "HOUSE",         "1/8 to 1/16 snare + clap, flam into the drop",                    2, steps,  2, 1, 0.40f, -12.0f, 0.50f,  0.0f, 0.30f, 0.55f, 0.25f, true,  true,  kickAround,  fillFlam,    1, 0.00f, 124, tripletOff, snare, false, 0, 0, 0, groupHouse,  "Snare + clap, flam fill" },
    { "UK GARAGE",     "Shuffled 1/8 to 1/16 snares, reverse snare into the drop",        1, steps,  2, 1, 0.50f, -10.0f, 0.60f,  0.0f, 0.20f, 0.35f, 0.30f, true,  true,  kickDrop,    fillReverse, 1, 0.00f, 132, tripletOff, snare, false, 0, 0, 0, groupGarage, "Shuffled, reverse snare" },
    { "TRANCE BUILD",  "16-bar accelerando to 1/64, big pitch rise and riser",            4, smooth, 1, 3, 0.62f, -16.0f, 0.50f, 12.0f, 0.80f, 0.60f, 0.60f, false, true,  kickAround,  fillNone,    1, 0.55f, 138, tripletOff, snare, false, 0, 0, 0, groupBig,    "16 bars, smooth, +12 st" },
    { "HARD HOUSE",    "Bouncy 1/8 to 1/32 with clap, tom run into the drop",             2, steps,  2, 2, 0.45f,  -9.0f, 0.50f,  7.0f, 0.45f, 0.30f, 0.40f, true,  true,  kickAround,  fillToms,    2, 0.20f, 145, tripletOff, snare, false, 0, 0, 0, groupHard,   "Clap layer, tom run" },
    // ── 1.1 ──
    { "SPEED GARAGE",  "8 bars, shuffled 1/8 to 1/16, triplets at the end, riser, no gap", 3, steps, 2, 1, 0.30f, -12.0f, 0.62f,  2.0f, 0.25f, 0.30f, 0.35f, false, true,  kickAround,  fillNone,    1, 0.60f, 135, tripletEnd, snare, false, 4, 0, 0, groupGarage, "Shuffle + triplets, riser" },
    { "BASSLINE",      "4 bars, swung 1/8 to 1/32, snare + snappy clap, half-beat gap",   2, steps,  2, 2, 0.50f, -10.0f, 0.58f,  5.0f, 0.45f, 0.20f, 0.30f, true,  true,  kickAround,  fillGap,     0, 0.25f, 138, tripletOff, snare, false, 1, 1, 0, groupGarage, "Swung, clap, short gap" },
    { "HARD DANCE",    "Hard clap 1/8 to 1/32 with a kick roll, +12 st, 1-beat gap",      3, steps,  2, 2, 0.60f, -14.0f, 0.50f, 12.0f, 0.55f, 0.45f, 0.50f, false, true,  kickAround,  fillGap,     1, 0.45f, 150, tripletOff, clap,  true,  0, 3, 0, groupHard,   "Clap + kick roll, +12 st" },
    { "TECHNO",        "Steady 1/16 claps, the kick keeps going, big reverb, no crash",   3, steps,  3, 1, 0.50f, -20.0f, 0.50f,  3.0f, 0.70f, 0.80f, 0.50f, false, false, kickThrough, fillGap,     1, 0.50f, 132, tripletOff, clap,  false, 0, 2, 0, groupHard,   "Steady 1/16, kick stays" },
    { "JUNGLE / DNB",  "2 bars of break snare, 1/8 to 1/32, toms, kick + bass on the 1",  1, steps,  2, 2, 0.40f,  -8.0f, 0.50f,  7.0f, 0.20f, 0.25f, 0.35f, false, true,  kickDrop,    fillToms,    1, 0.30f, 172, tripletOff, snare, false, 5, 0, 0, groupBreaks, "Break snare, tom fill" },
    { "BREAKS",        "4 bars of crunchy snare, 1/8 into 1/16 triplets, half-beat gap",  2, steps,  2, 1, 0.45f, -11.0f, 0.54f,  4.0f, 0.35f, 0.30f, 0.40f, false, true,  kickDrop,    fillGap,     0, 0.35f, 132, tripletEnd, snare, false, 7, 0, 0, groupBreaks, "Triplet end, short gap" },
    { "AFRO HOUSE",    "Conga roll 1/8 to 1/16 over a kick that keeps going, no crash",   2, steps,  2, 1, 0.50f, -18.0f, 0.55f,  0.0f, 0.15f, 0.40f, 0.60f, false, false, kickThrough, fillToms,    2, 0.15f, 122, tripletOff, fill,  false, 0, 0, 3, groupHouse,  "Congas, kick stays" },
    { "DEEP / MINIMAL","2 bars of rim 1/16 to 1/32, filtered, the kick stays, 1-beat gap", 1, steps, 3, 2, 0.50f, -16.0f, 0.50f,  5.0f, 0.75f, 0.60f, 0.40f, false, false, kickThrough, fillGap,     1, 0.00f, 124, tripletOff, snare, false, 6, 0, 0, groupHouse,  "Short rim roll, filtered" },
    { "BIG ROOM",      "8 bars 1/4 to 1/64 with a kick roll, +12 st, huge riser, gap",    3, steps,  1, 3, 0.40f, -16.0f, 0.50f, 12.0f, 0.60f, 0.50f, 0.60f, true,  true,  kickAround,  fillGap,     1, 0.80f, 128, tripletOff, snare, true,  1, 2, 0, groupBig,    "Kick roll to 1/64, riser" },
};
inline constexpr int numStyles = 14;
static_assert (sizeof (styles) / sizeof (styles[0]) == numStyles, "numStyles");
inline constexpr int numOriginalStyles = 5;   // 1.0's styles: never change their rows (golden renders)

inline const char* const kickNames[] = { "OFF", "DROP HIT", "AFTER DROP", "OUT + BACK", "IN TILL FILL" };
inline const char* const fillNames[] = { "NONE", "FLAM", "TOM RUN", "REVERSE", "GAP" };
inline const char* const fillLenNames[] = { "1/2 BEAT", "1 BEAT", "2 BEATS", "1 BAR" };
inline const char* const slotNames[] = { "SNARE", "CLAP", "CRASH", "KICK", "FILL / TOM" };
inline const char* const tripletNames[] = { "OFF", "END", "ALL" };
inline const char* const voiceNames[] = { "SNARE", "CLAP", "", "", "PERC" };   // by slot: snare, clap, fill
} // namespace roll
