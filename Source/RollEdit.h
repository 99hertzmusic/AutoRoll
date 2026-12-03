#pragma once
// AutoRoll 1.3: the NOTE EDITOR's model. Pure maths, no audio, no UI: the tests drive it directly (Test/Main.cpp, "edit").
//
// The generated roll (RollPlan.h build()) is the base. Edits are a layer on top of it, one lane per sound slot
// (SNARE, CLAP, CRASH, KICK, PERC):
//   - a lane you haven't touched follows the style and the dials, as before;
//   - the first edit in a lane copies its generated hits into the edit layer ("materialise"); from then on that lane
//     plays exactly the hits you see (time, level, flags) until RESET. The rises still apply to them: PITCH, FILTER,
//     SPACE, WIDTH, the RISER, the sounds and the slot levels follow the dials, because a hit stores its pitch and pan
//     as offsets from the rise, not as fixed values.
//   - START / END markers (Sam: "I like bars 4 to 8"): a CROP (1.3.1). The stretch between them becomes the roll:
//     START is its bar 1 and it plays leading into the drop (END on the drop). Non-destructive: the bars outside are
//     kept (with any edits in them) and come back exactly when the markers go back.
// Everything is stored relative to the roll start at the length it was made at (madeLen). If LENGTH changes, the
// hits and markers stay where they were relative to the DROP (a build is lined up to the drop): hits that end up
// before the new start don't play, and come back if the length goes back.
//
// Level of a new hit (click to add, or SET STEP over a range) = the style's own contour at that time (the velocity
// ramp + FEEL + fast-hit compensation) plus how far your neighbouring hits sit from that contour, interpolated. So
// a hit added in a passage you turned down comes in quiet, and refilling a bar at 1/32 keeps the shape you had.
#include "RollPlan.h"
#include <array>
#include <memory>
#include <vector>

namespace roll
{
struct EditHit
{
    double ppq = 0.0;          // relative to the roll start (at Edits::madeLen)
    float gain = 1.0f;         // linear, as Event::gain
    float semisOff = 0.0f;     // pitch on top of the PITCH rise (perc roll high / low, tom run notes)
    float pan = 0.0f;          // panFollows: the direction (x WIDTH x progress), else the pan itself
    bool panFollows = false;
    uint8_t flags = 0;         // EventFlags
};

struct HitKey { int slot = 0; double ppq = 0.0; };   // a hit, as the editor sees it (current timeline)

inline constexpr int maxLaneHits = 1500;
inline constexpr float minEditGain = 0.0316f;   // -30 dB: the quietest a hit can be dragged
inline constexpr double keyTol = 1.0e-6;

struct Edits
{
    std::array<bool, numSlots> edited {};
    std::array<std::vector<EditHit>, numSlots> hits;
    double madeLen = 0.0;                  // roll length (quarter notes) the hits / markers were placed at
    double markFrom = -1.0, markTo = -1.0; // relative to the roll start at madeLen; -1 = at the roll start / on the drop

    // 1.5: where YOU edited each lane (add / move / delete / level / tune / SET STEP), same timeline as the hits. RANDOM,
    // NEW ROLL and presets re-make a lane around these stretches: your edits win where they overlap. A lane edited
    // before 1.5 (no record) counts as yours from end to end.
    std::array<std::vector<std::pair<double, double>>, numSlots> spans;

