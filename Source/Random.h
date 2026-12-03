#pragma once
// AutoRoll 1.5: RANDOM for every part, NEW ROLL and the knob dice. Pure (no JUCE, no audio): a part + the style + the
// dials as they are + a seeded generator in, the dial values to set out. The processor applies them (one UNDO step,
// locks, mute / solo, your edits); the tests drive it directly and check 30 NEW ROLLs per style against the real builds.
//
// Every range below is a style's REAL range for that control, from the measurements behind the styles:
//   - Desktop/TO CHECK/94 - AutoRoll 1.2/research.md: 137 Splice + pack builds layer by layer and 16 producer projects
//     (rates, level rise, filter, kick roll, crashes, gaps per genre);
//   - Desktop/TO CHECK/96 - AutoRoll 1.5 research: 121 real fills (fills.csv: rate, length, flams, pickups, shape) and
//     the bar-end fills of 104 drum loops (loops_barfills.csv: nearly always the last bar of 4 or 8, denser near the drop).
// Trance and bassline have no fill data in the library: their fill ranges lean on research.md (and stay sparse).
// Swing (Sam): ~50 % tech house / hard house / trance, 55-67 % UK garage / speed garage / bassline, light breaks / afro.
//
// SHIFT = gentler: floats move a third of the way to a new value; a choice stays as it is 70 % of the time.
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>

