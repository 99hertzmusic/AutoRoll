#pragma once
// AutoRoll: the roll plan. Pure maths, no audio: settings in, a sorted list of hits (in quarter notes, relative to the
// roll's first hit) and the continuous rise curves out. The engine plays it against the host's timeline; the tests
// check it directly (Test/Main.cpp, "plan").
//
// Timeline (relative quarter notes, 0 = roll start, len = LENGTH bars = the DROP):
//   [-4 bars, 0)   kick 4/4 (OUT + BACK and IN TILL FILL: the kick is in, then drops out for the roll)
//   [0, fill)      IN TILL FILL only: the kick keeps going through the roll and drops out for the fill (or last bar)
//   [0, len)       the roll: snare repeats that speed up, velocity ramp, pitch / filter / space / width rising
//   [len-fill,len) the END FILL replaces the roll: FLAM, TOMS, REVERSE snare or a GAP (silence)
//   len            the drop: CRASH, kick back in (DROP = one hit, AFTER / AROUND = 4 bars of 4/4)
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace roll
{
enum Slot : int { snare = 0, clap, crash, kick, fill, numSlots };
enum CurveType : int { steps = 0, smooth };
enum KickMode : int { kickOff = 0, kickDrop, kickAfter, kickAround, kickThrough, numKickModes };
enum Triplets : int { tripletOff = 0, tripletEnd, tripletAll };   // the last rate step only, or every step from 1/8 up
enum FillType : int { fillNone = 0, fillFlam, fillToms, fillReverse, fillGap };

inline constexpr int lengthChoices[] = { 1, 2, 4, 8, 16 };          // bars
inline constexpr int startChoices[]  = { 2, 4, 8, 16 };             // 1/2, 1/4, 1/8, 1/16 notes
inline constexpr int endChoices[]    = { 8, 16, 32, 64 };           // 1/8 ... 1/64
inline constexpr double fillBeats[]  = { 0.5, 1.0, 2.0, -1.0 };     // -1 = one bar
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
    bool kickRoll = false;     // 1.1: the kick doubles the roll (up to 1/16 notes): big room / hard dance
    double beatsPerBar = 4.0;  // quarter notes per bar (4/4 = 4, 3/4 = 3, 6/8 = 3)
    double bpm = 126.0;        // only for things set in milliseconds (flam spacing) and level compensation

    bool operator== (const Settings& o) const
    {
        return lengthBars == o.lengthBars && curveType == o.curveType && startDiv == o.startDiv && endDiv == o.endDiv
            && curve == o.curve && velStartDb == o.velStartDb && swing == o.swing && pitch == o.pitch && filter == o.filter
            && space == o.space && width == o.width && clap == o.clap && crash == o.crash && kick == o.kick && fill == o.fill
            && fillLen == o.fillLen && riser == o.riser && triplet == o.triplet && voice == o.voice && kickRoll == o.kickRoll
            && beatsPerBar == o.beatsPerBar && std::abs (bpm - o.bpm) < 0.25;
    }
    bool operator!= (const Settings& o) const { return ! (*this == o); }
};

enum EventFlags : uint8_t { evRoll = 1, evGrace = 2, evReverse = 4, evLayer = 8 };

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
    int rollHits = 0;                // snare hits of the roll itself (no fill / layers)

    Plan() { events.reserve (maxEvents); times.reserve (maxEvents); }

    // ── Continuous rises (relative ppq). Outside the roll everything is at rest. ──
    double progress (double rel) const { return rel < 0.0 || rel >= len ? 0.0 : rel / len; }
    bool inRoll (double rel) const { return rel >= 0.0 && rel < len; }
    float filterHz (double rel) const
    {
        if (! inRoll (rel) || s.filter <= 0.0f) return 20.0f;
        const double maxHz = 20.0 * std::pow (60.0, (double) s.filter);    // 100 % = 1.2 kHz, 60 % = 233 Hz
        return (float) (20.0 * std::pow (maxHz / 20.0, std::pow (progress (rel), 1.6)));
    }
    float send (double rel) const   { return inRoll (rel) ? (float) (s.space * std::pow (progress (rel), 1.4)) : 0.0f; }
    float spread (double rel) const { return inRoll (rel) ? (float) (s.width * progress (rel)) : 0.0f; }
    float riserLevel (double rel) const { return inRoll (rel) ? (float) (s.riser * std::pow (progress (rel), 2.0)) : 0.0f; }
    float riserHz (double rel) const { return (float) (350.0 * std::pow (24.0, progress (rel))); }
    // 0 inside the GAP, else 1
    float gate (double rel) const { return s.fill == fillGap && rel >= fillStart && rel < len ? 0.0f : 1.0f; }
};

