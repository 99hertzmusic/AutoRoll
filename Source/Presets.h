#pragma once
// AutoRoll 1.5 PRESETS: builds that aren't one smooth 1/8 > 1/32 ladder. A steadier main roll with little fills at the
// bar / phrase ends (BAR FILLS), getting denser toward the drop, across the genres; plus Sam's 6 favourite Splice rolls
// recreated hit by hit (RefHits.h, from the measurements in TO CHECK/96: refs.json).
//
// A preset = a STYLE (every dial it owns) + the preset's own dials (+ for the references, the hits as a note-editor
// layer, with each hit's own tune for the pitch curves one PITCH value can't make). Loading one is a single UNDO step;
// everything stays editable afterwards (dials, notes, sounds). Free: the first 3 (tech house, built on the free parts).
//
// APPEND ONLY (a session saves the preset's index, only to show its name).
//
// Fill choices are grounded in fills.csv / loops_barfills.csv (TO CHECK/96): tech house fills are mostly 1/16 (1/16T
// 18 %), 30 of 38 have flams, 1 beat to 1 bar long; garage is the most triplet-heavy (1/8T) with flams; DnB fills are
// short 3-hit pickups; hard dance fills are flams; bar-end fills land on the last bar of 4 or 8 and get denser into
// the drop (GROWS). Trance and bassline have no fill data, so their fills are sparse (every 4 bars) per research.md.
#include "Styles.h"
#include "RefHits.h"
#include <vector>