    bool anyLane() const { for (bool e : edited) if (e) return true; return false; }
    bool hasMarkers() const { return markFrom >= 0.0 || markTo >= 0.0; }
    bool any() const { return anyLane() || hasMarkers(); }
};
using EditsPtr = std::shared_ptr<const Edits>;

// ── The rise parts that stay live on edited hits ─────────────────────────────
inline float riseSemis (int slot, uint8_t flags, float pitch, double x)
{
    if (slot == crash) return 0.0f;
    if (flags & evReverse) return pitch;                   // the reverse snare swells up at the full pitch
    return (float) ((slot == kick ? 0.5 : 1.0) * pitch * x * x);
}
inline bool rollish (int slot) { return slot == snare || slot == clap || slot == fill; }

inline Event toEvent (const EditHit& h, int slot, const Settings& s, double len)
{
    const double x = std::clamp (h.ppq / std::max (1.0e-9, len), 0.0, 1.0);
    Event e;
    e.ppq = h.ppq; e.slot = slot; e.gain = h.gain; e.flags = h.flags;
    e.semis = h.semisOff + riseSemis (slot, h.flags, s.pitch, x);
    e.pan = h.panFollows ? (float) std::clamp ((double) h.pan * s.width * x, -1.0, 1.0) : h.pan;
    return e;
}

inline EditHit fromEvent (const Event& e, const Settings& s, double len, int indexInLane)
{
    const double x = std::clamp (e.ppq / std::max (1.0e-9, len), 0.0, 1.0);
    EditHit h;
    h.ppq = e.ppq; h.gain = e.gain; h.flags = e.flags;
    h.semisOff = e.semis - riseSemis (e.slot, e.flags, s.pitch, x);
    if (rollish (e.slot) && (e.flags & evRoll) != 0)
    {
        h.panFollows = true;
        const double w = s.width * x;
        const float alt = (indexInLane & 1) ? 1.0f : -1.0f;
        h.pan = w > 1.0e-6 ? (float) (e.pan / w) : ((e.flags & evLayer) && e.slot == clap ? -0.6f * alt : alt);
    }
    else h.pan = e.pan;
    return h;
}

// ── The contour (what level a new hit gets) ──────────────────────────────────
inline float modelDb (int slot, double t, const Settings& s, double len)
{
    const double x = std::clamp (t / std::max (1.0e-9, len), 0.0, 1.0);
    float db = (float) (s.velStartDb * (1.0 - std::pow (x, 1.3)));
    if (slot == kick) db += -0.45f;          // 0.95 (the kick roll)
    else if (slot == crash) db += -1.94f;    // 0.8 (the 1/4 crashes)
    else db += feelDb (s.velShape, t, (int) std::llround (t * 16.0));
    return db;
}
// fast hits are turned down a little (they overlap): the same rule as the generator
inline float compDb (int slot, double gapQ, const Settings& s)
{
    if (! rollish (slot)) return 0.0f;
    const double gapSec = std::max (1.0e-3, gapQ / (s.bpm / 60.0));
    return 20.0f * std::log10 ((float) std::clamp (std::pow (gapSec / 0.12, 0.25), 0.7, 1.0));
}
inline float gainDb (float g) { return 20.0f * std::log10 (std::max (1.0e-6f, g)); }

// How far the lane sits from the model at t (dB), interpolated between the hits either side.
inline float offsetAt (const std::vector<EditHit>& lane, int slot, double t, const Settings& s, double len)
{
    auto off = [&] (size_t i)
    {
        const double gap = i + 1 < lane.size() ? lane[i + 1].ppq - lane[i].ppq : len - lane[i].ppq;
        return gainDb (lane[i].gain) - modelDb (slot, lane[i].ppq, s, len) - compDb (slot, std::max (0.0625, gap), s);
    };
    int prev = -1, next = -1;
    for (size_t i = 0; i < lane.size(); ++i)
    {
        if ((lane[i].flags & (evGrace | evReverse)) != 0) continue;
        if (lane[i].ppq <= t + keyTol) prev = (int) i;
        else { next = (int) i; break; }
    }
    if (prev < 0 && next < 0) return 0.0f;
    if (prev < 0) return off ((size_t) next);
    if (next < 0) return off ((size_t) prev);
    const double a = lane[(size_t) prev].ppq, b = lane[(size_t) next].ppq;
    const double u = b - a > 1.0e-9 ? (t - a) / (b - a) : 0.0;
    return (float) ((1.0 - u) * off ((size_t) prev) + u * off ((size_t) next));
}

// ── Lanes ────────────────────────────────────────────────────────────────────
// The hits of one lane as they are now (edited, or generated), on the current timeline (len = gen.len).
inline void laneHits (const Plan& gen, const Edits* ed, int slot, std::vector<EditHit>& out)
{
    out.clear();
    if (ed != nullptr && ed->edited[(size_t) slot])
    {
        const double shift = ed->madeLen > 0.0 ? gen.len - ed->madeLen : 0.0;
        for (auto h : ed->hits[(size_t) slot]) { h.ppq += shift; if (h.ppq >= -keyTol && h.ppq <= gen.len + keyTol) out.push_back (h); }
        return;
    }
    int k = 0;
    for (auto& e : gen.events) if (e.slot == slot) out.push_back (fromEvent (e, gen.s, gen.len, k++));
}

inline void markersOn (const Edits* ed, double len, double& from, double& to)
{
    from = 0.0; to = len;
    if (ed == nullptr) return;
    const double shift = ed->madeLen > 0.0 ? len - ed->madeLen : 0.0;
    if (ed->markFrom >= 0.0) from = std::clamp (ed->markFrom + shift, 0.0, len);
    if (ed->markTo >= 0.0) to = std::clamp (ed->markTo + shift, 0.0, len);
    if (to - from < 1.0e-6) { from = 0.0; to = len; }   // pushed out of the roll by a LENGTH change: full build
}

// The edit layer onto a built plan. trim = the crop as it plays (moved onto the drop); the editor's view keeps the
// original timeline (cropped-away bars dimmed).
// No allocation: events / scratch are reserved (runs on the audio thread when an edit arrives).
inline void applyEdits (Plan& p, const Edits* ed, bool trim)
{
    p.markFrom = 0.0; p.markTo = p.len; p.cropShift = 0.0;
    if (ed == nullptr) return;
    markersOn (ed, p.len, p.markFrom, p.markTo);
    if (ed->anyLane())
    {
        const double shift = ed->madeLen > 0.0 ? p.len - ed->madeLen : 0.0;
        auto& out = p.scratch;
        out.clear();
        for (auto& e : p.events) if (! ed->edited[(size_t) e.slot]) out.push_back (e);
        for (int slot = 0; slot < numSlots; ++slot)
        {
            if (! ed->edited[(size_t) slot]) continue;
            for (auto h : ed->hits[(size_t) slot])
            {
                h.ppq += shift;
                if (h.ppq < -keyTol || h.ppq > p.len + keyTol || (int) out.size() >= maxEvents) continue;
                out.push_back (toEvent (h, slot, p.s, p.len));
            }
        }
        std::sort (out.begin(), out.end(), [] (const Event& a, const Event& b) { return a.ppq < b.ppq || (a.ppq == b.ppq && a.slot < b.slot); });
        p.events.swap (p.scratch);
    }
    const int voice = rollVoice (p.s);
    p.rollHits = 0;
    for (auto& e : p.events) if (e.slot == voice && (e.flags & evRoll) && ! (e.flags & evLayer) && p.plays (e.ppq)) ++p.rollHits;
    if (trim && p.trimmed())
    {
        // the CROP: keep the stretch (+ the drop), moved later so its END is on the drop. Order is kept.
        p.events.erase (std::remove_if (p.events.begin(), p.events.end(), [&p] (const Event& e) { return ! p.plays (e.ppq); }), p.events.end());
        p.cropShift = p.len - p.markTo;
        for (auto& e : p.events) if (e.ppq < p.len - 1.0e-9) e.ppq += p.cropShift;
    }
    p.first = p.cropStart();
}

// ── Edit operations. `gen` = the generated roll for the current settings (no edits). Each returns true if it changed
// something. They first move the layer onto the current length (normalise), so keys always match what's on screen.
inline void normalise (Edits& ed, double len)
{
    if (ed.madeLen <= 0.0) { ed.madeLen = len; return; }
    const double shift = len - ed.madeLen;
    if (std::abs (shift) < 1.0e-12) return;
    for (auto& lane : ed.hits) for (auto& h : lane) h.ppq += shift;
    for (auto& v : ed.spans) for (auto& x : v) { x.first += shift; x.second += shift; }
    if (ed.markFrom >= 0.0) ed.markFrom = std::max (0.0, ed.markFrom + shift);
    if (ed.markTo >= 0.0) { ed.markTo += shift; if (ed.markTo >= len - 1.0e-9 || ed.markTo <= 0.0) ed.markTo = -1.0; }
    ed.madeLen = len;
}

inline constexpr double spanPad = 0.0625;   // a 1/64 note either side of a hit you touched

inline void markSpan (Edits& ed, int slot, double a, double b)
{
    if (slot < 0 || slot >= numSlots) return;
    auto& v = ed.spans[(size_t) slot];
    if (b < a) std::swap (a, b);
    v.push_back ({ a, b });
    std::sort (v.begin(), v.end());
    std::vector<std::pair<double, double>> m;
    for (auto& x : v)
        if (! m.empty() && x.first <= m.back().second + 1.0e-9) m.back().second = std::max (m.back().second, x.second);
        else m.push_back (x);
    v.swap (m);
}

inline bool inSpans (const std::vector<std::pair<double, double>>& v, double t)
{
    for (auto& x : v) if (t >= x.first - 1.0e-9 && t < x.second - 1.0e-9) return true;
    return false;
}

inline void materialise (Edits& ed, const Plan& gen, int slot)
{
    if (ed.edited[(size_t) slot]) return;
    laneHits (gen, nullptr, slot, ed.hits[(size_t) slot]);
    ed.edited[(size_t) slot] = true;
}

inline int findHit (const std::vector<EditHit>& lane, double ppq)
{
    for (size_t i = 0; i < lane.size(); ++i) if (std::abs (lane[i].ppq - ppq) < keyTol) return (int) i;
    return -1;
}

inline void sortLane (std::vector<EditHit>& lane)
{
    std::stable_sort (lane.begin(), lane.end(), [] (const EditHit& a, const EditHit& b) { return a.ppq < b.ppq; });
}

// A new hit at t, shaped like its neighbours (level from the contour, pitch / pan / bus like the lane's hits).
inline EditHit newHit (const std::vector<EditHit>& lane, int slot, double t, double gapQ, const Settings& s, double len)
{
    EditHit h;
    h.ppq = t;
    const float db = modelDb (slot, t, s, len) + offsetAt (lane, slot, t, s, len) + compDb (slot, gapQ, s);
    h.gain = std::clamp (std::pow (10.0f, db / 20.0f), minEditGain, 1.0f);
    // the nearest plain hit in the lane gives the bus flags and (toms) the note
    int near = -1; double nd = 1.0e9; int before = 0;
    for (size_t i = 0; i < lane.size(); ++i)
    {
        if (lane[i].ppq < t) ++before;
        if ((lane[i].flags & (evGrace | evReverse)) != 0) continue;
        if (std::abs (lane[i].ppq - t) < nd) { nd = std::abs (lane[i].ppq - t); near = (int) i; }
    }
    const bool percRoll = slot == fill && rollVoice (s) == fill;
    h.flags = near >= 0 ? lane[(size_t) near].flags
                        : (uint8_t) (slot == kick ? (evRoll | evLayer) : slot == crash ? evLayer : (slot == rollVoice (s) ? evRoll : (evRoll | evLayer)));
    h.semisOff = percRoll ? ((before & 1) ? -5.0f : 0.0f) : (slot == fill && near >= 0 ? lane[(size_t) near].semisOff : 0.0f);
    if (rollish (slot)) { h.panFollows = true; h.pan = (before & 1) ? 1.0f : -1.0f; }
    return h;
}

inline bool addHit (Edits& ed, const Plan& gen, int slot, double t)
{
    if (slot < 0 || slot >= numSlots) return false;
    normalise (ed, gen.len);
    t = std::clamp (t, 0.0, gen.len);
    materialise (ed, gen, slot);
    auto& lane = ed.hits[(size_t) slot];
    if (findHit (lane, t) >= 0 || (int) lane.size() >= maxLaneHits) return false;
    double next = gen.len;
    for (auto& h : lane) if (h.ppq > t + keyTol) { next = h.ppq; break; }
    lane.push_back (newHit (lane, slot, t, next - t, gen.s, gen.len));
    sortLane (lane);
    markSpan (ed, slot, t - spanPad, t + spanPad);
    return true;
}

inline bool deleteHits (Edits& ed, const Plan& gen, const std::vector<HitKey>& keys)
{
    normalise (ed, gen.len);
    bool any = false;
    for (auto& k : keys)
    {
        if (k.slot < 0 || k.slot >= numSlots) continue;
        materialise (ed, gen, k.slot);
        auto& lane = ed.hits[(size_t) k.slot];
        const int i = findHit (lane, k.ppq);
        if (i >= 0) { lane.erase (lane.begin() + i); any = true; markSpan (ed, k.slot, k.ppq - spanPad, k.ppq + spanPad); }
    }
    return any;
}

// Moves the hits by dt quarter notes (kept inside the roll, the drop included). A moved hit that lands on another hit
// of its lane replaces it. keys are updated to the new positions.
inline bool moveHits (Edits& ed, const Plan& gen, std::vector<HitKey>& keys, double dt)
{
    if (keys.empty()) return false;
    normalise (ed, gen.len);
    double lo = 1.0e9, hi = -1.0e9;
    for (auto& k : keys) { lo = std::min (lo, k.ppq); hi = std::max (hi, k.ppq); }
    dt = std::clamp (dt, -lo, gen.len - hi);
    if (std::abs (dt) < 1.0e-9) return false;
    std::array<std::vector<int>, numSlots> moving;
    for (auto& k : keys)
    {
        if (k.slot < 0 || k.slot >= numSlots) continue;
        materialise (ed, gen, k.slot);
        const int i = findHit (ed.hits[(size_t) k.slot], k.ppq);
        if (i >= 0) moving[(size_t) k.slot].push_back (i);
    }
    bool any = false;
    for (int slot = 0; slot < numSlots; ++slot)
    {
        auto& idx = moving[(size_t) slot];
        if (idx.empty()) continue;
        auto& lane = ed.hits[(size_t) slot];
        std::vector<char> isMoving (lane.size(), 0);
        for (int i : idx)
        {
            isMoving[(size_t) i] = 1;
            const double t0 = lane[(size_t) i].ppq;
            markSpan (ed, slot, t0 - spanPad, t0 + spanPad);
            markSpan (ed, slot, t0 + dt - spanPad, t0 + dt + spanPad);
            lane[(size_t) i].ppq += dt;
        }
        std::vector<EditHit> kept;
        kept.reserve (lane.size());
        for (size_t i = 0; i < lane.size(); ++i)
        {
            if (! isMoving[i])
            {
                bool covered = false;
                for (int j : idx) covered |= std::abs (lane[(size_t) j].ppq - lane[i].ppq) < keyTol;
                if (covered) continue;
            }
            kept.push_back (lane[i]);
        }
        lane.swap (kept);
        sortLane (lane);
        any = true;
    }
    for (auto& k : keys) k.ppq += dt;
    return any;
}

// Level change in dB for the hits (each clamped to -30..0 dB).
inline bool changeLevel (Edits& ed, const Plan& gen, const std::vector<HitKey>& keys, float dDb)
{
    normalise (ed, gen.len);
    bool any = false;
    const float g = std::pow (10.0f, dDb / 20.0f);
    for (auto& k : keys)
    {
        if (k.slot < 0 || k.slot >= numSlots) continue;
        materialise (ed, gen, k.slot);
        auto& lane = ed.hits[(size_t) k.slot];
        const int i = findHit (lane, k.ppq);
        if (i < 0) continue;
        lane[(size_t) i].gain = std::clamp (lane[(size_t) i].gain * g, minEditGain, 1.0f);
        markSpan (ed, k.slot, k.ppq - spanPad, k.ppq + spanPad);
        any = true;
    }
    return any;
}

// 1.5 per-hit TUNE: semitones on top of the PITCH rise (kept within -24..+24). The reference presets' pitch curves
// (a sag, a dive and swoop) are made of this.
inline bool changeTune (Edits& ed, const Plan& gen, const std::vector<HitKey>& keys, float dSemis, bool reset = false)
{
    normalise (ed, gen.len);
    bool any = false;
    for (auto& k : keys)
    {
        if (k.slot < 0 || k.slot >= numSlots) continue;
        materialise (ed, gen, k.slot);
        auto& lane = ed.hits[(size_t) k.slot];
        const int i = findHit (lane, k.ppq);
        if (i < 0) continue;
        auto& h = lane[(size_t) i];
        const float before = h.semisOff;
        h.semisOff = reset ? 0.0f : std::clamp (h.semisOff + dSemis, -24.0f, 24.0f);
        if (h.semisOff != before) { any = true; markSpan (ed, k.slot, k.ppq - spanPad, k.ppq + spanPad); }
    }
    return any;
}

// "Change how it steps": the lanes' hits in [from, to) are replaced by hits every 4/div quarter notes
// (div: 4 = 1/4, 8 = 1/8, 16 = 1/16, 32, 64; 12 = 1/8T, 24 = 1/16T, 48 = 1/32T), on the roll's own grid, with SWING
// on 1/8 and 1/16 like the roll, levels from the contour you had there.
inline int setRate (Edits& ed, const Plan& gen, unsigned slotMask, double from, double to, int div)
{
    if (div <= 0) return 0;
    normalise (ed, gen.len);
    from = std::clamp (from, 0.0, gen.len); to = std::clamp (to, 0.0, gen.len);
    if (to - from < 1.0e-6) return 0;
    const double step = 4.0 / div;
    const auto& s = gen.s;
    const bool swingable = (div == 8 || div == 16) && s.swing > 0.5f;
    int made = 0;
    for (int slot = 0; slot < numSlots; ++slot)
    {
        if ((slotMask & (1u << slot)) == 0) continue;
        materialise (ed, gen, slot);
        auto& lane = ed.hits[(size_t) slot];
        const std::vector<EditHit> old = lane;
        lane.erase (std::remove_if (lane.begin(), lane.end(), [&] (const EditHit& h) { return h.ppq >= from - keyTol && h.ppq < to - keyTol; }), lane.end());
        std::vector<EditHit> add;
        for (long j = (long) std::ceil (from / step - 1.0e-9); ; ++j)
        {
            double t = j * step;
            if (t >= to - 1.0e-9) break;
            if (swingable && (j & 1)) t += ((double) s.swing - 0.5) * 2.0 * step;
            if (t >= to - 1.0e-9 || (int) (lane.size() + add.size()) >= maxLaneHits) break;
            auto h = newHit (old, slot, t, step, s, gen.len);
            if (slot == fill && rollVoice (s) == fill) h.semisOff = (j & 1) ? -5.0f : 0.0f;
            if (h.panFollows) h.pan = (j & 1) ? 1.0f : -1.0f;
            add.push_back (h);
        }
        made += (int) add.size();
        lane.insert (lane.end(), add.begin(), add.end());
        sortLane (lane);
        markSpan (ed, slot, from, to);
    }
    return made;
}

// START / END markers: from / to on the current timeline (to >= len = on the drop). At least a 1/16 apart.
inline bool setMarkers (Edits& ed, double len, double from, double to)
{
    normalise (ed, len);
    from = std::clamp (from, 0.0, len);
    to = std::clamp (to, 0.0, len);
    if (to - from < 0.25) return false;
    const double f = from <= 1.0e-9 ? -1.0 : from, t = to >= len - 1.0e-9 ? -1.0 : to;
    if (f == ed.markFrom && t == ed.markTo) return false;
    ed.markFrom = f; ed.markTo = t;
    return true;
}

inline bool resetLane (Edits& ed, int slot)
{
    if (slot < 0 || slot >= numSlots || ! ed.edited[(size_t) slot]) return false;
    ed.edited[(size_t) slot] = false;
    ed.hits[(size_t) slot].clear();
    ed.spans[(size_t) slot].clear();
    return true;
}

// 1.5: re-make an edited lane from a new generated roll (RANDOM / NEW ROLL / a preset), keeping what you edited.
// Inside your stretches the lane keeps its hits; outside them it takes the new roll's. Nothing of yours in it: the
// lane goes back to following the dials (un-edited).
inline bool regenLane (Edits& ed, const Plan& newGen, int slot)
{
    if (slot < 0 || slot >= numSlots || ! ed.edited[(size_t) slot]) return false;
    normalise (ed, newGen.len);
    const auto& sp = ed.spans[(size_t) slot];
    if (sp.empty()) return resetLane (ed, slot);
    std::vector<EditHit> gen, out;
    laneHits (newGen, nullptr, slot, gen);
    for (auto& h : ed.hits[(size_t) slot]) if (inSpans (sp, h.ppq)) out.push_back (h);
    for (auto& h : gen) if (! inSpans (sp, h.ppq)) out.push_back (h);
    sortLane (out);
    ed.hits[(size_t) slot].swap (out);
    return true;
}
} // namespace roll
