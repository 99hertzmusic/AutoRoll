#pragma once
#include <juce_core/juce_core.h>
// AutoRoll 1.5: THE free / upgrade split.
// Everything about what is free and what needs the upgrade lives in this file. To move a feature, flip its flag:
// the processor (audio), the editor (padlocks), the drag-out and the tests all read it.
//
// Free = a basic roll: the TECH HOUSE style, the built-in snare, LENGTH, rates (START / END / STEPS or SMOOTH,
// CURVE), the velocity ramp and its FEEL (ramp / accents / wave, 1.2), DROP AT BAR or MIDI NOTE, OUTPUT.
// Upgrade (licence key or 7-day trial) = the other 13 styles, SWING + TRIPLETS, the rises (PITCH, FILTER, SPACE,
// WIDTH), the extras (CLAP layer, CRASH, KICK incl. KICK ROLL, END FILL, RISER, the roll on CLAP / PERC), every other
// sound (built-in and your own), DRUM FINDER (the full browser, NEXT / PREV / SIMILAR) and AUDIO / MIDI drag-out.
// 1.3 NOTE EDITOR (Sam, 2 Dec 2026: "editing is part of the upgrade"): free SHOWS the lanes (every hit, its level, the
// markers) but can't change them; adding / moving / deleting hits, levels, SET STEP, the START / END markers, UNDO and
// RESET are the upgrade. AutoChop has no free tier at all (its chop lane and slice markers need the licence), so this
// matches it. Edits saved in a session stay there and play again after the upgrade (like every locked setting).
// 1.4 (Sam): per-sound PAN / FILTER / SPACE / TUNE / DRIVE are the upgrade. MUTE / SOLO per lane are free (basic).
// 1.2: FILTER's low-pass mode is part of the rises; the KICK ROLL / BUILD, its length and the 1/4 CRASHES are extras.
// 1.1 (2 Dec 2026): free stays TECH HOUSE only. 9 new styles are all upgrade (more reasons to upgrade; the free
// tech house roll is already the most-used genre for our audience).
// 1.5 (Sam): PRESETS, RANDOM on every part, NEW ROLL, the locks and the knob dice are the upgrade, except 3 tech house
// presets (GROOVE HOLD, FLAM TURNAROUND, TRIPLET TAG: the free parts + their BAR FILLS). Free plays BAR FILLS only as
// those 3 presets set them; any other BAR FILLS setting is saved and plays after the upgrade.
// Locked settings stay in the session untouched; they just don't play until the upgrade (processor: effective()).

namespace ar
{
inline constexpr const char* licenceId = "autoroll";   // NOT yet in the server's LICENCE_PRODUCTS allowlist: add before launch

namespace gate
{
    inline constexpr bool upgradeStyles     = true;   // every style but TECH HOUSE (style 0)
    inline constexpr bool upgradeRise       = true;   // PITCH, FILTER (high-pass or low-pass), SPACE, WIDTH
    inline constexpr bool upgradeExtras     = true;   // CLAP layer, CRASH (+ 1/4 crashes), KICK (roll / build), END FILL, RISER, roll VOICE
    inline constexpr bool upgradeSounds     = true;   // any sound but the first built-in snare (other built-ins + your files)
    inline constexpr bool upgradeDrumFinder = true;   // DRUM FINDER: the browser + NEXT / PREV / SIMILAR through your folders
    inline constexpr bool upgradeDrag       = true;   // AUDIO + MIDI drag-out of the rendered roll
    inline constexpr bool upgradeSwing      = true;   // SWING (UK garage shuffle) + TRIPLETS
    inline constexpr bool upgradeEdit       = true;   // 1.3 NOTE EDITOR: change hits, SET STEP, START / END markers (crop)
    inline constexpr bool upgradeSoundFx    = true;   // 1.4 per-sound PAN, FILTER, SPACE, TUNE, DRIVE (MUTE / SOLO are free)
    inline constexpr bool upgradeRandom     = true;   // 1.5 RANDOM per part, NEW ROLL, locks, knob dice, RANDOM SOUNDS
    inline constexpr bool upgradePresets    = true;   // 1.5 presets (3 tech house presets stay free)
    inline constexpr bool upgradeBarFills   = true;   // 1.5 BAR FILLS beyond what the free presets set

    inline bool style (int s, bool u)    { return u || s == 0 || ! upgradeStyles; }
    inline bool rise (bool u)            { return u || ! upgradeRise; }
    inline bool extras (bool u)          { return u || ! upgradeExtras; }
    inline bool sounds (bool u)          { return u || ! upgradeSounds; }
    inline bool drumFinder (bool u)      { return u || ! upgradeDrumFinder; }
    inline bool drag (bool u)            { return u || ! upgradeDrag; }
    inline bool swing (bool u)           { return u || ! upgradeSwing; }
    inline bool edit (bool u)            { return u || ! upgradeEdit; }
    inline bool soundFx (bool u)         { return u || ! upgradeSoundFx; }
    inline bool random (bool u)          { return u || ! upgradeRandom; }
    inline bool preset (bool isFree, bool u) { return u || isFree || ! upgradePresets; }
    inline bool barFills (bool u)        { return u || ! upgradeBarFills; }
}

// The upgrade panel's list (keep in step with the flags above).
inline const char* const upgradeLines[] = {
    "NEW ROLL + RANDOM on every part with locks, 19 more presets incl. 6 reference rolls",
    "14 styles: house, garage, speed garage, bassline, hard dance, techno, jungle, afro, big room...",
    "Pitch, filter, space, width, swing, triplets, bar fills, clap, riser, kick roll, crashes, end fills",
    "DRUM FINDER: your own sample folders for every sound, SIMILAR and RANDOM SOUNDS",
    "Edit every hit, crop it, shape each sound (filter, pan, space, tune, drive), drag it out",
};
inline constexpr int numUpgradeLines = 5;
inline const char* const freeLine = "Free forever: the tech house roll, 3 presets, built-in snare, length, rates and velocity";
} // namespace ar

// DRUM FINDER (Source/Finder, a byte-identical copy of AutoDrums 2.0's module) asks ad::gate whether the finder is
// unlocked. In AutoRoll the whole finder is in the upgrade, the same as AutoDrums.
namespace ad
{
namespace gate
{
    inline bool drumFinder (bool unlocked)  { return ar::gate::drumFinder (unlocked); }
    inline int  folderLimit (bool unlocked) { return drumFinder (unlocked) ? 1 << 20 : 0; }
    inline bool similar (bool unlocked)     { return drumFinder (unlocked); }
    inline bool shuffleKit (bool)           { return false; }   // AutoDrums only (its button is hidden in AutoRoll)
    inline bool diskScan (bool unlocked)    { return drumFinder (unlocked); }
}
}