namespace roll
{
struct PresetDial { const char* id; float v; };
struct Preset
{
    const char* name;
    const char* line;          // one line in the browser
    int group;                 // browser column (groupNames, + groupRefs)
    int style;                 // the style it starts from
    bool free;
    float bpm;                 // the tempo it's made for (shown; renders use it)
    std::vector<PresetDial> dials;
    std::array<int, numSlots> snd;   // built-in sounds (-1 = the style's own)
    const RefHit* ref = nullptr;     // the references: the hits as a note-editor layer
    int refCount = 0;
};

inline constexpr int groupRefs = numGroups;   // the 6th browser column
inline const char* const presetGroupNames[] = { "HOUSE", "GARAGE", "HARD + TECHNO", "BIG BUILDS", "BREAKS", "SAM'S REFERENCES" };

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        // ── free: tech house, made of the free parts (rates, curve, velocity, FEEL) + bar fills ──
        { "GROOVE HOLD", "A steady 1/8 groove, 1/16 fills every 2 bars, denser into the drop", groupHouse, 0, true, 126,
          { { "length", 3 }, { "startRate", 2 }, { "endRate", 0 }, { "curveType", 0 }, { "curve", 50 }, { "velocity", -12 }, { "velShape", 1 },
            { "barFills", 2 }, { "barFillLen", 1 }, { "barFillRate", bf16 }, { "barFillVoice", 0 }, { "barFillGrow", 1 } }, { -1, -1, -1, -1, -1 } },
        { "FLAM TURNAROUND", "Steady 1/16 with a 2-beat flam turnaround every 4 bars", groupHouse, 0, true, 126,
          { { "length", 3 }, { "startRate", 3 }, { "endRate", 1 }, { "curveType", 0 }, { "curve", 50 }, { "velocity", -13 }, { "velShape", 1 },
            { "barFills", 1 }, { "barFillLen", 2 }, { "barFillRate", bfFlams }, { "barFillVoice", 0 }, { "barFillGrow", 1 } }, { 4, -1, -1, -1, -1 } },
        { "TRIPLET TAG", "Steps up to 1/32 with a 1/16T tag at the end of every 2 bars", groupHouse, 0, true, 126,
          { { "length", 3 }, { "startRate", 2 }, { "endRate", 2 }, { "curveType", 0 }, { "curve", 45 }, { "velocity", -12 }, { "velShape", 1 },
            { "barFills", 2 }, { "barFillLen", 1 }, { "barFillRate", bf16T }, { "barFillVoice", 0 }, { "barFillGrow", 0 } }, { -1, -1, -1, -1, -1 } },
        // ── upgrade ──
        { "PEAK TIME PUSH", "Tech house: kick roll, crashes 2 bars > bar > beat, 1/32 fills that grow", groupHouse, 0, false, 127,
          { { "length", 3 }, { "startRate", 2 }, { "endRate", 2 }, { "curve", 50 }, { "barFills", 2 }, { "barFillLen", 1 }, { "barFillRate", bf32 },
            { "barFillGrow", 1 }, { "crashBuild", 2 }, { "crashLead", 1 }, { "kickFast", 1 }, { "riser", 25 }, { "riserLen", 1 } }, { 2, -1, 1, 0, -1 } },
        { "DISCO PICKUP", "House: steady 1/8 snare + clap, 2-beat 1/16 fills, a flam into the drop", groupHouse, 1, false, 124,
          { { "length", 3 }, { "startRate", 2 }, { "endRate", 0 }, { "curve", 50 }, { "clap", 1 }, { "barFills", 2 }, { "barFillLen", 2 },
            { "barFillRate", bf16 }, { "barFillGrow", 1 }, { "fill", fillFlam }, { "fillLength", 1 } }, { 2, 0, -1, -1, -1 } },
        { "CONGA CALL", "Afro: a conga roll with 1/8T calls every 2 bars on the toms", groupHouse, 11, false, 122,
          { { "length", 3 }, { "barFills", 2 }, { "barFillLen", 2 }, { "barFillRate", bf8T }, { "barFillVoice", bfPerc }, { "swing", 55 } }, { -1, -1, -1, -1, 3 } },
        { "RIM TICKLE", "Minimal: rim at 1/16 out of a filter, 1/16T ticks every 2 bars", groupHouse, 12, false, 124,
          { { "length", 3 }, { "startRate", 3 }, { "endRate", 2 }, { "barFills", 2 }, { "barFillLen", 1 }, { "barFillRate", bf16T }, { "barFillGrow", 1 } }, { 6, -1, -1, -1, -1 } },
        { "TWO-STEP SKIP", "UK garage: shuffled, a 1/8T skip every bar, reverse snare in", groupGarage, 2, false, 132,
          { { "length", 2 }, { "swing", 62 }, { "barFills", 3 }, { "barFillLen", 1 }, { "barFillRate", bf8T }, { "fill", fillReverse } }, { 0, 1, -1, -1, -1 } },
        { "WAREHOUSE SHUFFLE", "Speed garage: shuffle, flams every 2 bars that grow, kick roll", groupGarage, 5, false, 135,
          { { "length", 3 }, { "barFills", 2 }, { "barFillLen", 1 }, { "barFillRate", bfFlams }, { "barFillGrow", 1 }, { "crashLead", 1 } }, { -1, -1, -1, -1, -1 } },
        { "BASSLINE BOUNCE", "Bassline: swung snare + snappy clap, a flam bounce every 2 bars", groupGarage, 6, false, 138,
          { { "length", 2 }, { "barFills", 2 }, { "barFillLen", 1 }, { "barFillRate", bfFlams } }, { -1, -1, -1, -1, -1 } },
        { "HARD HOUSE HOLD", "1/16 out of a filter, flams, kick build, crashes 2 bars > bar > beat", groupHard, 4, false, 145,
          { { "length", 3 }, { "kick", kickBuild }, { "crashBuild", 1 }, { "crashLead", 1 }, { "barFills", 2 }, { "barFillLen", 1 },
            { "barFillRate", bfFlams }, { "barFillGrow", 1 } }, { 3, -1, 1, 1, -1 } },
        { "STEEL PULSE", "Techno: steady 1/16 claps, 1/32 bursts every 4 bars, +7 st", groupHard, 8, false, 132,
          { { "length", 3 }, { "pitch", 7 }, { "barFills", 1 }, { "barFillLen", 0 }, { "barFillRate", bf32 }, { "barFillGrow", 1 } }, { -1, 2, -1, -1, -1 } },
        { "UPLIFT SIXTEEN", "Trance: 16 bars, smooth, 1/16 fills every 4 bars, riser, gap", groupBig, 3, false, 138,
          { { "barFills", 1 }, { "barFillLen", 1 }, { "barFillRate", bf16 }, { "barFillGrow", 1 } }, { -1, -1, -1, -1, -1 } },
        { "MAINSTAGE LADDER", "Big room: 1/4 to 1/64, 1/16 fills every 4 bars, kick roll, riser", groupBig, 13, false, 128,
          { { "barFills", 1 }, { "barFillLen", 1 }, { "barFillRate", bf16 }, { "barFillGrow", 1 }, { "crashLead", 1 } }, { -1, -1, -1, -1, -1 } },
        { "AMEN PICKUPS", "Jungle: break snare, a 3-hit pickup every bar, tom fill", groupBreaks, 9, false, 172,
          { { "length", 2 }, { "barFills", 3 }, { "barFillLen", 1 }, { "barFillRate", bfPickup } }, { -1, -1, -1, -1, 1 } },
        { "BREAKBEAT TUMBLE", "Breaks: crunchy snare, 1/16T tumbles every 2 bars, short gap", groupBreaks, 10, false, 132,
          { { "length", 2 }, { "barFills", 2 }, { "barFillLen", 1 }, { "barFillRate", bf16T } }, { -1, -1, -1, -1, -1 } },
        // ── Sam's references, hit by hit (no audio: the measured beats, levels and pitch). Named by character. ──
        { "TONAL GATE RUSH", "Ref (MDTH2 128): 16ths, then a gated stutter; a low-pass opens", groupRefs, 12, false, 128,
          { { "length", 1 }, { "filterMode", 1 }, { "filter", 54 }, { "pitch", 0 }, { "space", 10 }, { "width", 20 }, { "riser", 0 }, { "crash", 0 },
            { "crashBuild", 0 }, { "kick", 0 }, { "fill", 0 }, { "clap", 0 }, { "swing", 50 }, { "voice", 0 } }, { 4, -1, -1, -1, -1 }, refA, refACount },
        { "EURO 3-3-2 SWELL", "Ref (Eurodance 132): 3-3-2 accented 16ths from silence, a silent bar", groupRefs, 3, false, 132,
          { { "length", 3 }, { "curveType", 0 }, { "filterMode", 0 }, { "filter", 50 }, { "pitch", 0 }, { "space", 15 }, { "width", 25 }, { "riser", 0 },
            { "crash", 0 }, { "kick", 0 }, { "clap", 0 }, { "fill", fillGap }, { "fillLength", 3 }, { "swing", 50 } }, { 1, -1, -1, -1, -1 }, refB, refBCount },
        { "SWUNG 16 CLIMB", "Ref (Precision TH 133): swung 16ths, a smooth 7.6 dB climb", groupRefs, 0, false, 133,
          { { "length", 2 }, { "swing", 54 }, { "filter", 0 }, { "pitch", 0 }, { "space", 20 }, { "width", 20 }, { "riser", 0 }, { "crash", 0 }, { "crashBuild", 0 },
            { "kick", 0 }, { "fill", 0 }, { "clap", 0 } }, { 2, -1, -1, -1, -1 }, refC, refCCount },
        { "KICK PITCH RAMP", "Ref (MDTH 130, part 1 over 8 bars): 8th kicks that sag, 16ths that climb", groupRefs, 0, false, 130,
          { { "length", 3 }, { "filter", 0 }, { "pitch", 0 }, { "space", 5 }, { "width", 0 }, { "riser", 0 }, { "crash", 0 }, { "crashBuild", 0 },
            { "kick", 0 }, { "fill", 0 }, { "clap", 0 } }, { -1, -1, -1, 0, -1 }, refD1, refD1Count },
        { "PITCH DIVE ROLL", "Ref (MDTH 130, part 2 over 8 bars): 16ths, 32nds, a dive, a swoop up", groupRefs, 0, false, 130,
          { { "length", 3 }, { "filter", 0 }, { "pitch", 0 }, { "space", 10 }, { "width", 20 }, { "riser", 0 }, { "crash", 0 }, { "crashBuild", 0 },
            { "kick", 0 }, { "fill", 0 }, { "clap", 0 } }, { 4, -1, -1, -1, -1 }, refD2, refD2Count },
        { "GARAGE RATE RISER", "Ref (DOT UKG 132): 8ths > 16ths > 32nds out of a low-pass, a 1-beat gap", groupRefs, 2, false, 132,
          { { "length", 1 }, { "filterMode", 1 }, { "filter", 75 }, { "space", 40 }, { "width", 25 }, { "pitch", 0 }, { "fill", fillGap }, { "fillLength", 1 },
            { "swing", 50 }, { "crash", 0 }, { "kick", 0 }, { "clap", 0 }, { "riser", 0 } }, { 0, -1, -1, -1, -1 }, refE, refECount },
    };
    return p;
}
inline int numPresets() { return (int) presets().size(); }
} // namespace roll
