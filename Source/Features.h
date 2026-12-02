#pragma once
#include <juce_core/juce_core.h>
// AutoRoll 1.1: THE free / upgrade split.
// Everything about what is free and what needs the upgrade lives in this file. To move a feature, flip its flag:
// the processor (audio), the editor (padlocks), the drag-out and the tests all read it.
//
// Free = a basic roll: the TECH HOUSE style, the built-in snare, LENGTH, rates (START / END / STEPS or SMOOTH,
// CURVE), the velocity ramp, DROP AT BAR or MIDI NOTE, OUTPUT.
// Upgrade (licence key or 7-day trial) = the other 13 styles, SWING + TRIPLETS, the rises (PITCH, FILTER, SPACE,
// WIDTH), the extras (CLAP layer, CRASH, KICK incl. KICK ROLL, END FILL, RISER, the roll on CLAP / PERC), every other
// sound (built-in and your own), DRUM FINDER (NEXT / PREV / SIMILAR from your folders) and AUDIO / MIDI drag-out.
// 1.1 (2 Dec 2026): free stays TECH HOUSE only. 9 new styles are all upgrade (more reasons to upgrade; the free
// tech house roll is already the most-used genre for our audience).
// Locked settings stay in the session untouched; they just don't play until the upgrade (processor: effective()).

namespace ar
{
inline constexpr const char* licenceId = "autoroll";   // NOT yet in the server's LICENCE_PRODUCTS allowlist: add before launch

namespace gate
{
    inline constexpr bool upgradeStyles     = true;   // every style but TECH HOUSE (style 0)
    inline constexpr bool upgradeRise       = true;   // PITCH, FILTER, SPACE, WIDTH
    inline constexpr bool upgradeExtras     = true;   // CLAP layer, CRASH, KICK (+ KICK ROLL), END FILL, RISER, roll VOICE
    inline constexpr bool upgradeSounds     = true;   // any sound but the first built-in snare (other built-ins + your files)
    inline constexpr bool upgradeDrumFinder = true;   // DRUM FINDER: NEXT / PREV / SIMILAR through your indexed folders
    inline constexpr bool upgradeDrag       = true;   // AUDIO + MIDI drag-out of the rendered roll
    inline constexpr bool upgradeSwing      = true;   // SWING (UK garage shuffle) + TRIPLETS

    inline bool style (int s, bool u)    { return u || s == 0 || ! upgradeStyles; }
    inline bool rise (bool u)            { return u || ! upgradeRise; }
    inline bool extras (bool u)          { return u || ! upgradeExtras; }
    inline bool sounds (bool u)          { return u || ! upgradeSounds; }
    inline bool drumFinder (bool u)      { return u || ! upgradeDrumFinder; }
    inline bool drag (bool u)            { return u || ! upgradeDrag; }
    inline bool swing (bool u)           { return u || ! upgradeSwing; }
}

// The upgrade panel's list (keep in step with the flags above).
inline const char* const upgradeLines[] = {
    "14 styles: house, garage, speed garage, bassline, hard dance, techno, jungle, afro, big room...",
    "Pitch rise, filter sweep, growing space and stereo width",
    "Kick out then back (or a kick roll), crash, end fills (gap, flam, toms, reverse)",
    "DRUM FINDER: NEXT / PREV / SIMILAR through your own snares while it plays",
    "Drag the roll into your DAW as audio or MIDI. Swing, triplets, clap layer + riser",
};
inline constexpr int numUpgradeLines = 5;
inline const char* const freeLine = "Free forever: the tech house roll, built-in snare, length, rates and velocity";
} // namespace ar

// DRUM FINDER (Source/Finder, a byte-identical copy of AutoDrums 2.0's module) asks ad::gate whether the finder is
// unlocked. In AutoRoll the whole finder is in the upgrade, the same as AutoDrums.
namespace ad
{
namespace gate
{
    inline bool drumFinder (bool unlocked)  { return ar::gate::drumFinder (unlocked); }
    inline int  folderLimit (bool unlocked) { return drumFinder (unlocked) ? 1 << 20 : 0; }
}
}