inline double fillLengthBeats (const Settings& s)
{
    const int i = std::clamp (s.fillLen, 0, 3);
    return fillBeats[i] < 0.0 ? s.beatsPerBar : fillBeats[i];
}

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

// TRIPLETS: a rate (hits per whole note) from 1/8 up becomes its triplet (8 -> 12, 16 -> 24, 32 -> 48, 64 -> 96).
inline int tripletRate (int r) { return r >= 8 ? r * 3 / 2 : r; }
inline int rollVoice (const Settings& s) { return s.voice == clap || s.voice == fill ? s.voice : (int) snare; }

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

    // ── The roll ──
    const int voice = rollVoice (s);
    double lastKickRoll = -1.0e9;
    for (size_t i = 0; i < times.size(); ++i)
    {
        const double t = times[i];
        if (fillQ > 0.0 && t >= p.fillStart - 1.0e-9) continue;   // the fill / gap replaces the roll here
        const double next = i + 1 < times.size() ? times[i + 1] : p.len;
        const double gapSec = std::max (1.0e-3, (next - t) / qPerSec);
        // Overlapping hits add up: keep fast sections from jumping in level (the ramp still rises).
        const float comp = (float) std::clamp (std::pow (gapSec / 0.12, 0.25), 0.7, 1.0);
        const double x = t / p.len;
        Event e;
        e.ppq = t; e.slot = voice; e.flags = evRoll;
        e.gain = rampGain (t) * comp;
        e.semis = (float) (s.pitch * std::pow (x, 2.0));
        if (voice == fill && (p.rollHits & 1)) e.semis -= 5.0f;   // percussion rolls: high / low (conga slap and tone)
        e.pan = (float) ((p.rollHits & 1) ? 1.0 : -1.0) * (float) (s.width * x);
        push (e);
        ++p.rollHits;
        if (s.kickRoll && t - lastKickRoll >= 0.25 - 1.0e-9)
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

    // ── The drop ──
    if (s.crash) { Event e; e.ppq = p.len; e.slot = crash; e.gain = 1.0f; push (e); }
    const double bar = s.beatsPerBar;
    if (s.kick == kickDrop) { Event e; e.ppq = p.len; e.slot = kick; push (e); }
    if (s.kick == kickAfter || s.kick == kickAround || s.kick == kickThrough)
        for (int b = 0; b < (int) std::round (4 * bar); ++b) { Event e; e.ppq = p.len + b; e.slot = kick; push (e); }
    if (s.kick == kickAround || s.kick == kickThrough)
    {
        // IN TILL FILL: the kick runs through the roll and stops for the fill (no fill: for the last bar)
        const double stop = s.kick == kickAround ? 0.0 : (fillQ > 0.0 ? p.fillStart : std::max (0.0, p.len - bar));
        for (int b = (int) std::round (-4 * bar); b < stop - 1.0e-9; ++b) { Event e; e.ppq = b; e.slot = kick; e.gain = 1.0f; push (e); }
    }

    // insertion sort: the events are nearly sorted already, and std::stable_sort may allocate
    for (size_t i = 1; i < p.events.size(); ++i)
    {
        const Event e = p.events[i];
        size_t j = i;
        while (j > 0 && p.events[j - 1].ppq > e.ppq) { p.events[j] = p.events[j - 1]; --j; }
        p.events[j] = e;
    }
    const bool leadIn = s.kick == kickAround || s.kick == kickThrough;
    p.first = leadIn ? -4 * bar : 0.0;
    p.last = p.len + (s.kick == kickAfter || leadIn ? 4 * bar : 2 * bar);
}

// Index of the first event at or after rel (binary search).
inline int firstAtOrAfter (const Plan& p, double rel)
{
    auto it = std::lower_bound (p.events.begin(), p.events.end(), rel, [] (const Event& e, double v) { return e.ppq < v - 1.0e-9; });
    return (int) (it - p.events.begin());
}
} // namespace roll