namespace roll::rnd
{
// splitmix64: tiny, fast, the same on every platform (sessions save the seed + press count)
struct Rng
{
    uint64_t s = 0;
    explicit Rng (uint64_t seed) : s (seed) {}
    uint64_t next()
    {
        uint64_t z = (s += 0x9e3779b97f4a7c15ull);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }
    double uni() { return (double) (next() >> 11) * (1.0 / 9007199254740992.0); }   // [0, 1)
    double range (double a, double b) { return a + (b - a) * uni(); }
};

inline uint64_t mix (uint64_t a, uint64_t b) { Rng r (a * 0x100000001b3ull ^ (b + 0x632be59bd9b4e019ull)); r.next(); return r.next(); }

enum Part : int { pRoll = 0, pBarFills, pEndFill, pClap, pPerc, pKick, pCrash, pRiser, pRise, pSwing, pSounds, numParts };
inline const char* const partNames[] = { "ROLL", "BAR FILLS", "END FILL", "CLAP", "PERC", "KICK", "CRASH", "RISER", "RISE", "SWING", "SOUNDS" };
inline const char* const chipNames[] = { "ROLL", "FILLS", "END FILL", "CLAP", "PERC", "KICK", "CRASH", "RISER", "RISE", "SWING", "SOUNDS" };
inline const char* const partTips[] = {
    "the snare roll: how fast it starts and ends, how it steps up (or speeds up smoothly), triplets and FEEL",
    "the little fills at the end of every 1, 2 or 4 bars: rate (1/16, 1/16T, 1/32, 1/8T, flams, pickups), length, GROWS",
    "what happens just before the drop: a gap, flams, a tom run or a reverse snare, and how long",
    "the clap: off, layered on the roll, or the roll itself (techno / hard dance)",
    "percussion: conga or toms, as the end fill, the bar fills or (afro) the roll",
    "the kick roll: off, one drop hit, a hard house build or a 1/8 > 1/16 roll (where it comes in). Never a 4/4 beat",
    "the crashes: every 2 bars, then every bar, then on every beat for the last bars, and the drop",
    "the noise riser: how big, and how long before the drop it starts",
    "the rises: pitch, filter (high-pass up or low-pass opening), space and width",
    "swing on the 1/8 and 1/16 parts, within the style's real range",
    "a kit that fits the style: built-in sounds and your DRUM FINDER folders, from one pack where it can, level-matched",
};

// Weights for a choice (index = the parameter's choice index). Zero = never.
using W = std::array<float, 8>;

struct StyleRange
{
    // ROLL
    W start {}, end {};                         // startRate (1/2 1/4 1/8 1/16), endRate (1/8 1/16 1/32 1/64)
    float smoothP = 0.0f;
    float curve[2] {}, vel[2] {};
    W feel {}, trip {};                         // ramp accents wave / off end all
    // SWING (%)
    float swing[2] { 50.0f, 50.0f };
    // RISE
    float pitch[2] {}, filter[2] {}, lpP = 0.0f, space[2] {}, width[2] {};
    // RISER
    float riser[2] {}; W riserLen { 1 };        // whole, 4, 2, 1 bars
    // CLAP: off, layered on the roll, the roll on the clap
    W clap {};
    // PERC: off, tom-run end fill, bar fills on perc, the roll on perc. percSound: low tom, mid tom, hollow tom, conga
    W perc {}, percSound { 0.25f, 0.35f, 0.25f, 0.15f };
    // KICK: off, drop hit, build, roll, roll + hit; kick roll bars (1 2 4); its 1/16 part (2 beats, 1 beat, 1 bar)
    W kick {}, kickBars { 0.5f, 0.5f }, kickFast { 0.6f, 0.3f, 0.1f };
    // CRASH
    float crashP = 0.9f; W crashBuild {}, crashLead { 0.5f, 0.35f, 0.15f };
    // END FILL: none flam toms reverse gap; length 1/2 beat, 1 beat, 2 beats, 1 bar
    W fill {}, fillLen {};
    // BAR FILLS: off / every 4 / 2 / 1 bars; length 1/2, 1, 2 beats; rate 1/16 1/16T 1/32 1/8T flams pickup; voice roll perc clap
    W every {}, bfLen {}, bfRate {}, bfVoice { 1.0f, 0.0f, 0.0f };
    float growP = 0.5f;
    // SOUNDS: built-in weights per slot (snare, clap, crash, kick, fill)
    W snd[5] {};
    // QUALITY CHECK: the level rise of a real build of this style (dB, first bar to last bar of the roll)
    float rise[2] { 3.0f, 18.0f };
};

inline const std::array<StyleRange, 14>& styleRanges()
{
    static const auto t = []
    {
        std::array<StyleRange, 14> a {};
        const W crashSnd { 0.4f, 0.3f, 0.3f }, kickSnd { 0.45f, 0.25f, 0.3f }, percSnd { 0.25f, 0.35f, 0.25f, 0.15f };
        for (auto& r : a) { r.snd[2] = crashSnd; r.snd[3] = kickSnd; r.snd[4] = percSnd; }
        {   // 0 TECH HOUSE: 1/8 > 1/16 > 1/32 steps, kick roll, 1/4 crashes, low-pass opening, ~+6.7 dB, flams in 30 of 38 fills
            auto& r = a[0];
            r.start = { 0, 0.15f, 0.6f, 0.25f }; r.end = { 0, 0.3f, 0.7f, 0 }; r.smoothP = 0.05f;
            r.curve[0] = 0.3f; r.curve[1] = 0.6f; r.vel[0] = -15; r.vel[1] = -9;
            r.feel = { 0, 0.8f, 0.2f }; r.trip = { 0.85f, 0.15f, 0 };
            r.swing[0] = 50; r.swing[1] = 52;
            r.pitch[0] = 0; r.pitch[1] = 2; r.filter[0] = 0.4f; r.filter[1] = 0.7f; r.lpP = 0.7f;
            r.space[0] = 0.2f; r.space[1] = 0.45f; r.width[0] = 0.25f; r.width[1] = 0.45f;
            r.riser[0] = 0; r.riser[1] = 0.35f; r.riserLen = { 0.6f, 0.25f, 0.15f, 0 };
            r.clap = { 0.65f, 0.35f, 0 }; r.perc = { 0.75f, 0.05f, 0.2f, 0 }; r.percSound = { 0.2f, 0.3f, 0.2f, 0.3f };
            r.kick = { 0.1f, 0, 0, 0.7f, 0.2f }; r.kickBars = { 0.35f, 0.65f, 0 }; r.kickFast = { 0.6f, 0.25f, 0.15f };
            r.crashP = 0.95f; r.crashBuild = { 0.15f, 0.3f, 0.55f }; r.crashLead = { 0.5f, 0.35f, 0.15f };
            r.fill = { 0.65f, 0.15f, 0.05f, 0.05f, 0.1f }; r.fillLen = { 0.4f, 0.5f, 0.1f, 0 };
            r.every = { 0.35f, 0.35f, 0.25f, 0.05f }; r.bfLen = { 0.15f, 0.5f, 0.35f }; r.bfRate = { 0.5f, 0.18f, 0.07f, 0, 0.25f, 0 };
            r.bfVoice = { 0.85f, 0.1f, 0.05f }; r.growP = 0.55f;
            r.snd[0] = { 0.25f, 0, 0.25f, 0, 0.3f, 0, 0.1f, 0.1f }; r.snd[1] = { 0.4f, 0.3f, 0.3f, 0 };
            r.rise[0] = 3; r.rise[1] = 16;
        }
        {   // 1 HOUSE: 1/8 to 1/16, snare + clap, flam into the drop
            auto& r = a[1];
            r.start = { 0, 0.3f, 0.6f, 0.1f }; r.end = { 0, 0.4f, 0.6f, 0 }; r.smoothP = 0.1f;
            r.curve[0] = 0.3f; r.curve[1] = 0.55f; r.vel[0] = -14; r.vel[1] = -9;
            r.feel = { 0, 0.85f, 0.15f }; r.trip = { 0.9f, 0.1f, 0 };
            r.swing[0] = 50; r.swing[1] = 54;
            r.pitch[0] = 0; r.pitch[1] = 3; r.filter[0] = 0.2f; r.filter[1] = 0.45f; r.lpP = 0.25f;
            r.space[0] = 0.4f; r.space[1] = 0.65f; r.width[0] = 0.2f; r.width[1] = 0.35f;
            r.riser[0] = 0; r.riser[1] = 0.25f; r.riserLen = { 0.7f, 0.3f, 0, 0 };
            r.clap = { 0.25f, 0.75f, 0 }; r.perc = { 0.7f, 0.1f, 0.2f, 0 };
            r.kick = { 0.45f, 0.25f, 0, 0.2f, 0.1f }; r.kickBars = { 0.5f, 0.5f, 0 }; r.kickFast = { 0.6f, 0.4f, 0 };
            r.crashP = 0.9f; r.crashBuild = { 0.5f, 0.4f, 0.1f }; r.crashLead = { 0.6f, 0.3f, 0.1f };
            r.fill = { 0.3f, 0.5f, 0.05f, 0.1f, 0.05f }; r.fillLen = { 0.3f, 0.6f, 0.1f, 0 };
            r.every = { 0.4f, 0.3f, 0.3f, 0 }; r.bfLen = { 0.1f, 0.4f, 0.5f }; r.bfRate = { 0.7f, 0.1f, 0.05f, 0.1f, 0.05f, 0 };
            r.bfVoice = { 0.8f, 0.1f, 0.1f }; r.growP = 0.5f;
            r.snd[0] = { 0.2f, 0.2f, 0.5f, 0, 0.1f }; r.snd[1] = { 0.5f, 0.2f, 0.3f, 0 };
            r.rise[0] = 3; r.rise[1] = 16;
        }
        {   // 2 UK GARAGE: shuffled 1/8 to 1/16, triplets (40 % of garage fills), flams, reverse snare
            auto& r = a[2];
            r.start = { 0, 0.2f, 0.7f, 0.1f }; r.end = { 0, 0.7f, 0.3f, 0 };
            r.curve[0] = 0.4f; r.curve[1] = 0.6f; r.vel[0] = -14; r.vel[1] = -10;   // 2-4 bar rolls: +8 dB (research.md)
            r.feel = { 0, 0.85f, 0.15f }; r.trip = { 0.55f, 0.4f, 0.05f };
            r.swing[0] = 55; r.swing[1] = 67;
            r.pitch[0] = 0; r.pitch[1] = 2; r.filter[0] = 0.15f; r.filter[1] = 0.35f; r.lpP = 0.3f;
            r.space[0] = 0.25f; r.space[1] = 0.45f; r.width[0] = 0.25f; r.width[1] = 0.4f;
            r.riser[0] = 0; r.riser[1] = 0.2f; r.riserLen = { 0.6f, 0.4f, 0, 0 };
            r.clap = { 0.35f, 0.65f, 0 }; r.perc = { 0.75f, 0.05f, 0.2f, 0 };
            r.kick = { 0.6f, 0.3f, 0, 0.1f, 0 }; r.kickBars = { 1, 0, 0 }; r.kickFast = { 0.5f, 0.5f, 0 };
            r.crashP = 0.85f; r.crashBuild = { 0.6f, 0.4f, 0 }; r.crashLead = { 0.7f, 0.2f, 0.1f };
            r.fill = { 0.1f, 0.3f, 0.05f, 0.4f, 0.15f }; r.fillLen = { 0.2f, 0.6f, 0.2f, 0 };
            r.every = { 0.4f, 0.1f, 0.3f, 0.2f }; r.bfLen = { 0.2f, 0.6f, 0.2f }; r.bfRate = { 0.3f, 0.15f, 0, 0.3f, 0.2f, 0.05f };
            r.bfVoice = { 0.85f, 0.1f, 0.05f }; r.growP = 0.4f;
            r.snd[0] = { 0.6f, 0.2f, 0.1f, 0, 0.1f }; r.snd[1] = { 0.3f, 0.4f, 0.3f, 0 };
            r.rise[0] = 3; r.rise[1] = 16;
        }
        {   // 3 TRANCE: 8-16 bars, smooth to 1/32, high-pass + pitch, riser, quiet last beats (no fill data: research.md)
            auto& r = a[3];
            r.start = { 0, 0.3f, 0.6f, 0.1f }; r.end = { 0, 0.25f, 0.75f, 0 }; r.smoothP = 0.7f;
            r.curve[0] = 0.5f; r.curve[1] = 0.75f; r.vel[0] = -18; r.vel[1] = -12;
            r.feel = { 0, 0.9f, 0.1f }; r.trip = { 1, 0, 0 };
            r.swing[0] = 50; r.swing[1] = 50;
            r.pitch[0] = 5; r.pitch[1] = 12; r.filter[0] = 0.6f; r.filter[1] = 0.9f; r.lpP = 0.1f;
            r.space[0] = 0.5f; r.space[1] = 0.75f; r.width[0] = 0.5f; r.width[1] = 0.7f;
            r.riser[0] = 0.4f; r.riser[1] = 0.75f; r.riserLen = { 0.6f, 0.3f, 0.1f, 0 };
            r.clap = { 0.8f, 0.2f, 0 }; r.perc = { 0.9f, 0.05f, 0.05f, 0 };
            r.kick = { 0.85f, 0.15f, 0, 0, 0 };
            r.crashP = 0.95f; r.crashBuild = { 0.7f, 0.3f, 0 }; r.crashLead = { 0.6f, 0.2f, 0.2f };
            r.fill = { 0.2f, 0, 0, 0.1f, 0.7f }; r.fillLen = { 0.1f, 0.4f, 0.5f, 0 };
            r.every = { 0.6f, 0.4f, 0, 0 }; r.bfLen = { 0, 0.6f, 0.4f }; r.bfRate = { 0.8f, 0, 0.2f, 0, 0, 0 }; r.growP = 0.6f;
            r.snd[0] = { 0, 0.5f, 0.2f, 0.1f, 0.2f }; r.snd[1] = { 0.3f, 0, 0.7f, 0 };
            r.rise[0] = 3; r.rise[1] = 20;
        }
        {   // 4 HARD HOUSE: one speed (1/16), +10-19 dB, wave feel, low-pass opening, kick build, crashes 2 bars > bar > 1/4
            auto& r = a[4];
            r.start = { 0, 0, 0.15f, 0.85f }; r.end = { 0, 0.75f, 0.25f, 0 };
            r.curve[0] = 0.4f; r.curve[1] = 0.6f; r.vel[0] = -19; r.vel[1] = -12;
            r.feel = { 0, 0.4f, 0.6f }; r.trip = { 1, 0, 0 };
            r.swing[0] = 50; r.swing[1] = 50;
            r.pitch[0] = 0; r.pitch[1] = 3; r.filter[0] = 0.7f; r.filter[1] = 0.9f; r.lpP = 0.85f;
            r.space[0] = 0.2f; r.space[1] = 0.4f; r.width[0] = 0.3f; r.width[1] = 0.5f;
            r.riser[0] = 0.1f; r.riser[1] = 0.3f;
            r.clap = { 0.75f, 0.25f, 0 }; r.perc = { 0.85f, 0.05f, 0.1f, 0 };
            r.kick = { 0.55f, 0.05f, 0.4f, 0, 0 };
            r.crashP = 0.9f; r.crashBuild = { 0.3f, 0.7f, 0 }; r.crashLead = { 0.3f, 0.6f, 0.1f };
            r.fill = { 0.85f, 0.1f, 0, 0, 0.05f }; r.fillLen = { 0.3f, 0.6f, 0.1f, 0 };
            r.every = { 0.35f, 0.35f, 0.3f, 0 }; r.bfLen = { 0.3f, 0.5f, 0.2f }; r.bfRate = { 0.25f, 0, 0.2f, 0, 0.55f, 0 };
            r.bfVoice = { 0.9f, 0, 0.1f }; r.growP = 0.6f;
            r.snd[0] = { 0, 0.3f, 0, 0.6f, 0.1f }; r.snd[1] = { 0, 0, 0.3f, 0.7f };
            r.rise[0] = 6; r.rise[1] = 22;
        }
        {   // 5 SPEED GARAGE: shuffled 1/8 to 1/16(T), low-pass opening, 1/8 kick roll for the last 1-2 bars
            auto& r = a[5];
            r.start = { 0, 0.15f, 0.75f, 0.1f }; r.end = { 0, 0.8f, 0.2f, 0 };
            r.curve[0] = 0.25f; r.curve[1] = 0.5f; r.vel[0] = -14; r.vel[1] = -10;
            r.feel = { 0, 0.85f, 0.15f }; r.trip = { 0.4f, 0.6f, 0 };
            r.swing[0] = 58; r.swing[1] = 66;
            r.pitch[0] = 0; r.pitch[1] = 3; r.filter[0] = 0.5f; r.filter[1] = 0.75f; r.lpP = 0.85f;
            r.space[0] = 0.2f; r.space[1] = 0.4f; r.width[0] = 0.25f; r.width[1] = 0.4f;
            r.riser[0] = 0.4f; r.riser[1] = 0.7f; r.riserLen = { 0.6f, 0.3f, 0.1f, 0 };
            r.clap = { 0.7f, 0.3f, 0 }; r.perc = { 0.8f, 0.05f, 0.15f, 0 };
            r.kick = { 0.15f, 0.05f, 0, 0.7f, 0.1f }; r.kickBars = { 0.75f, 0.25f, 0 }; r.kickFast = { 0.5f, 0.3f, 0.2f };
            r.crashP = 0.9f; r.crashBuild = { 0.2f, 0.7f, 0.1f }; r.crashLead = { 0.5f, 0.3f, 0.2f };
            r.fill = { 0.7f, 0.15f, 0, 0.1f, 0.05f }; r.fillLen = { 0.3f, 0.6f, 0.1f, 0 };
            r.every = { 0.3f, 0.2f, 0.4f, 0.1f }; r.bfLen = { 0.2f, 0.5f, 0.3f }; r.bfRate = { 0.3f, 0.15f, 0, 0.25f, 0.3f, 0 }; r.growP = 0.5f;
            r.snd[0] = { 0.3f, 0.1f, 0, 0.3f, 0.3f }; r.snd[1] = { 0.3f, 0.4f, 0.3f, 0 };
            r.rise[0] = 3; r.rise[1] = 16;
        }
        {   // 6 BASSLINE: swung 1/8 to 1/32, snare + snappy clap, half-beat gap
            auto& r = a[6];
            r.start = { 0, 0.2f, 0.7f, 0.1f }; r.end = { 0, 0.4f, 0.6f, 0 };
            r.curve[0] = 0.4f; r.curve[1] = 0.6f; r.vel[0] = -12; r.vel[1] = -8;
            r.feel = { 0, 0.9f, 0.1f }; r.trip = { 0.8f, 0.2f, 0 };
            r.swing[0] = 55; r.swing[1] = 62;
            r.pitch[0] = 3; r.pitch[1] = 7; r.filter[0] = 0.3f; r.filter[1] = 0.55f; r.lpP = 0.2f;
            r.space[0] = 0.15f; r.space[1] = 0.3f; r.width[0] = 0.2f; r.width[1] = 0.4f;
            r.riser[0] = 0.15f; r.riser[1] = 0.35f;
            r.clap = { 0.3f, 0.7f, 0 }; r.perc = { 0.8f, 0.05f, 0.15f, 0 };
            r.kick = { 0.6f, 0.2f, 0, 0.2f, 0 }; r.kickBars = { 1, 0, 0 };
            r.crashP = 0.9f; r.crashBuild = { 0.6f, 0.3f, 0.1f };
            r.fill = { 0.2f, 0.2f, 0, 0.1f, 0.5f }; r.fillLen = { 0.6f, 0.4f, 0, 0 };
            r.every = { 0.5f, 0.3f, 0.2f, 0 }; r.bfLen = { 0.3f, 0.6f, 0.1f }; r.bfRate = { 0.5f, 0.1f, 0.05f, 0.05f, 0.3f, 0 }; r.growP = 0.4f;
            r.snd[0] = { 0.3f, 0.3f, 0, 0.2f, 0.2f }; r.snd[1] = { 0, 0.8f, 0.2f, 0 };
            r.rise[0] = 3; r.rise[1] = 16;
        }
        {   // 7 HARD DANCE: the roll on a hard clap, steady 1/16, volume ramp, +7-12 st, kick roll the last bar, flams (20 of 22)
            auto& r = a[7];
            r.start = { 0, 0, 0.1f, 0.9f }; r.end = { 0, 0.7f, 0.3f, 0 };
            r.curve[0] = 0.6f; r.curve[1] = 0.9f; r.vel[0] = -16; r.vel[1] = -10;
            r.feel = { 0.5f, 0.4f, 0.1f }; r.trip = { 1, 0, 0 };
            r.swing[0] = 50; r.swing[1] = 50;
            r.pitch[0] = 7; r.pitch[1] = 12; r.filter[0] = 0.4f; r.filter[1] = 0.65f; r.lpP = 0.1f;
            r.space[0] = 0.35f; r.space[1] = 0.55f; r.width[0] = 0.4f; r.width[1] = 0.6f;
            r.riser[0] = 0.3f; r.riser[1] = 0.6f;
            r.clap = { 0, 0, 1 }; r.perc = { 0.9f, 0.05f, 0.05f, 0 };
            r.kick = { 0.1f, 0, 0.1f, 0.7f, 0.1f }; r.kickBars = { 0.8f, 0.2f, 0 };
            r.crashP = 0.9f; r.crashBuild = { 0.2f, 0.7f, 0.1f };
            r.fill = { 0.75f, 0.1f, 0, 0, 0.15f }; r.fillLen = { 0.3f, 0.6f, 0.1f, 0 };
            r.every = { 0.3f, 0.4f, 0.3f, 0 }; r.bfLen = { 0.3f, 0.5f, 0.2f }; r.bfRate = { 0.2f, 0.05f, 0.35f, 0, 0.4f, 0 }; r.growP = 0.6f;
            r.snd[0] = { 0, 0.3f, 0, 0.7f }; r.snd[1] = { 0, 0, 0.2f, 0.8f };
            r.rise[0] = 3; r.rise[1] = 18;
        }
        {   // 8 TECHNO: steady 1/16 (claps), 1/32 late, big reverb + filter, pitch +5-12 in 3 of 5, no crash, gap
            auto& r = a[8];
            r.start = { 0, 0.05f, 0.2f, 0.75f }; r.end = { 0, 0.6f, 0.4f, 0 };
            r.curve[0] = 0.4f; r.curve[1] = 0.6f; r.vel[0] = -22; r.vel[1] = -14;
            r.feel = { 0.1f, 0.8f, 0.1f }; r.trip = { 1, 0, 0 };
            r.swing[0] = 50; r.swing[1] = 51;
            r.pitch[0] = 0; r.pitch[1] = 12; r.filter[0] = 0.5f; r.filter[1] = 0.8f; r.lpP = 0.2f;
            r.space[0] = 0.6f; r.space[1] = 0.9f; r.width[0] = 0.4f; r.width[1] = 0.6f;
            r.riser[0] = 0.3f; r.riser[1] = 0.6f;
            r.clap = { 0.3f, 0, 0.7f }; r.perc = { 0.85f, 0.05f, 0.1f, 0 };
            r.kick = { 0.9f, 0.1f, 0, 0, 0 };
            r.crashP = 0.15f; r.crashBuild = { 1, 0, 0 };
            r.fill = { 0.4f, 0, 0, 0, 0.6f }; r.fillLen = { 0.2f, 0.6f, 0.2f, 0 };
            r.every = { 0.6f, 0.4f, 0, 0 }; r.bfLen = { 0.4f, 0.4f, 0.2f }; r.bfRate = { 0.3f, 0, 0.5f, 0, 0.2f, 0 }; r.growP = 0.5f;
            r.snd[0] = { 0, 0.2f, 0, 0.2f, 0.3f, 0, 0, 0.3f }; r.snd[1] = { 0.2f, 0.2f, 0.4f, 0.2f };
            r.rise[0] = 3; r.rise[1] = 22;
        }
        {   // 9 JUNGLE / DNB: break snare 1/8 to 1/32, short 1-beat pickups (6 of 10 fills), tom fill
            auto& r = a[9];
            r.start = { 0, 0.1f, 0.8f, 0.1f }; r.end = { 0, 0.3f, 0.7f, 0 };
            r.curve[0] = 0.3f; r.curve[1] = 0.5f; r.vel[0] = -14; r.vel[1] = -9;    // short rolls need a steeper ramp to rise
            r.feel = { 0, 0.9f, 0.1f }; r.trip = { 0.8f, 0.2f, 0 };
            r.swing[0] = 50; r.swing[1] = 52;
            r.pitch[0] = 3; r.pitch[1] = 8; r.filter[0] = 0.1f; r.filter[1] = 0.3f; r.lpP = 0.2f;
            r.space[0] = 0.15f; r.space[1] = 0.35f; r.width[0] = 0.25f; r.width[1] = 0.4f;
            r.riser[0] = 0.1f; r.riser[1] = 0.35f;
            r.clap = { 0.85f, 0.15f, 0 }; r.perc = { 0.4f, 0.4f, 0.2f, 0 };
            r.kick = { 0.8f, 0.2f, 0, 0, 0 };
            r.crashP = 0.9f; r.crashBuild = { 0.8f, 0.2f, 0 };
            r.fill = { 0.3f, 0.1f, 0.5f, 0, 0.1f }; r.fillLen = { 0.2f, 0.7f, 0.1f, 0 };
            r.every = { 0.25f, 0.15f, 0.35f, 0.25f }; r.bfLen = { 0.3f, 0.7f, 0 }; r.bfRate = { 0.1f, 0.2f, 0, 0.1f, 0.1f, 0.5f };
            r.bfVoice = { 0.7f, 0.3f, 0 }; r.growP = 0.3f;
            r.snd[0] = { 0, 0.1f, 0, 0, 0, 0.8f, 0, 0.1f }; r.snd[1] = { 0.4f, 0.4f, 0.2f, 0 };
            r.rise[0] = 2; r.rise[1] = 14;
        }
        {   // 10 BREAKS: crunchy snare, 1/8 into 1/16 triplets, half-beat gap
            auto& r = a[10];
            r.start = { 0, 0.15f, 0.75f, 0.1f }; r.end = { 0, 0.7f, 0.3f, 0 };
            r.curve[0] = 0.35f; r.curve[1] = 0.55f; r.vel[0] = -13; r.vel[1] = -9;
            r.feel = { 0, 0.9f, 0.1f }; r.trip = { 0.4f, 0.6f, 0 };
            r.swing[0] = 50; r.swing[1] = 56;
            r.pitch[0] = 2; r.pitch[1] = 6; r.filter[0] = 0.25f; r.filter[1] = 0.45f; r.lpP = 0.2f;
            r.space[0] = 0.25f; r.space[1] = 0.4f; r.width[0] = 0.3f; r.width[1] = 0.5f;
            r.riser[0] = 0.2f; r.riser[1] = 0.45f;
            r.clap = { 0.8f, 0.2f, 0 }; r.perc = { 0.6f, 0.2f, 0.2f, 0 };
            r.kick = { 0.85f, 0.15f, 0, 0, 0 };
            r.crashP = 0.9f; r.crashBuild = { 0.8f, 0.2f, 0 };
            r.fill = { 0.2f, 0.1f, 0.15f, 0, 0.55f }; r.fillLen = { 0.7f, 0.3f, 0, 0 };
            r.every = { 0.3f, 0.1f, 0.4f, 0.2f }; r.bfLen = { 0.3f, 0.6f, 0.1f }; r.bfRate = { 0.2f, 0.3f, 0, 0.15f, 0.1f, 0.25f };
            r.bfVoice = { 0.8f, 0.2f, 0 }; r.growP = 0.4f;
            r.snd[0] = { 0, 0, 0, 0, 0, 0.3f, 0, 0.7f }; r.snd[1] = { 0.3f, 0.4f, 0.3f, 0 };
            r.rise[0] = 3; r.rise[1] = 14;
        }
        {   // 11 AFRO HOUSE: conga roll 1/8 to 1/16, a long level rise (+16 dB), light swing, 1/8T fills
            auto& r = a[11];
            r.start = { 0, 0.2f, 0.75f, 0.05f }; r.end = { 0, 0.85f, 0.15f, 0 };
            r.curve[0] = 0.4f; r.curve[1] = 0.6f; r.vel[0] = -20; r.vel[1] = -15;
            r.feel = { 0, 0.9f, 0.1f }; r.trip = { 0.7f, 0.3f, 0 };
            r.swing[0] = 52; r.swing[1] = 58;
            r.pitch[0] = 0; r.pitch[1] = 2; r.filter[0] = 0.1f; r.filter[1] = 0.25f; r.lpP = 0.2f;
            r.space[0] = 0.3f; r.space[1] = 0.5f; r.width[0] = 0.5f; r.width[1] = 0.7f;
            r.riser[0] = 0.05f; r.riser[1] = 0.25f;
            r.clap = { 0.9f, 0.1f, 0 }; r.perc = { 0.05f, 0.05f, 0.05f, 0.85f }; r.percSound = { 0.1f, 0.1f, 0.1f, 0.7f };
            r.kick = { 0.85f, 0.15f, 0, 0, 0 };
            r.crashP = 0.2f; r.crashBuild = { 1, 0, 0 };
            r.fill = { 0.2f, 0, 0.7f, 0, 0.1f }; r.fillLen = { 0, 0.3f, 0.7f, 0 };
            r.every = { 0.4f, 0.1f, 0.45f, 0.05f }; r.bfLen = { 0, 0.4f, 0.6f }; r.bfRate = { 0.2f, 0.2f, 0, 0.6f, 0, 0 };
            r.bfVoice = { 0.7f, 0.3f, 0 }; r.growP = 0.4f;
            r.snd[0] = { 0.3f, 0, 0.4f, 0, 0.3f }; r.snd[1] = { 0.4f, 0.3f, 0.3f, 0 }; r.snd[4] = { 0.1f, 0.1f, 0.1f, 0.7f };
            r.rise[0] = 6; r.rise[1] = 22;
        }
        {   // 12 DEEP / MINIMAL: rim at 1/16, 1/32 late, low-pass opening, small level rise
            auto& r = a[12];
            r.start = { 0, 0.05f, 0.25f, 0.7f }; r.end = { 0, 0.4f, 0.6f, 0 };
            r.curve[0] = 0.6f; r.curve[1] = 0.85f; r.vel[0] = -16; r.vel[1] = -10;
            r.feel = { 0, 0.8f, 0.2f }; r.trip = { 0.85f, 0.15f, 0 };
            r.swing[0] = 50; r.swing[1] = 52;
            r.pitch[0] = 0; r.pitch[1] = 1; r.filter[0] = 0.6f; r.filter[1] = 0.85f; r.lpP = 0.9f;
            r.space[0] = 0.5f; r.space[1] = 0.7f; r.width[0] = 0.3f; r.width[1] = 0.5f;
            r.riser[0] = 0; r.riser[1] = 0.15f;
            r.clap = { 0.7f, 0.3f, 0 }; r.perc = { 0.75f, 0.05f, 0.2f, 0 };
            r.kick = { 0.85f, 0.1f, 0, 0.05f, 0 };
            r.crashP = 0.15f; r.crashBuild = { 1, 0, 0 };
            r.fill = { 0.4f, 0.2f, 0, 0, 0.4f }; r.fillLen = { 0.6f, 0.4f, 0, 0 };
            r.every = { 0.35f, 0.3f, 0.35f, 0 }; r.bfLen = { 0.2f, 0.5f, 0.3f }; r.bfRate = { 0.45f, 0.3f, 0, 0, 0.25f, 0 }; r.growP = 0.4f;
            r.snd[0] = { 0, 0, 0, 0, 0.2f, 0, 0.7f, 0.1f }; r.snd[1] = { 0.4f, 0.3f, 0.3f, 0 };
            r.rise[0] = 1; r.rise[1] = 16;
        }
        {   // 13 BIG ROOM: 8 bars 1/4 to 1/32-1/64, kick roll 1/8 > 1/16, +7-12 st, huge riser, 1-beat gap
            auto& r = a[13];
            r.start = { 0.1f, 0.6f, 0.3f, 0 }; r.end = { 0, 0, 0.5f, 0.5f };
            r.curve[0] = 0.3f; r.curve[1] = 0.5f; r.vel[0] = -18; r.vel[1] = -13;
            r.feel = { 0, 0.9f, 0.1f }; r.trip = { 1, 0, 0 };
            r.swing[0] = 50; r.swing[1] = 50;
            r.pitch[0] = 7; r.pitch[1] = 12; r.filter[0] = 0.5f; r.filter[1] = 0.7f; r.lpP = 0.1f;
            r.space[0] = 0.4f; r.space[1] = 0.6f; r.width[0] = 0.5f; r.width[1] = 0.7f;
            r.riser[0] = 0.6f; r.riser[1] = 0.9f; r.riserLen = { 0.7f, 0.3f, 0, 0 };
            r.clap = { 0.4f, 0.6f, 0 }; r.perc = { 0.9f, 0.05f, 0.05f, 0 };
            r.kick = { 0.1f, 0, 0, 0.6f, 0.3f }; r.kickBars = { 0.3f, 0.7f, 0 }; r.kickFast = { 0.7f, 0.2f, 0.1f };
            r.crashP = 0.95f; r.crashBuild = { 0.1f, 0.3f, 0.6f }; r.crashLead = { 0.6f, 0.3f, 0.1f };
            r.fill = { 0.3f, 0, 0, 0, 0.7f }; r.fillLen = { 0.2f, 0.8f, 0, 0 };
            r.every = { 0.7f, 0.3f, 0, 0 }; r.bfLen = { 0, 0.6f, 0.4f }; r.bfRate = { 0.8f, 0, 0.2f, 0, 0, 0 }; r.growP = 0.5f;
            r.snd[0] = { 0, 0.6f, 0, 0.3f, 0.1f }; r.snd[1] = { 0.3f, 0, 0.5f, 0.2f };
            r.rise[0] = 4; r.rise[1] = 20;
        }
        return a;
    }();
    return t;
}

// ── Dial values out ─────────────────────────────────────────────────────────
struct Dial { std::string id; float v; };
using Dials = std::vector<Dial>;

struct Ctx
{
    int style = 0;
    int lengthBars = 8;
    double cropBars = 8.0;                       // the crop's length (the whole roll if not cropped)
    std::function<float (const char*)> get;      // a dial's current (plain) value
};

inline int pick (const W& w, int n, Rng& r, bool gentle = false, int cur = -1)
{
    if (gentle && cur >= 0 && cur < n && w[(size_t) cur] > 0.0f && r.uni() < 0.7) { r.next(); return cur; }
    float sum = 0.0f; for (int i = 0; i < n; ++i) sum += std::max (0.0f, w[(size_t) i]);
    const double u = r.uni() * sum;
    if (sum <= 0.0f) return std::max (0, cur);
    double acc = 0.0;
    for (int i = 0; i < n; ++i) { acc += std::max (0.0f, w[(size_t) i]); if (u < acc) return i; }
    return n - 1;
}

inline float rangeF (const float* lohi, Rng& r, bool gentle, float cur, float step)
{
    const float lo = lohi[0], hi = lohi[1];
    double v = r.range (lo, hi);
    if (gentle) v = std::clamp ((double) cur, (double) lo, (double) hi) + (v - std::clamp ((double) cur, (double) lo, (double) hi)) * 0.35;
    if (step > 0.0f) v = std::round (v / step) * step;
    return (float) std::clamp (v, (double) std::min (lo, hi), (double) std::max (lo, hi));
}

inline bool coin (double p, Rng& r) { return r.uni() < p; }
inline int bfClapIndex() { return 2; }   // BAR FILLS voice: the clap

// One part. Writes the dials it owns (dial ids as in PluginProcessor's parameter layout, plain values).
inline void generate (int part, const Ctx& c, Rng& r, bool gentle, Dials& out)
{
    const auto& R = styleRanges()[(size_t) std::clamp (c.style, 0, 13)];
    auto cur = [&c] (const char* id) { return c.get ? c.get (id) : 0.0f; };
    auto ci = [&] (const char* id) { return (int) std::lround (cur (id)); };
    auto set = [&out] (const char* id, float v) { out.push_back ({ id, v }); };
    switch (part)
    {
        case pRoll:
        {
            static constexpr int startDiv[] = { 2, 4, 8, 16 }, endDiv[] = { 8, 16, 32, 64 };
            const int st = pick (R.start, 4, r, gentle, ci ("startRate"));
            int en = pick (R.end, 4, r, gentle, ci ("endRate"));
            while (en < 3 && endDiv[en] < startDiv[st]) ++en;          // it never slows down
            const bool smooth = gentle && r.uni() < 0.7 ? ci ("curveType") == 1 && R.smoothP > 0.0f : coin (R.smoothP, r);
            set ("startRate", (float) st); set ("endRate", (float) en); set ("curveType", smooth ? 1.0f : 0.0f);
            set ("curve", rangeF (R.curve, r, gentle, cur ("curve") / 100.0f, 0.01f) * 100.0f);
            set ("velocity", rangeF (R.vel, r, gentle, cur ("velocity"), 0.5f));
            int feel = pick (R.feel, 3, r, gentle, ci ("velShape"));
            // SMOOTH hits fall off the beat grid, so ACCENTS would come out flat: real smooth builds (trance) alternate
            // loud / soft hits around the rise, which is the WAVE feel (quality check: accent spread)
            if (smooth && feel == 1) feel = 2;
            set ("velShape", (float) feel);
            set ("triplet", (float) pick (R.trip, 3, r, gentle, ci ("triplet")));
            break;
        }
        case pBarFills:
        {
            const int ev = pick (R.every, 4, r, gentle, ci ("barFills"));
            set ("barFills", (float) ev);
            if (ev == 0) break;
            set ("barFillLen", (float) pick (R.bfLen, 3, r, gentle, ci ("barFillLen")));
            set ("barFillRate", (float) pick (R.bfRate, 6, r, gentle, ci ("barFillRate")));
            int v = pick (R.bfVoice, 3, r, gentle, ci ("barFillVoice"));
            if (v == bfClapIndex() && ci ("voice") == 1) v = 0;            // the roll is already on the clap
            set ("barFillVoice", (float) v);
            set ("barFillGrow", (gentle && r.uni() < 0.7 ? cur ("barFillGrow") > 0.5f : coin (R.growP, r)) ? 1.0f : 0.0f);
            break;
        }
        case pEndFill:
        {
            set ("fill", (float) pick (R.fill, 5, r, gentle, ci ("fill")));
            set ("fillLength", (float) pick (R.fillLen, 4, r, gentle, ci ("fillLength")));
            break;
        }
        case pClap:
        {
            const int curRole = ci ("voice") == 1 ? 2 : cur ("clap") > 0.5f ? 1 : 0;
            const int role = pick (R.clap, 3, r, gentle, curRole);
            set ("clap", role == 1 ? 1.0f : 0.0f);
            if (role == 2) set ("voice", 1.0f);
            else if (ci ("voice") == 1) set ("voice", 0.0f);
            break;
        }
        case pPerc:
        {
            const int curRole = ci ("voice") == 2 ? 3 : ci ("barFillVoice") == 1 && ci ("barFills") > 0 ? 2 : ci ("fill") == 2 ? 1 : 0;
            const int role = pick (R.perc, 4, r, gentle, curRole);
            if (role == 3) set ("voice", 2.0f);
            else if (ci ("voice") == 2) set ("voice", 0.0f);
            if (role == 1) { set ("fill", 2.0f); if (ci ("fillLength") < 1) set ("fillLength", 1.0f); }
            if (role == 2)
            {
                set ("barFillVoice", 1.0f);
                if (ci ("barFills") == 0) { set ("barFills", (float) (1 + (int) (r.uni() * 2.0))); set ("barFillLen", 1.0f); set ("barFillRate", 0.0f); }
            }
            else if (ci ("barFillVoice") == 1) set ("barFillVoice", 0.0f);
            set ("percSound", (float) pick (R.percSound, 4, r, gentle, -1));   // the processor maps it to a sound
            break;
        }
        case pKick:
        {
            int k = pick (R.kick, 5, r, gentle, ci ("kick"));
            set ("kick", (float) k);
            set ("kickRoll", 0.0f);
            if (k == 3 || k == 4)
            {
                int kb = pick (R.kickBars, 3, r, gentle, ci ("kickRollBars"));
                static constexpr int bars[] = { 1, 2, 4 };
                while (kb > 0 && bars[kb] > c.cropBars + 1.0e-6) --kb;       // inside the crop
                set ("kickRollBars", (float) kb);
                set ("kickFast", (float) pick (R.kickFast, 3, r, gentle, ci ("kickFast")));
            }
            break;
        }
        case pCrash:
        {
            const bool on = gentle && r.uni() < 0.7 ? cur ("crash") > 0.5f : coin (R.crashP, r);
            set ("crash", on ? 1.0f : 0.0f);
            int cb = on ? pick (R.crashBuild, 3, r, gentle, ci ("crashBuild")) : 0;
            if (cb > c.cropBars + 1.0e-6) cb = (int) c.cropBars;
            set ("crashBuild", (float) cb);
            if (cb > 0) set ("crashLead", (float) pick (R.crashLead, 3, r, gentle, ci ("crashLead")));
            break;
        }
        case pRiser:
        {
            set ("riser", rangeF (R.riser, r, gentle, cur ("riser") / 100.0f, 0.01f) * 100.0f);
            int rl = pick (R.riserLen, 4, r, gentle, ci ("riserLen"));
            static constexpr int bars[] = { 0, 4, 2, 1 };
            if (rl > 0 && bars[rl] >= c.lengthBars) rl = 0;
            set ("riserLen", (float) rl);
            break;
        }
        case pRise:
        {
            set ("pitch", rangeF (R.pitch, r, gentle, cur ("pitch"), 0.5f));
            set ("filter", rangeF (R.filter, r, gentle, cur ("filter") / 100.0f, 0.01f) * 100.0f);
            set ("filterMode", (gentle && r.uni() < 0.7 ? cur ("filterMode") > 0.5f : coin (R.lpP, r)) ? 1.0f : 0.0f);
            set ("space", rangeF (R.space, r, gentle, cur ("space") / 100.0f, 0.01f) * 100.0f);
            set ("width", rangeF (R.width, r, gentle, cur ("width") / 100.0f, 0.01f) * 100.0f);
            break;
        }
        case pSwing:
            set ("swing", rangeF (R.swing, r, gentle, cur ("swing"), 1.0f));
            break;
        default: break;   // SOUNDS: the processor (it needs the sound library)
    }
}

// The knob dice (OPTION-click / the hover dice): one control, within the style's real range for it. False = no range.
inline bool knob (const std::string& id, const Ctx& c, Rng& r, float& v, float defaultValue)
{
    const auto& R = styleRanges()[(size_t) std::clamp (c.style, 0, 13)];
    const float lr[2] { R.filter[0], R.filter[1] };
    if (id == "startRate") { v = (float) pick (R.start, 4, r); return true; }
    if (id == "endRate")
    {
        static constexpr int startDiv[] = { 2, 4, 8, 16 }, endDiv[] = { 8, 16, 32, 64 };
        int en = pick (R.end, 4, r);
        const int st = c.get ? (int) std::lround (c.get ("startRate")) : 0;
        while (en < 3 && endDiv[en] < startDiv[std::clamp (st, 0, 3)]) ++en;
        v = (float) en; return true;
    }
    if (id == "curve")    { v = rangeF (R.curve, r, false, 0, 0.01f) * 100.0f; return true; }
    if (id == "velocity") { v = rangeF (R.vel, r, false, 0, 0.5f); return true; }
    if (id == "swing")    { v = rangeF (R.swing, r, false, 0, 1.0f); return true; }
    if (id == "pitch")    { v = rangeF (R.pitch, r, false, 0, 0.5f); return true; }
    if (id == "filter")   { v = rangeF (lr, r, false, 0, 0.01f) * 100.0f; return true; }
    if (id == "space")    { v = rangeF (R.space, r, false, 0, 0.01f) * 100.0f; return true; }
    if (id == "width")    { v = rangeF (R.width, r, false, 0, 0.01f) * 100.0f; return true; }
    if (id == "riser")    { v = rangeF (R.riser, r, false, 0, 0.01f) * 100.0f; return true; }
    if (id == "output")   { const float o[2] { -6.0f, -2.0f }; v = rangeF (o, r, false, 0, 0.1f); return true; }
    auto ends = [&id] (const char* s) { const std::string t (s); return id.size() >= t.size() && id.compare (id.size() - t.size(), t.size(), t) == 0; };
    if (ends ("Level"))  { const float o[2] { defaultValue - 3.0f, defaultValue + 2.0f }; v = rangeF (o, r, false, 0, 0.1f); return true; }
    if (ends ("Pan"))    { const float o[2] { -35.0f, 35.0f }; v = rangeF (o, r, false, 0, 1.0f); return true; }
    if (ends ("Tune"))   { const float o[2] { -3.0f, 3.0f }; v = rangeF (o, r, false, 0, 0.5f); return true; }
    if (ends ("Drive"))  { const float o[2] { 0.0f, 40.0f }; v = rangeF (o, r, false, 0, 1.0f); return true; }
    if (ends ("Space"))  { const float o[2] { -30.0f, 50.0f }; v = rangeF (o, r, false, 0, 1.0f); return true; }
    if (ends ("Cutoff"))
    {
        // a low-pass sits high, a high-pass low (log-even)
        const std::string type = id.substr (0, id.size() - 6) + "Filter";
        const int ft = c.get ? (int) std::lround (c.get (type.c_str())) : 0;
        const double lo = ft == 2 ? 80.0 : 300.0, hi = ft == 2 ? 1500.0 : 8000.0;
        v = (float) std::round (lo * std::pow (hi / lo, r.uni())); return true;
    }
    return false;
}

} // namespace roll::rnd
