#pragma once
// AutoRoll: the roll plan. Pure maths, no audio: settings in, a sorted list of hits (in quarter notes, relative to the
// roll's first hit) and the continuous rise curves out. The engine plays it against the host's timeline; the tests
// check it directly (Test/Main.cpp, "plan").
//
// Timeline (relative quarter notes, 0 = roll start, len = LENGTH bars = the DROP):
//   [0, len)       the roll: snare repeats that speed up (or hold one speed), a velocity FEEL (ramp, accents or a
//                  wave, always rising overall), pitch / filter (high-pass up or low-pass opening) / space / width
//   [len-N, len)   1.2: the KICK ROLL (1/8, then 1/16 for the last 2 beats) and the CRASH on every quarter note
//   [len-fill,len) the END FILL replaces the roll: FLAM, TOMS, REVERSE snare or a GAP (silence)
//   len            the drop: CRASH and (DROP HIT) one kick. Nothing after it: the roll ends where your track drops.
// 1.2 (Sam, 2 Dec 2026: "you've added a 4/4 kick beat at the end, that's not needed"): AutoRoll never plays a 4/4 kick,
// before, during or after the roll. The kick only ever plays a build-up figure (ROLL, BUILD) or one DROP HIT.
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace roll
{
enum Slot : int { snare = 0, clap, crash, kick, fill, numSlots };
enum CurveType : int { steps = 0, smooth };
// KICK (1.2). The values 2-4 were 1.1's AFTER DROP / OUT + BACK / IN TILL FILL (4/4 kick patterns); a session saved
// before 1.2 has them mapped to OFF on load (PluginProcessor::setStateInformation).
//   kickBuild:   hard house: single kicks that get closer (every 2 bars, every bar, half notes, then 1/4 + 1/8)
//   kickRollEnd: tech house: a kick roll near the end, 1/8 from KICK ROLL bars before the drop, 1/16 for the last 2 beats
//   kickRollHit: the same roll, plus one kick on the drop
enum KickMode : int { kickOff = 0, kickDrop, kickBuild, kickRollEnd, kickRollHit, numKickModes };
enum VelShape : int { velRamp = 0, velAccents, velWave, numVelShapes };     // the FEEL of the hit levels
enum FilterMode : int { filterHighPass = 0, filterLowPass };                // FILTER: a low-cut sweeping up / a low-pass opening
enum Triplets : int { tripletOff = 0, tripletEnd, tripletAll };   // the last rate step only, or every step from 1/8 up
enum FillType : int { fillNone = 0, fillFlam, fillToms, fillReverse, fillGap };
// 1.5 BAR FILLS: little fills at the end of every 1 / 2 / 4 bars of the roll (counted back from the drop), measured on
// 121 real fills (TO CHECK/96: fills.csv) and the bar-end fills of 104 drum loops (loops_barfills.csv).
enum BarFillRate : int { bf16 = 0, bf16T, bf32, bf8T, bfFlams, bfPickup, numBarFillRates };
enum BarFillVoice : int { bfRollVoice = 0, bfPerc, bfClap };

inline constexpr int lengthChoices[] = { 1, 2, 4, 8, 16 };          // bars
inline constexpr int startChoices[]  = { 2, 4, 8, 16 };             // 1/2, 1/4, 1/8, 1/16 notes
inline constexpr int endChoices[]    = { 8, 16, 32, 64 };           // 1/8 ... 1/64
inline constexpr double fillBeats[]  = { 0.5, 1.0, 2.0, -1.0 };     // -1 = one bar
inline constexpr int kickRollChoices[] = { 1, 2, 4 };               // bars of kick roll before the drop
inline constexpr int crashBuildChoices[] = { 0, 1, 2 };             // bars of quarter-note crashes before the drop
inline constexpr int barFillEvery[] = { 0, 4, 2, 1 };       // BAR FILLS choice -> every N bars (0 off)
inline constexpr double barFillBeats[] = { 0.5, 1.0, 2.0 };  // BAR FILLS length
inline constexpr int riserLenBars[] = { 0, 4, 2, 1 };        // RISER length (0 = the whole roll)
inline constexpr int maxEvents = 6000;

struct Settings
{
    int lengthBars = 8;
    int curveType = steps;
    int startDiv = 4;          // hits per whole note at the start (4 = 1/4 notes)
    int endDiv = 32;           // ... and at the end
    float curve = 0.5f;        // 0..1: STEPS = how the time is shared (0 even, 1 most time slow); SMOOTH = early..late
    float velStartDb = -14.0f; // first hit level; the ramp ends at 0 dB on the drop
    float swing = 0.5f;        // 0.5 straight .. 0.75 (1/8 and 1/16 sections only)
    float pitch = 0.0f;        // semitones reached at the drop
    float filter = 0.0f;       // 0..1 high-pass sweep amount
    float space = 0.0f;        // 0..1 reverb send reached at the drop
    float width = 0.0f;        // 0..1 stereo spread reached at the drop
    bool clap = false;
    bool crash = false;
    int kick = kickOff;
    int fill = fillNone;
    int fillLen = 1;           // index into fillBeats
    float riser = 0.0f;        // 0..1 noise riser level
    int triplet = tripletOff;  // 1.1: 1/8 -> 1/8T, 1/16 -> 1/16T, 1/32 -> 1/32T (speed garage / jungle shuffle)
    int voice = snare;         // 1.1: the slot that plays the roll itself: snare, clap or fill (toms / percussion)
    bool kickRoll = false;     // 1.1: the kick doubles the whole roll (up to 1/16 notes)
    int velShape = velRamp;    // 1.2: RAMP (smooth), ACCENTS (on the beat loud, between softer), WAVE (up and down, rising)
    int filterMode = filterHighPass;   // 1.2: FILTER is a high-pass sweeping up, or a low-pass opening (hard house)
    int crashBuild = 0;        // 1.2: bars of crashes on every quarter note before the drop (0 = off)
    int kickRollBars = 2;      // 1.2: KICK ROLL length (kickRollEnd / kickRollHit)
    // 1.5 (defaults = 1.4 exactly)
    int barFills = 0;          // BAR FILLS: index into barFillEvery (0 off, every 4 / 2 / 1 bars)
    int barFillLen = 1;        // index into barFillBeats
    int barFillRate = bf16;
    int barFillVoice = bfRollVoice;
    bool barFillGrow = false;  // GROWS: every bar and twice as long in the last quarter of the roll (denser into the drop)
    int crashLead = 0;         // before the 1/4 crashes: 0 one a bar for 2 bars (1.2), 1 every 2 bars then every bar, 2 nothing
    int kickFast = 0;          // the kick roll's 1/16 part: 0 the last 2 beats (1.2), 1 the last beat, 2 the last bar
    int riserLen = 0;          // index into riserLenBars
    double beatsPerBar = 4.0;  // quarter notes per bar (4/4 = 4, 3/4 = 3, 6/8 = 3)
    double bpm = 126.0;        // only for things set in milliseconds (flam spacing) and level compensation

    bool operator== (const Settings& o) const
    {
        return lengthBars == o.lengthBars && curveType == o.curveType && startDiv == o.startDiv && endDiv == o.endDiv
            && curve == o.curve && velStartDb == o.velStartDb && swing == o.swing && pitch == o.pitch && filter == o.filter
            && space == o.space && width == o.width && clap == o.clap && crash == o.crash && kick == o.kick && fill == o.fill
            && fillLen == o.fillLen && riser == o.riser && triplet == o.triplet && voice == o.voice && kickRoll == o.kickRoll
            && velShape == o.velShape && filterMode == o.filterMode && crashBuild == o.crashBuild && kickRollBars == o.kickRollBars
            && barFills == o.barFills && barFillLen == o.barFillLen && barFillRate == o.barFillRate && barFillVoice == o.barFillVoice
            && barFillGrow == o.barFillGrow && crashLead == o.crashLead && kickFast == o.kickFast && riserLen == o.riserLen
            && beatsPerBar == o.beatsPerBar && std::abs (bpm - o.bpm) < 0.25;
    }
    bool operator!= (const Settings& o) const { return ! (*this == o); }
};

enum EventFlags : uint8_t { evRoll = 1, evGrace = 2, evReverse = 4, evLayer = 8, evFill = 16 };   // evFill: a 1.5 BAR FILL hit

struct Event
{
    double ppq = 0.0;      // relative quarter notes
    int slot = snare;
    float gain = 1.0f;     // linear (before the slot level)
    float semis = 0.0f;    // pitch
    float pan = 0.0f;      // -1..1
    uint8_t flags = 0;
};

struct Plan
{
    Settings s;
    double len = 32.0;               // roll length in quarter notes (= the drop)
    double fillStart = 32.0;         // where the end fill (or gap) starts; == len when there is no fill
    double first = 0.0, last = 0.0;  // the span with any events (kick lead-in / tail included)
    std::vector<Event> events;       // sorted by ppq
    std::vector<double> times;       // scratch (reserved: build() never allocates)
    std::vector<Event> scratch;      // 1.3: scratch for the note editor's merge (reserved)
    int rollHits = 0;                // snare hits of the roll itself (no fill / layers)
    // 1.3 START / END markers, 1.3.1 a CROP (Sam: "if you change the loop to start at 4 that should be the new 1"):
    // only the stretch from markFrom to markTo is the roll; it plays leading into the drop, so it's moved cropShift
    // later (= len - markTo) and its END lands on the drop. The drop's crash / kick stay on the drop. Every rise is
    // read at a hit's ORIGINAL place (src()), so the stretch sounds exactly as it did inside the full build.
    // markFrom / markTo are in the original timeline; an untrimmed plan (the editor's view) has cropShift 0.
    double markFrom = 0.0, markTo = 32.0, cropShift = 0.0;

    Plan() { events.reserve (maxEvents); times.reserve (maxEvents); scratch.reserve (maxEvents); }
    bool trimmed() const { return markFrom > 1.0e-9 || markTo < len - 1.0e-9; }
    double cropLen() const { return markTo - markFrom; }
    double cropStart() const { return markFrom + cropShift; }          // where the (cropped) roll starts, as it plays
    double src (double rel) const { return rel < len ? rel - cropShift : rel; }   // play time -> original time
    bool plays (double rel) const   // original time: inside the crop, or the drop
    {
        if (rel >= len - 1.0e-9) return true;
        return rel >= markFrom - 1.0e-9 && rel < markTo - 1.0e-9;
    }

    // ── Continuous rises (relative ppq). Outside the roll everything is at rest. ──
    double progress (double rel) const { return rel < 0.0 || rel >= len ? 0.0 : rel / len; }
    bool inRoll (double rel) const { return rel >= 0.0 && rel < len; }
    float filterHz (double rel) const
    {
        rel = src (rel);
        if (! inRoll (rel) || s.filter <= 0.0f || s.filterMode == filterLowPass) return 20.0f;
        const double maxHz = 20.0 * std::pow (60.0, (double) s.filter);    // 100 % = 1.2 kHz, 60 % = 233 Hz
        return (float) (20.0 * std::pow (maxHz / 20.0, std::pow (progress (rel), 1.6)));
    }
    // 1.2: LOW-PASS OPEN. The roll starts dark and opens to full brightness at the drop, as in Sam's speed garage,
    // minimal and hard house projects (Auto Filter low-pass from 140-1000 Hz up to 20 kHz over the roll). FILTER 100 %
    // = starts at 150 Hz, 50 % = 1.7 kHz. Exponential in Hz, so it opens evenly to the ear.
    static constexpr float lpOpenHz = 20000.0f;
    float lpStartHz() const { return (float) (20000.0 * std::pow (150.0 / 20000.0, (double) s.filter)); }
    float lowPassHz (double rel) const
    {
        rel = src (rel);
        if (! inRoll (rel) || s.filter <= 0.0f || s.filterMode != filterLowPass) return lpOpenHz;
        const double f0 = lpStartHz();
        return (float) (f0 * std::pow (lpOpenHz / f0, std::pow (progress (rel), 1.15)));
    }
    float send (double rel) const   { rel = src (rel); return inRoll (rel) ? (float) (s.space * std::pow (progress (rel), 1.4)) : 0.0f; }
    float spread (double rel) const { rel = src (rel); return inRoll (rel) ? (float) (s.width * progress (rel)) : 0.0f; }
    // 1.5 RISER length: the riser can start 4 / 2 / 1 bars before the drop (0 = over the whole roll, as before)
    double riserProgress (double rel) const
    {
        if (s.riserLen <= 0) return progress (rel);
        if (rel < 0.0 || rel >= len) return 0.0;
        const double span = std::min (len, riserLenBars[std::clamp (s.riserLen, 0, 3)] * s.beatsPerBar);
        return std::clamp ((rel - (len - span)) / std::max (1.0e-9, span), 0.0, 1.0);
    }
    float riserLevel (double rel) const { rel = src (rel); return inRoll (rel) && rel >= markFrom && rel < markTo ? (float) (s.riser * std::pow (riserProgress (rel), 2.0)) : 0.0f; }
    float riserHz (double rel) const { rel = src (rel); return (float) (350.0 * std::pow (24.0, riserProgress (rel))); }
    // 0 inside the GAP, else 1
    float gate (double rel) const { rel = src (rel); return s.fill == fillGap && rel >= fillStart && rel < len ? 0.0f : 1.0f; }
};

inline double fillLengthBeats (const Settings& s)
{
    const int i = std::clamp (s.fillLen, 0, 3);
    return fillBeats[i] < 0.0 ? s.beatsPerBar : fillBeats[i];
}

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
inline float juce_min0 (float x) { return x > 0.0f ? 0.0f : x; }

// TRIPLETS: a rate (hits per whole note) from 1/8 up becomes its triplet (8 -> 12, 16 -> 24, 32 -> 48, 64 -> 96).
inline int tripletRate (int r) { return r >= 8 ? r * 3 / 2 : r; }
inline int rollVoice (const Settings& s) { return s.voice == clap || s.voice == fill ? s.voice : (int) snare; }

// 1.2 FEEL: a hit's level offset (dB, <= 0) on top of the rising ramp. Measured on real builds (research.md): every
// build had per-hit level changes of 4-6 dB around its rise (none was a flat ramp). ACCENTS: hits on the beat loudest,
// the off-beat 1/8 a little softer, the rest softer again (tech house / most builds, lag-1 correlation about -0.4).
// WAVE: the level swells up and down once a bar with soft/loud alternate hits (hard house: "it feels up and down,
// and it gets bigger"). A small fixed jitter (the same every time) keeps it from sounding machine-flat.
inline float feelDb (int shape, double t, int hitIndex)
{
    if (shape == velRamp) return 0.0f;
    const double ph = t - std::floor (t + 1.0e-9);                     // position in the beat
    const auto onGrid = [ph] (double g) { const double d = ph / g; return std::abs (d - std::round (d)) < 1.0e-4; };
    const uint32_t h = (uint32_t) hitIndex * 2654435761u;
    const float jitter = ((float) ((h >> 8) & 0xffff) / 65535.0f - 0.5f) * 2.0f;   // -1..1 dB, fixed
    if (shape == velAccents)
    {
        const float base = onGrid (1.0) ? 0.0f : onGrid (0.5) ? -2.5f : -5.0f;
        return juce_min0 (base + jitter);
    }
    // WAVE: a swell over each bar (4 beats) plus loud / soft alternate hits
    const double bar = t / 4.0;
    const float swell = (float) (-3.0 * (1.0 - std::cos (2.0 * 3.14159265358979 * (bar - std::floor (bar)))));   // 0..-6 dB
    const float alt = (hitIndex & 1) ? -2.5f : 0.0f;
    return juce_min0 (swell + alt + 0.5f * jitter);
}

// The roll's snare hit times, before fills / layers. Appends to out (relative ppq, ascending, all in [0, len)).
inline void rollTimes (const Settings& s, double len, std::vector<double>& out)
{
    int r0 = std::max (1, s.startDiv);
    int r1 = std::max (r0, s.endDiv);
    if (s.curveType == smooth)
    {
        // Accelerando: hits per quarter note rise from r0/4 to r1/4 along rate(x) = r0 * (r1/r0)^(x^k).
        // k < 1 speeds up early, k > 1 holds back and rushes at the end. Hits land where the phase crosses an integer.
        if (s.triplet == tripletAll) r0 = tripletRate (r0);
        if (s.triplet != tripletOff) r1 = std::max (r0, tripletRate (r1));
        const double k = std::pow (2.0, ((double) s.curve - 0.5) * 2.0);
        const double rho = (double) r1 / (double) r0;
        const int n = 24000;
        const double dx = 1.0 / n;
        double phase = 0.0;
        out.push_back (0.0);
        auto rateAt = [&] (double x) { return (r0 / 4.0) * std::pow (rho, std::pow (x, k)); };   // hits per quarter
        for (int i = 0; i < n; ++i)
        {
            const double x0 = i * dx, x1 = x0 + dx;
            const double d = 0.5 * (rateAt (x0) + rateAt (x1)) * len * dx;   // trapezoid, in hits
            const double next = std::floor (phase) + 1.0;
            if (phase + d >= next)
            {
                const double t = (x0 + dx * (next - phase) / d) * len;
                if (t < len - 1.0e-9 && (int) out.size() < maxEvents / 3) out.push_back (t);
            }
            phase += d;
        }
        return;
    }

    // STEPS: one section per rate, each twice as fast (1/4 -> 1/8 -> 1/16 -> 1/32). Section k gets weight q^k (the
    // last two share), q from 1 (even) to 0.25; every boundary sits on the slower section's own grid.
    int rates[12] {}; int ns = 0;   // fixed arrays: this runs on the audio thread when a setting changes
    for (int r = r0; r <= r1 && ns < 11; r *= 2) rates[ns++] = r;
    if (rates[ns - 1] != r1) rates[ns++] = r1;
    if (s.triplet == tripletAll) for (int k = 0; k < ns; ++k) rates[k] = tripletRate (rates[k]);
    else if (s.triplet == tripletEnd) rates[ns - 1] = tripletRate (rates[ns - 1]);
    const double q = std::pow (0.25, (double) s.curve);
    double w[12] {};
    for (int k = 0; k < ns; ++k) w[k] = std::pow (q, (double) std::min (k, std::max (0, ns - 2)));
    double sum = 0.0; for (int k = 0; k < ns; ++k) sum += w[k];

    double t0 = 0.0, acc = 0.0;
    for (int k = 0; k < ns; ++k)
    {
        const double step = 4.0 / rates[k];
        acc += w[k] / sum * len;
        double t1 = k == ns - 1 ? len : std::round (acc / step) * step;
        t1 = std::clamp (t1, t0, len);
        const bool swingable = (rates[k] == 8 || rates[k] == 16) && s.swing > 0.5f;
        const long first = (long) std::ceil (t0 / step - 1.0e-9);
        for (long j = first; ; ++j)
        {
            double t = j * step;
            if (t >= t1 - 1.0e-9) break;
            if (swingable && (j & 1)) t += ((double) s.swing - 0.5) * 2.0 * step;
            if ((int) out.size() < maxEvents / 3) out.push_back (t);
        }
        t0 = t1;
    }
}

inline void build (const Settings& in, Plan& p)
{
    p.s = in;
    const auto& s = p.s;
    p.len = std::max (1, s.lengthBars) * s.beatsPerBar;
    p.markFrom = 0.0; p.markTo = p.len; p.cropShift = 0.0;
    p.events.clear();
    p.rollHits = 0;
    const double fillQ = s.fill == fillNone ? 0.0 : std::min (fillLengthBeats (s), p.len);
    p.fillStart = p.len - fillQ;
    const double qPerSec = s.bpm / 60.0;

    auto& times = p.times;
    times.clear();
    rollTimes (s, p.len, times);

    auto push = [&p] (const Event& e) { if ((int) p.events.size() < maxEvents) p.events.push_back (e); };
    auto rampGain = [&] (double t)
    {
        const double x = t / p.len;
        return dbToGain ((float) (s.velStartDb * (1.0 - std::pow (x, 1.3))));
    };

    // ── 1.5 BAR FILLS: where they go (fixed arrays: this runs on the audio thread when a setting changes) ──
    double winA[64] {}, winB[64] {};
    int numWin = 0;
    const int every = barFillEvery[std::clamp (s.barFills, 0, 3)];
    if (every > 0)
    {
        const double bar = s.beatsPerBar;
        const int nb = std::max (1, s.lengthBars);
        const int lastQuarter = std::max (1, nb / 4);
        const double baseLen = barFillBeats[std::clamp (s.barFillLen, 0, 2)];
        const int rate = std::clamp (s.barFillRate, 0, (int) numBarFillRates - 1);
        const double rateStep = rate == bf16 ? 0.25 : rate == bf16T ? 1.0 / 6.0 : rate == bf32 ? 0.125 : rate == bf8T ? 1.0 / 3.0 : 0.25;
        for (int b = 1; b < nb && numWin < 64; ++b)   // the bar ends before the drop (the drop's own bar end is the END FILL's)
        {
            const int fromEnd = nb - b;
            const bool late = s.barFillGrow && nb >= 4 && fromEnd <= lastQuarter;
            if (! late && fromEnd % every != 0) continue;
            const double wb = b * bar, wl = std::min (bar, late ? baseLen * 2.0 : baseLen), wa = wb - wl;
            if (wa < 0.0 || wb > p.fillStart + 1.0e-9) continue;            // keep clear of the END FILL / GAP
            // the roll there: if it already runs as fast as the fill, a fill adds nothing
            double step = 1.0e9;
            for (size_t i = 0; i + 1 < times.size(); ++i)
                if (times[i + 1] > wa + 1.0e-9) { step = times[i + 1] - times[i]; break; }
            const bool texture = rate == bfFlams || rate == bfPickup;   // flams / a pickup also work over a steady 1/16
            if (texture ? step < 0.25 - 1.0e-9 : step <= rateStep + 1.0e-9) continue;
            winA[numWin] = wa; winB[numWin] = wb; ++numWin;
        }
    }
    // (a roll hit less than a 1/64 before a fill would flam against its first hit: it steps aside too)
    auto inWin = [&] (double t) { for (int w = 0; w < numWin; ++w) if (t > winA[w] - 0.0625 + 1.0e-9 && t < winB[w] - 1.0e-9) return true; return false; };

    // ── The roll ──
    const int voice = rollVoice (s);
    double lastKickRoll = -1.0e9;
    for (size_t i = 0; i < times.size(); ++i)
    {
        const double t = times[i];
        if (fillQ > 0.0 && t >= p.fillStart - 1.0e-9) continue;   // the fill / gap replaces the roll here
        if (numWin > 0 && inWin (t)) continue;                     // 1.5: a bar fill replaces the roll here
        const double next = i + 1 < times.size() ? times[i + 1] : p.len;
        const double gapSec = std::max (1.0e-3, (next - t) / qPerSec);
        // Overlapping hits add up: keep fast sections from jumping in level (the ramp still rises).
        const float comp = (float) std::clamp (std::pow (gapSec / 0.12, 0.25), 0.7, 1.0);
        const double x = t / p.len;
        Event e;
        e.ppq = t; e.slot = voice; e.flags = evRoll;
        e.gain = rampGain (t) * comp * dbToGain (feelDb (s.velShape, t, p.rollHits));
        e.semis = (float) (s.pitch * std::pow (x, 2.0));
        if (voice == fill && (p.rollHits & 1)) e.semis -= 5.0f;   // percussion rolls: high / low (conga slap and tone)
        e.pan = (float) ((p.rollHits & 1) ? 1.0 : -1.0) * (float) (s.width * x);
        push (e);
        ++p.rollHits;
        // (from 1/8 up only: under a 1/4 roll it would be a 4/4 kick)
        if (s.kickRoll && s.kick != kickRollEnd && s.kick != kickRollHit && s.kick != kickBuild && next - t < 0.99 && t - lastKickRoll >= 0.25 - 1.0e-9)
        {
            // the kick doubles the roll, but never faster than 1/16 notes (it would smear into a drone)
            Event k; k.ppq = t; k.slot = kick; k.flags = evRoll | evLayer;
            k.gain = rampGain (t) * 0.9f;
            k.semis = (float) (0.5 * s.pitch * std::pow (x, 2.0));
            push (k);
            lastKickRoll = t;
        }
        if (s.clap && voice == snare)
        {
            Event c = e; c.slot = clap; c.flags = evRoll | evLayer;
            if (gapSec < 0.07) c.gain *= 0.7f;
            c.pan = -e.pan * 0.6f;
            push (c);
        }
    }

    // ── 1.5 BAR FILLS: the fill hits. Measured (fills.csv): mostly 1/16 (1/16T and 1/8T in garage), flams in most tech
    // house / hard dance fills, 3-hit pickups in DnB; levels flat-ish around the build with the beat accented and a small
    // crescendo into the bar line. On the roll's sound, on PERC (a tom-style run, high to low) or on the CLAP.
    for (int w = 0; w < numWin; ++w)
    {
        const double a = winA[w], b = winB[w], wl = b - a;
        const int rate = std::clamp (s.barFillRate, 0, (int) numBarFillRates - 1);
        const int fv = s.barFillVoice == bfPerc ? (int) fill : s.barFillVoice == bfClap ? (int) clap : voice;
        double ts[64]; float db[64]; bool flam[64] {}; int n = 0;
        if (rate == bfPickup)
        {
            const int k = wl >= 0.75 ? 3 : 2;
            for (int j = k; j >= 1 && n < 64; --j) { ts[n] = b - j * 0.25; db[n] = -2.0f * (float) (j - 1); ++n; }
        }
        else if (rate == bfFlams)
        {
            for (double t = a; t < b - 1.0e-9 && n < 64; t += 0.5) { ts[n] = t; db[n] = 0.0f; flam[n] = true; ++n; }
        }
        else
        {
            const double step = rate == bf16 ? 0.25 : rate == bf16T ? 1.0 / 6.0 : rate == bf32 ? 0.125 : 1.0 / 3.0;
            const long j0 = (long) std::llround (a / step);
            for (long j = j0; n < 64; ++j)
            {
                double t = j * step;
                if (t >= b - 1.0e-9) break;
                if (rate == bf16 && s.swing > 0.5f && (j & 1)) t += ((double) s.swing - 0.5) * 2.0 * step;
                const double ph = t - std::floor (t + 1.0e-9);
                const float acc = std::abs (ph) < 1.0e-6 || std::abs (ph - 1.0) < 1.0e-6 ? 0.0f : -2.0f;   // the beat accented
                ts[n] = t; db[n] = acc - 3.0f * (float) (1.0 - (t - a) / std::max (1.0e-9, wl)); ++n;      // + a small crescendo
            }
        }
        for (int i = 0; i < n; ++i)
        {
            const double t = ts[i], x = t / p.len;
            const double next = i + 1 < n ? ts[i + 1] : b;
            const double gapSec = std::max (1.0e-3, (next - t) / qPerSec);
            const float comp = (float) std::clamp (std::pow (gapSec / 0.12, 0.25), 0.7, 1.0);
            Event e;
            e.ppq = t; e.slot = fv; e.flags = evRoll | evFill;
            e.gain = std::min (1.0f, rampGain (t) * comp * dbToGain (db[i]));
            e.semis = (float) (s.pitch * std::pow (x, 2.0));
            if (fv == fill) e.semis += (float) (4.0 - 11.0 * (n > 1 ? (double) i / (n - 1) : 0.0));   // perc: a run, high to low
            e.pan = (float) ((i & 1) ? 1.0 : -1.0) * (float) (s.width * x);
            if (flam[i])
            {
                Event g = e;   // the grace note, 18 ms before
                g.ppq = t - 0.018 * qPerSec; g.gain = e.gain * 0.4f; g.flags = evGrace | evFill; g.pan = -e.pan;
                if (g.ppq >= 0.0) push (g);
            }
            push (e);
        }
    }

    // ── End fill ──
    if (fillQ > 0.0)
    {
        const double step = 0.25;   // 1/16 notes
        if (s.fill == fillFlam || s.fill == fillToms)
        {
            const int n = std::max (1, (int) std::round (fillQ / step));
            for (int i = 0; i < n; ++i)
            {
                const double t = p.fillStart + i * step;
                if (t >= p.len - 1.0e-9) break;
                const double x = t / p.len;
                Event e;
                e.ppq = t;
                e.gain = rampGain (t);
                if (s.fill == fillFlam)
                {
                    e.slot = snare; e.semis = (float) (s.pitch * std::pow (x, 2.0));
                    e.pan = (float) ((i & 1) ? 0.35 : -0.35) * (float) s.width;
                    Event g = e;   // the grace note, 18 ms before
                    g.ppq = t - 0.018 * qPerSec; g.gain = e.gain * 0.4f; g.flags = evGrace; g.pan = -e.pan;
                    push (g);
                    push (e);
                    if (s.clap) { Event c = e; c.slot = clap; c.flags = evLayer; c.pan = 0.0f; push (c); }
                }
                else
                {
                    // tom run: high to low, panned right to left
                    const double u = n > 1 ? (double) i / (n - 1) : 0.0;
                    e.slot = fill; e.semis = (float) (5.0 - 12.0 * u);
                    e.pan = (float) ((0.5 - u) * 1.2 * std::max (0.4f, s.width));
                    push (e);
                }
            }
        }
        else if (s.fill == fillReverse)
        {
            Event e; e.ppq = p.fillStart; e.slot = snare; e.flags = evReverse; e.gain = 1.0f;
            e.semis = (float) s.pitch;
            push (e);
        }
        // fillGap: nothing plays (Plan::gate)
    }

    // ── 1.2: the kick in the build (never a 4/4 groove) ──
    const double bar = s.beatsPerBar;
    const double stopAt = fillQ > 0.0 && s.fill == fillGap ? p.fillStart : p.len;   // a GAP silences the kick too
    auto addKick = [&] (double t, float g)
    {
        if (t < 0.0 || t >= stopAt - 1.0e-9) return;
        Event k; k.ppq = t; k.slot = kick; k.flags = evRoll | evLayer; k.gain = g;
        k.semis = (float) (0.5 * s.pitch * std::pow (t / p.len, 2.0));
        push (k);
    };
    if (s.kick == kickRollEnd || s.kick == kickRollHit)
    {
        // Measured (research.md): the kick comes in 1-2 bars before the drop at 1/8, and doubles to 1/16 for the last
        // beats (tech house DS_GTH3: 1/8 from 5 beats out, 1/16 the last 1-2; house DS_VSH2: 1/16 the last 4.7 beats;
        // speed garage projects: 1/8 for the last 1-2 bars). KICK ROLL = how many bars; 1/16 for the last 2 beats.
        const double from = std::max (0.0, p.len - std::clamp (s.kickRollBars, 1, 8) * bar);
        const double fast = std::max (from, p.len - (s.kickFast == 1 ? 1.0 : s.kickFast == 2 ? bar : 2.0));   // 1.5: where the 1/16 starts
        int i = 0;
        for (double t = from; t < p.len - 1.0e-9; t += (t >= fast - 1.0e-9 ? 0.25 : 0.5), ++i)
            addKick (t, rampGain (t) * 0.95f * dbToGain ((i & 1) && t < fast ? -1.5f : 0.0f));
    }
    else if (s.kick == kickBuild)
    {
        // Hard house projects (SW Hard House #1 + #2, 6 drops): single kicks that come closer: one every 2 bars, then
        // every bar for the 2 bars before the last 2, half notes in the bar before last, then the last bar: two
        // quarters and 1/8 notes on beats 3-4. A build figure, not a groove.
        const int nb = std::max (1, s.lengthBars);
        for (int b = 0; b < nb; ++b)
        {
            const double b0 = b * bar, fromEnd = nb - b;   // bars from the drop (1 = the last bar)
            if (fromEnd == 1)
            {
                for (double t = 0.0; t < bar - 1.0e-9; t += (t >= bar - 2.0 - 1.0e-9 ? 0.5 : 1.0)) addKick (b0 + t, rampGain (b0 + t));
            }
            else if (fromEnd == 2) { addKick (b0, rampGain (b0)); addKick (b0 + bar * 0.5, rampGain (b0 + bar * 0.5)); }
            else if (fromEnd <= 4) addKick (b0, rampGain (b0));
            else if (((int) fromEnd % 2) == 0) addKick (b0, rampGain (b0));
        }
    }

    // ── 1.2: crashes on every quarter note for the last CRASH 1/4 bars (Sam: "a crash doing the 1/4"; Splice tech
    // house crash build: every 2 bars, then quarters for the last 2 bars; hard house projects: quarters in the last bar).
    if (s.crash && s.crashBuild > 0)
    {
        const double from = std::max (0.0, p.len - std::clamp (s.crashBuild, 1, 2) * bar);
        for (double t = from; t < stopAt - 1.0e-9; t += 1.0)
        {
            Event e; e.ppq = t; e.slot = crash; e.flags = evLayer;
            e.gain = rampGain (t) * 0.8f;
            push (e);
        }
        auto lead = [&] (double t) { Event e; e.ppq = t; e.slot = crash; e.flags = evLayer; e.gain = rampGain (t) * 0.7f; push (e); };
        if (s.crashLead == 0)
        {
            for (double t = from - 2.0 * bar; t >= 0.0 && t < from - 1.0e-9; t += bar) lead (t);   // one a bar just before
        }
        else if (s.crashLead == 1)
        {
            // 1.5 (hard house projects, Precision TH crash build): every 2 bars, then every bar for the 2 bars before
            for (double t = from - 2.0 * bar; t < from - 1.0e-9; t += bar) if (t >= 0.0) lead (t);
            int k = 0; double early[64];
            for (double t = from - 4.0 * bar; t >= -1.0e-9 && k < 64; t -= 2.0 * bar) early[k++] = std::max (0.0, t);
            while (k > 0) lead (early[--k]);
        }
    }

    // ── The drop: a crash and (DROP HIT) one kick. Nothing after it. ──
    if (s.crash) { Event e; e.ppq = p.len; e.slot = crash; e.gain = 1.0f; push (e); }
    if (s.kick == kickDrop || s.kick == kickRollHit) { Event e; e.ppq = p.len; e.slot = kick; push (e); }

    // insertion sort: the events are nearly sorted already, and std::stable_sort may allocate
    for (size_t i = 1; i < p.events.size(); ++i)
    {
        const Event e = p.events[i];
        size_t j = i;
        while (j > 0 && p.events[j - 1].ppq > e.ppq) { p.events[j] = p.events[j - 1]; --j; }
        p.events[j] = e;
    }
    p.first = 0.0;
    p.last = p.len + 2 * bar;   // the crash rings out; nothing else plays after the drop
}

// Index of the first event at or after rel (binary search).
inline int firstAtOrAfter (const Plan& p, double rel)
{
    auto it = std::lower_bound (p.events.begin(), p.events.end(), rel, [] (const Event& e, double v) { return e.ppq < v - 1.0e-9; });
    return (int) (it - p.events.begin());
}
} // namespace roll
