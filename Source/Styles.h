#pragma once
// AutoRoll styles: one click sets the roll's rate curve, length, rises and extras. Free = TECH HOUSE (Features.h).
#include "RollPlan.h"

namespace roll
{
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
};

inline constexpr Style styles[] = {
    // name           line                                                          len  curve   start end  curve  vel    swing pitch filt space width clap  crash kick        fill         fl  riser bpm
    { "TECH HOUSE",   "1/4 to 1/32 over 8 bars, kick out, gap, kick + crash drop",   3, steps,  1, 2,  0.50f, -10.0f, 0.50f, 3.0f, 0.60f, 0.40f, 0.35f, false, true, kickAround, fillGap,     1, 0.30f, 126 },
    { "HOUSE",        "1/8 to 1/16 snare + clap, flam into the drop",                2, steps,  2, 1,  0.40f, -12.0f, 0.50f, 0.0f, 0.30f, 0.55f, 0.25f, true,  true, kickAround, fillFlam,    1, 0.00f, 124 },
    { "UK GARAGE",    "Shuffled 1/8 to 1/16 snares, reverse snare into the drop",    1, steps,  2, 1,  0.50f, -10.0f, 0.60f, 0.0f, 0.20f, 0.35f, 0.30f, true,  true, kickDrop,   fillReverse, 1, 0.00f, 132 },
    { "TRANCE BUILD", "16-bar accelerando to 1/64, big pitch rise and riser",        4, smooth, 1, 3,  0.62f, -16.0f, 0.50f, 12.0f, 0.80f, 0.60f, 0.60f, false, true, kickAround, fillNone,    1, 0.55f, 138 },
    { "HARD HOUSE",   "Bouncy 1/8 to 1/32 with clap, tom run into the drop",         2, steps,  2, 2,  0.45f, -9.0f,  0.50f, 7.0f, 0.45f, 0.30f, 0.40f, true,  true, kickAround, fillToms,    2, 0.20f, 145 },
};
inline constexpr int numStyles = 5;

inline const char* const kickNames[] = { "OFF", "DROP HIT", "AFTER DROP", "OUT + BACK" };
inline const char* const fillNames[] = { "NONE", "FLAM", "TOM RUN", "REVERSE", "GAP" };
inline const char* const fillLenNames[] = { "1/2 BEAT", "1 BEAT", "2 BEATS", "1 BAR" };
inline const char* const slotNames[] = { "SNARE", "CLAP", "CRASH", "KICK", "FILL / TOM" };
} // namespace roll
