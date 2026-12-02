// AutoRoll offline tests (not shipped).
//   AutoRollTest <outdir> [quick]     every test; demos, UI snapshots and the drag-out files go to <outdir>
//   AutoRollTest ui <outdir>          UI snapshots only
//   AutoRollTest demos <outdir>       the demo WAVs only
//   AutoRollTest styles <outdir>      1.1: every style as an 8-bar build into a drop (+ the near-twins back to back)
//   AutoRollTest golden               prints the original 5 styles' render hashes (goldenHashes)
// Tests: roll timing curves (STEPS / SMOOTH / swing / fills / gap / drop / time signatures), sample-accurate sync
// across block sizes, cycle loops (host-split and mid-block), jumps, no clicks (sine-probe second difference), free
// gating, state, saved upgrade settings, DRUM FINDER browsing + the shared index location, drag-out, CPU.
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "LicenceTests.h"
#include <cstdio>
#include <cstdlib>
#include <set>

using namespace roll;
using hztest::expect;
using APP = AutoRollAudioProcessor;

static std::unique_ptr<APP> makeProc (hz::LicenceInfo::Kind kind, double sr = 48000.0, int bs = 512)
{
    auto p = std::make_unique<APP>();
    p->licenceWatcher.reset();   // tests set the licence by hand
    hz::LicenceInfo li; li.kind = kind; li.email = "sam@example.com";
    p->setLicenceInfo (li);
    p->prepareToPlay (sr, bs);
    return p;
}

static void setP (APP& p, const char* id, float v) { p.setParam (id, v); }

static Settings techHouse()
{
    Settings s;
    s.lengthBars = 8; s.curveType = steps; s.startDiv = 4; s.endDiv = 32; s.curve = 0.5f;
    return s;
}

static std::vector<double> snareTimes (const Plan& p, bool rollOnly = true)
{
    std::vector<double> t;
    for (auto& e : p.events) if (e.slot == snare && (! rollOnly || (e.flags & evRoll))) t.push_back (e.ppq);
    return t;
}

static bool near (double a, double b, double tol = 1.0e-9) { return std::abs (a - b) <= tol; }

// ── A. Timing curves ─────────────────────────────────────────────────────────
static void planTests()
{
    std::printf ("\n== Roll timing curves ==\n");
    {
        Plan p; build (techHouse(), p);
        const auto t = snareTimes (p);
        bool ok = t.size() == 80;
        for (int i = 0; ok && i < 16; ++i) ok = near (t[(size_t) i], i);
        for (int i = 0; ok && i < 16; ++i) ok = near (t[(size_t) (16 + i)], 16 + 0.5 * i);
        for (int i = 0; ok && i < 16; ++i) ok = near (t[(size_t) (32 + i)], 24 + 0.25 * i);
        for (int i = 0; ok && i < 32; ++i) ok = near (t[(size_t) (48 + i)], 28 + 0.125 * i);
        expect (ok, "STEPS 8 bars 1/4>1/32: 16 quarters (bars 1-4), 16 eighths (5-6), 16 sixteenths (7), 32 32nds (8) = " + juce::String ((int) t.size()));
        expect (near (p.len, 32.0) && p.rollHits == 80, "length 8 bars = 32 quarters, 80 roll hits");
    }
    {
        auto s = techHouse(); s.curve = 0.0f;
        Plan p; build (s, p);
        expect (snareTimes (p).size() == 8 + 16 + 32 + 64, "CURVE 0 = even sections: 8 + 16 + 32 + 64 hits");
        s.curve = 1.0f; build (s, p);
        const auto t = snareTimes (p);
        expect (t.size() > 0 && t.size() < 80, "CURVE 100 = most time at the slow rate (" + juce::String ((int) t.size()) + " hits)");
    }
    {
        // every combination: first hit at 0, inside the roll, ascending, on the section grid, intervals never grow
        int bad = 0, combos = 0;
        for (int L : lengthChoices) for (int a : startChoices) for (int b : endChoices) for (float c : { 0.0f, 0.5f, 1.0f })
            for (int bpb : { 3, 4 })
            {
                Settings s; s.lengthBars = L; s.startDiv = a; s.endDiv = b; s.curve = c; s.beatsPerBar = bpb;
                Plan p; build (s, p); ++combos;
                const auto t = snareTimes (p);
                if (t.empty() || ! near (t[0], 0.0) || t.back() >= p.len) { ++bad; continue; }
                const double finest = 4.0 / std::max (a, b);
                for (size_t i = 1; i < t.size(); ++i)
                {
                    const double d = t[i] - t[i - 1];
                    if (d <= 0.0 || std::abs (std::round (t[i] / finest) * finest - t[i]) > 1.0e-9) { ++bad; break; }
                    if (i > 1 && d > (t[i - 1] - t[i - 2]) + 1.0e-9) { ++bad; break; }
                }
                if (! near (p.len, L * (double) bpb)) ++bad;
            }
        expect (bad == 0, "STEPS: " + juce::String (combos) + " length/rate/curve/time-signature combos all on grid, ascending, speeding up (" + juce::String (bad) + " bad)");
    }
    {
        Settings s = techHouse(); s.curveType = smooth;
        Plan p; build (s, p);
        const auto t = snareTimes (p);
        bool dec = true;
        for (size_t i = 2; i < t.size(); ++i) if (t[i] - t[i - 1] > t[i - 1] - t[i - 2] + 1.0e-9) dec = false;
        const double first = t[1] - t[0], last = t.back() - t[t.size() - 2];
        expect (dec, "SMOOTH: every gap shorter than the one before (" + juce::String ((int) t.size()) + " hits)");
        expect (std::abs (first - 1.0) < 0.06, "SMOOTH starts at 1/4 notes (first gap " + juce::String (first, 3) + " beats)");
        expect (std::abs (last - 0.125) < 0.02, "SMOOTH ends at 1/32 notes (last gap " + juce::String (last, 4) + " beats)");
        expect (t.back() < p.len && near (t[0], 0.0), "SMOOTH: first hit on the roll start, none on/after the drop");
        auto half = [] (const Settings& x) { Plan q; build (x, q); int n = 0; for (auto v : snareTimes (q)) n += v < q.len / 2 ? 1 : 0; return n; };
        Settings early = s; early.curve = 0.1f; Settings late = s; late.curve = 0.9f;
        expect (half (early) > half (late), "SMOOTH CURVE: low = speeds up early (" + juce::String (half (early)) + " hits in the first half), high = late (" + juce::String (half (late)) + ")");
        bool all = true;
        for (int L : lengthChoices) for (int a : startChoices) for (int b : endChoices)
        {
            Settings x; x.curveType = smooth; x.lengthBars = L; x.startDiv = a; x.endDiv = b;
            Plan q; build (x, q);
            const auto tt = snareTimes (q);
            if (tt.size() < 2 || tt.back() >= q.len || (int) q.events.size() > maxEvents) all = false;
        }
        expect (all, "SMOOTH: every length/start/end combo builds inside the roll and under the event cap");
    }
    {
        Settings s = techHouse(); s.fill = fillGap; s.fillLen = 1;
        Plan p; build (s, p);
        const auto t = snareTimes (p);
        expect (t.back() < 31.0 - 1.0e-9, "GAP 1 beat: no snare in the last beat (last hit " + juce::String (t.back(), 3) + ")");
        expect (p.gate (30.99) == 1.0f && p.gate (31.0) == 0.0f && p.gate (31.99) == 0.0f && p.gate (32.0) == 1.0f, "GAP gate closed exactly in [31, 32)");
        s.fillLen = 0; build (s, p);
        expect (p.gate (31.49) == 1.0f && p.gate (31.5) == 0.0f, "GAP 1/2 beat closes at 31.5");
        s.fillLen = 3; build (s, p);
        expect (near (p.fillStart, 28.0), "GAP 1 bar starts on bar 8");
    }
    {
        Settings s = techHouse(); s.fill = fillFlam; s.fillLen = 1; s.bpm = 120.0;
        Plan p; build (s, p);
        int mains = 0, graces = 0; bool spacing = true;
        for (auto& e : p.events)
        {
            if (e.slot != snare || e.ppq < 30.9) continue;
            if (e.flags & evGrace) { ++graces; const double d = 0.018 * 2.0; bool f = false; for (double m : { 31.0, 31.25, 31.5, 31.75 }) f |= near (e.ppq, m - d, 1.0e-9); spacing &= f; }
            else if (e.ppq >= 31.0) ++mains;
        }
        expect (mains == 4 && graces == 4 && spacing, "FLAM 1 beat: 4 sixteenth flams, grace notes 18 ms before (" + juce::String (mains) + "/" + juce::String (graces) + ")");
        s.fill = fillToms; s.fillLen = 2; build (s, p);
        std::vector<float> semis;
        for (auto& e : p.events) if (e.slot == fill) semis.push_back (e.semis);
        bool down = semis.size() == 8;
        for (size_t i = 1; down && i < semis.size(); ++i) down = semis[i] < semis[i - 1];
        expect (down, "TOM RUN 2 beats: 8 sixteenth toms, high to low");
        s.fill = fillReverse; s.fillLen = 1; build (s, p);
        int rev = 0; double at = -1; for (auto& e : p.events) if (e.flags & evReverse) { ++rev; at = e.ppq; }
        expect (rev == 1 && near (at, 31.0) && snareTimes (p).back() < 31.0, "REVERSE 1 beat: one reverse snare from beat 32, roll stops under it");
    }
    {
        Settings s = techHouse(); s.crash = true; s.kick = kickAround;
        Plan p; build (s, p);
        int before = 0, during = 0, after = 0, crashes = 0;
        for (auto& e : p.events)
        {
            if (e.slot == crash) crashes += near (e.ppq, 32.0) ? 1 : 100;
            if (e.slot != kick) continue;
            if (e.ppq < 0) ++before; else if (e.ppq < 32) ++during; else ++after;
        }
        expect (crashes == 1 && before == 16 && during == 0 && after == 16, "KICK OUT + BACK: 4 bars of 4/4 before, none in the roll, 4 bars from the drop; CRASH on the drop");
        s.kick = kickDrop; build (s, p);
        int k = 0; for (auto& e : p.events) if (e.slot == kick) k += near (e.ppq, 32.0) ? 1 : 100;
        expect (k == 1, "KICK DROP HIT: one kick on the drop");
    }
    {
        Settings s; s.lengthBars = 2; s.startDiv = 8; s.endDiv = 16; s.swing = 0.6f;
        Plan p; build (s, p);
        bool ok = true;
        for (auto t : snareTimes (p))
        {
            const double grid = t < 4.0 ? 0.5 : 0.25;
            const double j = std::floor (t / grid + 1.0e-9);
            const double off = t - j * grid;
            const bool odd = ((long) j) & 1;
            if (! near (off, odd ? 0.2 * grid : 0.0, 1.0e-6)) ok = false;
        }
        expect (ok, "SWING 60%: every second 1/8 and 1/16 hit late by 20% of a step");
    }
    {
        Settings s = techHouse(); s.pitch = 12.0f; s.velStartDb = -18.0f;
        Plan p; build (s, p);
        std::vector<const Event*> r; for (auto& e : p.events) if (e.flags & evRoll && e.slot == snare) r.push_back (&e);
        expect (near (r.front()->semis, 0.0, 1e-6) && r.back()->semis > 11.0f && r.back()->semis <= 12.0f, "PITCH 12: 0 st at the start, " + juce::String (r.back()->semis, 2) + " st on the last hit");
        const float g0 = juce::Decibels::gainToDecibels (r.front()->gain);
        expect (std::abs (g0 + 18.0f) < 0.6f, "VELOCITY: first hit at -18 dB (" + juce::String (g0, 2) + ")");
        float lastMax = -100.0f; bool rising = true;
        for (int bar = 0; bar < 8; ++bar)
        {
            float m = -100.0f;
            for (auto* e : r) if (e->ppq >= bar * 4 && e->ppq < bar * 4 + 4) m = juce::jmax (m, juce::Decibels::gainToDecibels (e->gain));
            if (m < lastMax - 0.01f) rising = false;
            lastMax = m;
        }
        expect (rising, "VELOCITY ramp: the loudest hit of every bar is at least as loud as the bar before");
    }
    {
        Settings a = techHouse(); a.bpm = 90.0; Settings b = a; b.bpm = 174.0;
        Plan pa, pb; build (a, pa); build (b, pb);
        bool same = snareTimes (pa) == snareTimes (pb);
        expect (same, "the roll's timing is in beats: identical at 90 and 174 bpm");
        Plan pc; Settings c = techHouse(); c.beatsPerBar = 3.0; build (c, pc);
        expect (near (pc.len, 24.0), "3/4: 8 bars = 24 quarters");
    }
    {
        Settings s; s.lengthBars = 16; s.startDiv = 2; s.endDiv = 64; s.curve = 0.0f; s.clap = true; s.kick = kickAround; s.crash = true;
        Plan p; build (s, p);
        s.curveType = smooth; Plan q; build (s, q);
        expect ((int) p.events.size() <= maxEvents && (int) q.events.size() <= maxEvents && p.events.size() > 500,
                "16 bars 1/2>1/64 + clap: " + juce::String ((int) p.events.size()) + " / " + juce::String ((int) q.events.size()) + " events, under the cap");
    }
}

// ── 1.1: triplets, roll voice, kick roll, kick in till fill ──────────────────
static void planTests11()
{
    std::printf ("\n== 1.1 roll features ==\n");
    {
        Settings s; s.lengthBars = 4; s.startDiv = 8; s.endDiv = 16; s.curve = 0.5f; s.triplet = tripletEnd;
        Plan p; build (s, p);
        const auto t = snareTimes (p);
        // 2 sections share 16 beats evenly: 8 beats of 1/8 (16 hits) then 8 beats of 1/16T (48 hits)
        bool ok = t.size() == 16 + 48;
        for (int i = 0; ok && i < 16; ++i) ok = near (t[(size_t) i], 0.5 * i);
        for (int i = 0; ok && i < 48; ++i) ok = near (t[(size_t) (16 + i)], 8.0 + i / 6.0, 1.0e-9);
        expect (ok, "TRIPLETS END: 1/8 then 1/16T (6 per beat) = " + juce::String ((int) t.size()) + " hits");
        s.triplet = tripletAll; build (s, p);
        const auto a = snareTimes (p);
        expect (a.size() == 24 + 48 && near (a[1], 1.0 / 3.0), "TRIPLETS ALL: 1/8T then 1/16T (" + juce::String ((int) a.size()) + " hits)");
        s.triplet = tripletEnd; s.swing = 0.62f; build (s, p);
        const auto w = snareTimes (p);
        expect (near (w[1], 0.62, 1.0e-6) && near (w[17], 8.0 + 1.0 / 6.0), "SWING moves the 1/8 part, never the triplets");
        // every combination stays ascending, speeding up, inside the roll
        int bad = 0;
        for (int L : lengthChoices) for (int a0 : startChoices) for (int b0 : endChoices) for (int tr : { 1, 2 }) for (int ct : { 0, 1 })
        {
            Settings x; x.lengthBars = L; x.startDiv = a0; x.endDiv = b0; x.triplet = tr; x.curveType = ct;
            Plan q; build (x, q);
            const auto tt = snareTimes (q);
            if (tt.empty() || ! near (tt[0], 0.0) || tt.back() >= q.len || (int) q.events.size() > maxEvents) { ++bad; continue; }
            for (size_t i = 2; i < tt.size(); ++i) if (tt[i] <= tt[i - 1] || tt[i] - tt[i - 1] > tt[i - 1] - tt[i - 2] + 1.0e-9) { ++bad; break; }
        }
        expect (bad == 0, "TRIPLETS: every length / rate / END-ALL / steps-smooth combo is ascending and speeds up (" + juce::String (bad) + " bad)");
    }
    {
        Settings s = techHouse(); s.voice = clap; s.clap = true;
        Plan p; build (s, p);
        int onClap = 0, onSnare = 0;
        for (auto& e : p.events) if (e.flags & evRoll) { onClap += e.slot == clap; onSnare += e.slot == snare; }
        expect (onClap == p.rollHits && onSnare == 0, "VOICE CLAP: the roll plays on the clap (no double layer): " + juce::String (onClap));
        s.voice = fill; build (s, p);
        int perc = 0; bool alt = true; int i = 0;
        for (auto& e : p.events) if ((e.flags & evRoll) && e.slot == fill) { ++perc; const float base = (float) (s.pitch * std::pow (e.ppq / p.len, 2.0)); alt &= std::abs (e.semis - (base - ((i++ & 1) ? 5.0f : 0.0f))) < 1.0e-4f; }
        expect (perc == p.rollHits && alt, "VOICE PERC: the roll plays on the FILL / TOM slot, high / low");
    }
    {
        Settings s = techHouse(); s.kickRoll = true; s.fill = fillGap; s.fillLen = 1;
        Plan p; build (s, p);
        std::vector<double> k;
        for (auto& e : p.events) if (e.slot == kick && (e.flags & evRoll)) k.push_back (e.ppq);
        bool ok = ! k.empty();
        for (size_t i = 1; ok && i < k.size(); ++i) ok = k[i] - k[i - 1] >= 0.25 - 1.0e-9;
        expect (ok && k.size() == 16 + 16 + 16 + 12, "KICK ROLL: doubles the roll up to 1/16 notes (" + juce::String ((int) k.size()) + " kicks), none in the gap");
        expect (k.back() < 31.0, "KICK ROLL stops for the gap");
    }
    {
        Settings s = techHouse(); s.kick = kickThrough; s.fill = fillGap; s.fillLen = 1;
        Plan p; build (s, p);
        int before = 0, during = 0, after = 0; double lastIn = -1;
        for (auto& e : p.events) if (e.slot == kick) { if (e.ppq < 0) ++before; else if (e.ppq < 32) { ++during; lastIn = e.ppq; } else ++after; }
        expect (before == 16 && during == 31 && after == 16 && near (lastIn, 30.0), "KICK IN TILL FILL: 4 bars before, through the roll till the 1-beat gap, back on the drop");
        s.fill = fillNone; build (s, p);
        during = 0; for (auto& e : p.events) if (e.slot == kick && e.ppq >= 0 && e.ppq < 32) ++during;
        expect (during == 28, "KICK IN TILL FILL, no fill: out for the last bar (" + juce::String (during) + ")");
    }
}

// ── Engine helpers ───────────────────────────────────────────────────────────
static SamplePtr impulseSample (double rate)
{
    juce::AudioBuffer<float> b (1, 2048); b.clear(); b.setSample (0, 0, 1.0f);
    return makeSample (b, rate, "impulse", {}, -1, true);
}

static SamplePtr sineSample (double rate, float hz, float seconds, float amp)
{
    const int n = (int) (rate * seconds);
    juce::AudioBuffer<float> b (2, n);
    for (int i = 0; i < n; ++i)
    {
        const float env = juce::jmin (1.0f, i / (float) (rate * 0.002)) * (1.0f - (float) i / n);
        const float v = amp * env * std::sin (juce::MathConstants<float>::twoPi * hz * i / (float) rate);
        b.setSample (0, i, v); b.setSample (1, i, v);
    }
    return makeSample (b, rate, "sine", {}, -1, true);
}

struct HostSim
{
    double sr = 48000.0, bpm = 120.0, ppq = 0.0;
    bool looping = false, splitAtLoop = false;
    double ls = 0.0, le = 0.0;
    std::vector<std::pair<int, double>> segments;   // (global sample, ppq at it) for every continuous run
};

// Plays `total` samples through the engine like a host would. Returns the left channel.
static std::vector<float> runHost (RollEngine& e, HostSim& h, int total, int block, std::vector<float>* right = nullptr,
                                   std::function<void (int, HostSim&)> beforeBlock = nullptr)
{
    std::vector<float> L ((size_t) total), R ((size_t) total);
    const double qps = h.bpm / 60.0 / h.sr;
    int done = 0;
    h.segments.clear();
    h.segments.push_back ({ 0, h.ppq });
    while (done < total)
    {
        if (beforeBlock) beforeBlock (done, h);
        int m = juce::jmin (block, total - done);
        if (h.looping && h.splitAtLoop && h.ppq + m * qps > h.le + 1e-12)
            m = juce::jmax (1, (int) std::ceil ((h.le - h.ppq) / qps - 1.0e-4));
        Transport t; t.playing = true; t.bpm = h.bpm; t.ppq = h.ppq; t.looping = h.looping; t.loopStart = h.ls; t.loopEnd = h.le;
        e.process (L.data() + done, R.data() + done, m, t);
        // advance like a host: first sample at/after loop end wraps
        double np = h.ppq + m * qps;
        if (h.looping && np >= h.le - 1.0e-9 * 0)
        {
            const int k = (int) std::ceil ((h.le - h.ppq) / qps - 1.0e-4);
            if (k <= m) { np = h.ls + (m - k) * qps + (h.ppq + k * qps - h.le); h.segments.push_back ({ done + k, h.ls + (h.ppq + k * qps - h.le) }); }
        }
        h.ppq = np;
        done += m;
    }
    if (right) *right = R;
    return L;
}

static std::vector<int> onsets (const std::vector<float>& x, float thr = 0.3f)
{
    std::vector<int> o;
    for (int i = 0; i < (int) x.size(); ++i)
        if (std::abs (x[(size_t) i]) > thr && (i == 0 || std::abs (x[(size_t) i - 1]) <= thr * 0.5f)) o.push_back (i);
    return o;
}

static EngineSettings plainSettings (int dropBar)
{
    EngineSettings s;
    s.plan = techHouse(); s.plan.velStartDb = 0.0f;
    s.dropBar = dropBar;
    return s;
}

// expected onset samples for the plan's snare events, given continuous runs of the timeline
static std::vector<int> expectedOnsets (const Plan& p, double anchor, const std::vector<std::pair<int, double>>& segs, int total, double qps)
{
    std::vector<int> out;
    for (size_t s = 0; s < segs.size(); ++s)
    {
        const int k0 = segs[s].first, k1 = s + 1 < segs.size() ? segs[s + 1].first : total;
        const double p0 = segs[s].second;
        for (auto& e : p.events)
        {
            if (e.slot != snare) continue;
            const int k = k0 + (int) std::ceil ((anchor + e.ppq - p0) / qps - 1.0e-4);
            if (anchor + e.ppq >= p0 - 1.0e-4 * qps && k >= k0 && k < k1) out.push_back (k);
        }
    }
    std::sort (out.begin(), out.end());
    return out;
}

// ── B-D. Sync, loops, jumps ──────────────────────────────────────────────────
static void syncTests()
{
    std::printf ("\n== Sample-accurate sync ==\n");
    const double sr = 48000.0, qps = 120.0 / 60.0 / sr;
    const int dropBar = 11;                                 // roll = bars 3-10, anchor ppq 8
    for (int block : { 1, 7, 32, 33, 480, 512, 4096 })
    {
        RollEngine e; e.prepare (sr, block);
        e.setSettings (plainSettings (dropBar));
        e.setSample (snare, impulseSample (sr));
        HostSim h; h.sr = sr; h.ppq = 7.0;                  // a beat before the roll
        const int total = (int) std::ceil ((26.0) / qps);   // through the drop
        auto L = runHost (e, h, total, block);
        const auto got = onsets (L);
        const auto want = expectedOnsets (e.getPlan(), 8.0, h.segments, total, qps);
        expect (got == want, "block " + juce::String (block) + ": " + juce::String ((int) got.size()) + " hits, every one on its exact sample (want " + juce::String ((int) want.size()) + ")");
    }
    {
        // the first hit lands exactly on the bar line sample
        RollEngine e; e.prepare (sr, 512); e.setSettings (plainSettings (dropBar)); e.setSample (snare, impulseSample (sr));
        HostSim h; h.sr = sr; h.ppq = 8.0 - 100 * qps;
        auto L = runHost (e, h, 4000, 512);
        const auto o = onsets (L);
        expect (! o.empty() && o[0] == 100, "first hit on the bar's first sample (sample " + juce::String (o.empty() ? -1 : o[0]) + ", want 100)");
    }

    std::printf ("\n== Cycle loops + jumps ==\n");
    for (bool split : { false, true })
        for (int block : { 64, 500, 512, 1024 })
        {
            RollEngine e; e.prepare (sr, block); e.setSettings (plainSettings (dropBar)); e.setSample (snare, impulseSample (sr));
            HostSim h; h.sr = sr; h.ppq = 35.0; h.looping = true; h.splitAtLoop = split; h.ls = 36.0; h.le = 40.0;   // the roll's last bar
            // start inside the loop region
            h.ppq = 36.0;
            const int total = (int) std::ceil (3 * 4.0 / qps) + 123;
            auto L = runHost (e, h, total, block);
            const auto got = onsets (L);
            const auto want = expectedOnsets (e.getPlan(), 8.0, h.segments, total, qps);
            if (got != want) { for (size_t i = 0; i < juce::jmax (got.size(), want.size()); ++i) { int a = i < got.size() ? got[i] : -1, b = i < want.size() ? want[i] : -1; if (a != b) std::printf ("   #%d got %d want %d\n", (int) i, a, b); }
                for (auto& sg : h.segments) std::printf ("   seg %d %.9f\n", sg.first, sg.second); }
            expect (got == want && got.size() >= 96, juce::String (split ? "host splits at the loop" : "loop end mid-block") + ", block " + juce::String (block)
                    + ": 3 passes of the last bar = " + juce::String ((int) got.size()) + " hits, none missed or doubled");
        }
    {
        // locate: jump back mid-roll, then forward
        RollEngine e; e.prepare (sr, 512); e.setSettings (plainSettings (dropBar)); e.setSample (snare, impulseSample (sr));
        HostSim h; h.sr = sr; h.ppq = 20.0;
        const int total = (int) (6.0 / qps);
        int jumps = 0;
        auto L = runHost (e, h, total, 512, nullptr, [&] (int done, HostSim& hs)
        {
            if (jumps == 0 && done >= (int) (2.0 / qps)) { hs.ppq = 12.3; hs.segments.push_back ({ done, 12.3 }); ++jumps; }
            else if (jumps == 1 && done >= (int) (4.0 / qps)) { hs.ppq = 30.0; hs.segments.push_back ({ done, 30.0 }); ++jumps; }
        });
        const auto got = onsets (L);
        const auto want = expectedOnsets (e.getPlan(), 8.0, h.segments, total, qps);
        expect (got == want && e.jumpsSeen == 2, "locate back + forward mid-roll: " + juce::String ((int) got.size()) + " hits all in place, 2 jumps seen");
    }
    {
        // a MIDI note starts the roll at its own sample
        RollEngine e; e.prepare (sr, 512);
        auto s = plainSettings (dropBar); s.trigger = midiNote; s.plan.lengthBars = 1;
        e.setSettings (s); e.setSample (snare, impulseSample (sr));
        std::vector<float> L (110000), R (110000);
        Transport t; t.playing = true; t.bpm = 120.0;
        const double startPpq = 3.0;   // a note exactly on beat 4, at sample 300 of a block
        int note = 300;
        for (int done = 0; done < 110000; done += 512)
        {
            const int m = juce::jmin (512, 110000 - done);
            t.ppq = startPpq - 300 * qps + done * qps;
            e.process (L.data() + done, R.data() + done, m, t, done == 0 ? &note : nullptr, done == 0 ? 1 : 0);
        }
        const auto o = onsets (L);
        expect (! o.empty() && o[0] == 300 && (int) o.size() == e.getPlan().rollHits, "MIDI NOTE: roll starts on the note's sample (" + juce::String (o.empty() ? -1 : o[0]) + "), all " + juce::String ((int) o.size()) + " hits");
    }
    {
        // AUDITION: plays the roll with the host stopped, looping
        RollEngine e; e.prepare (sr, 512);
        auto s = plainSettings (dropBar); s.plan.lengthBars = 1; e.setSettings (s); e.setSample (snare, impulseSample (sr));
        e.setAudition (true);
        Transport t; t.playing = false; t.bpm = 120.0;
        const int total = (int) ((1 + 1 + 2) * 4.0 / qps) * 2 + 10;
        std::vector<float> L ((size_t) total), R ((size_t) total);
        for (int done = 0; done < total; done += 512) e.process (L.data() + done, R.data() + done, juce::jmin (512, total - done), t);
        const auto o = onsets (L);
        expect ((int) o.size() == 2 * e.getPlan().rollHits, "AUDITION with the host stopped: two loops = " + juce::String ((int) o.size()) + " hits");
    }
}

// ── E. Clicks ────────────────────────────────────────────────────────────────
static double maxSecondDiff (const std::vector<float>& x, int from = 2)
{
    double m = 0.0;
    for (size_t i = (size_t) juce::jmax (2, from); i < x.size(); ++i) m = juce::jmax (m, (double) std::abs (x[i] - 2.0f * x[i - 1] + x[i - 2]));
    return m;
}

static void clickTests()
{
    std::printf ("\n== No clicks (sine probe: max second difference) ==\n");
    const double sr = 48000.0, qps = 126.0 / 60.0 / sr;
    auto setup = [&] (RollEngine& e, int fill)
    {
        EngineSettings s; s.plan = techHouse(); s.plan.crash = true; s.plan.kick = kickAround; s.plan.fill = fill; s.plan.fillLen = 1;
        s.plan.filter = 0.6f; s.plan.space = 0.4f; s.plan.width = 0.4f; s.plan.pitch = 5.0f; s.plan.clap = true;
        s.dropBar = 11;
        e.prepare (sr, 512); e.setSettings (s);
        e.setSample (snare, sineSample (sr, 330.0f, 0.4f, 0.2f));
        e.setSample (clap, sineSample (sr, 440.0f, 0.4f, 0.15f));
        e.setSample (crash, sineSample (sr, 200.0f, 2.5f, 0.3f));
        e.setSample (kick, sineSample (sr, 60.0f, 0.4f, 0.4f));
        e.setSample (fill, sineSample (sr, 150.0f, 0.4f, 0.3f));
    };
    // what a smooth stack of these sines alone gives: one voice's natural second difference
    const double natural = 0.4 * std::pow (juce::MathConstants<double>::twoPi * 440.0 / sr, 2.0) * 12.0;
    auto check = [&] (const juce::String& what, const std::vector<float>& L, const std::vector<float>& R)
    {
        const double d = juce::jmax (maxSecondDiff (L), maxSecondDiff (R));
        expect (d < 0.02, what + ": max 2nd difference " + juce::String (d, 5) + " (a click would be > 0.1; stacked sines alone ~" + juce::String (natural, 4) + ")");
    };
    for (int fill : { (int) fillGap, (int) fillReverse, (int) fillToms, (int) fillFlam })
    {
        RollEngine e; setup (e, fill);
        HostSim h; h.sr = sr; h.bpm = 126.0; h.ppq = 0.0;
        std::vector<float> R;
        auto L = runHost (e, h, (int) (50.0 / qps), 512, &R);
        check ("whole roll + " + juce::String (fillNames[fill]) + " + drop", L, R);
    }
    {
        RollEngine e; setup (e, fillGap);
        HostSim h; h.sr = sr; h.bpm = 126.0; h.ppq = 38.0; h.looping = true; h.ls = 38.0; h.le = 41.3;   // loop over the drop, crash ringing
        std::vector<float> R;
        auto L = runHost (e, h, (int) (14.0 / qps), 333, &R);
        check ("cycle loop across the drop (crash cut + picked up again)", L, R);
    }
    {
        RollEngine e; setup (e, fillGap);
        HostSim h; h.sr = sr; h.bpm = 126.0; h.ppq = 30.0;
        std::vector<float> R;
        int n = 0;
        auto L = runHost (e, h, (int) (8.0 / qps), 256, &R, [&] (int done, HostSim& hs)
        {
            if (done > (int) (1.3 / qps) && n == 0) { hs.ppq = 20.77; ++n; }
            else if (done > (int) (3.1 / qps) && n == 1) { hs.ppq = 33.4; ++n; }
            else if (done > (int) (5.0 / qps) && n == 2) { hs.ppq = 29.9; ++n; }
        });
        check ("locate jumps mid-roll, mid-crash, into the gap", L, R);
    }
    {
        // stop mid-roll, start again mid-crash
        RollEngine e; setup (e, fillGap);
        const int total = (int) (10.0 / qps);
        std::vector<float> L ((size_t) total), R ((size_t) total);
        Transport t; t.bpm = 126.0; double pos = 26.0;
        for (int done = 0; done < total; done += 512)
        {
            const int m = juce::jmin (512, total - done);
            t.playing = ! (done > total / 3 && done < total / 2);
            if (done >= total / 2 && done < total / 2 + 512) pos = 32.7;
            t.ppq = pos;
            e.process (L.data() + done, R.data() + done, m, t);
            if (t.playing) pos += m * qps;
        }
        check ("stop mid-roll, play again mid-crash", L, R);
    }
    {
        // voice stealing at 1/64 with long sounds
        RollEngine e; setup (e, fillNone);
        EngineSettings s; s.plan = techHouse(); s.plan.endDiv = 64; s.plan.curve = 0.0f; s.dropBar = 11;
        e.setSettings (s);
        e.setSample (snare, sineSample (sr, 330.0f, 1.5f, 0.05f));
        HostSim h; h.sr = sr; h.bpm = 126.0; h.ppq = 24.0;
        std::vector<float> R;
        auto L = runHost (e, h, (int) (10.0 / qps), 512, &R);
        check ("1/64 hits with 1.5 s sounds (voice limit fades the oldest)", L, R);
    }
}

// ── F-J. Processor ───────────────────────────────────────────────────────────
static double rms (const juce::AudioBuffer<float>& b)
{
    double s = 0.0; for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) s += b.getSample (c, i) * (double) b.getSample (c, i);
    return std::sqrt (s / juce::jmax (1, b.getNumSamples() * b.getNumChannels()));
}

static bool sameAudio (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumSamples() != b.getNumSamples()) return false;
    for (int c = 0; c < 2; ++c) for (int i = 0; i < a.getNumSamples(); ++i) if (std::abs (a.getSample (c, i) - b.getSample (c, i)) > 1.0e-7f) return false;
    return true;
}

static void processorTests (const juce::File& outDir)
{
    std::printf ("\n== Free / upgrade ==\n");
    {
        auto p = makeProc (hz::LicenceInfo::none);
        const auto e = p->effectiveSettings (false);
        expect (e.plan.pitch == 0 && e.plan.filter == 0 && e.plan.space == 0 && e.plan.width == 0 && e.plan.riser == 0,
                "free: no pitch / filter / space / width / riser");
        expect (! e.plan.clap && ! e.plan.crash && e.plan.kick == kickOff && e.plan.fill == fillNone, "free: no clap, crash, kick or fill");
        const auto r = p->rawSettings();
        expect (r.plan.crash && r.plan.kick == kickAround && r.plan.fill == fillGap && std::abs (r.plan.pitch - 3.0f) < 0.01f && std::abs (r.plan.velStartDb + 10.0f) < 0.01f, "free: the dials still hold the tech house values (saved, not played)");
        expect (p->licenceInfo.buttonText() == "UPGRADE", "free: licence button says UPGRADE");
        auto a = p->renderOffline (48000.0, 126.0, 0.0, 34.0, false);
        expect (p->step (snare, 1) == false && p->similar (snare) == false, "free: NEXT / SIMILAR need the upgrade");
        hz::LicenceInfo li; li.kind = hz::LicenceInfo::pro; p->setLicenceInfo (li);
        p->loadBuiltin (snare, 3);
        p->setLicenceInfo ({});
        auto b = p->renderOffline (48000.0, 126.0, 0.0, 34.0, false);
        expect (sameAudio (a, b), "free: another snare in the session still plays the built-in snare");
        p->applyStyle (2);
        expect (! ar::gate::style (2, false) && ar::gate::style (0, false), "free: only TECH HOUSE style; UK GARAGE locked");
        auto up = p->renderOffline (48000.0, 126.0, 0.0, 34.0, true);
        expect (! sameAudio (a, up) && rms (up) > 0.0, "upgrade: the same session plays differently (rises + extras + sound)");
    }

    std::printf ("\n== State ==\n");
    {
        auto p = makeProc (hz::LicenceInfo::pro);
        p->applyStyle (4);
        setP (*p, "dropBar", 65); setP (*p, "pitch", 9.5f); setP (*p, "trigger", 1);
        p->loadBuiltin (crash, 2); p->loadBuiltin (snare, 4);
        juce::MemoryBlock mb; p->getStateInformation (mb);
        auto q = makeProc (hz::LicenceInfo::none);
        q->setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true;
        for (auto* prm : p->getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
                if (auto* r2 = q->apvts.getParameter (r->getParameterID())) same &= std::abs (r->getValue() - r2->getValue()) < 1.0e-6f;
        expect (same, "every parameter comes back");
        expect (q->source (crash).builtin == 2 && q->source (snare).builtin == 4, "sounds come back (crash 3, snare 5)");
        // a missing file stays in the session
        auto f = outDir.getChildFile ("tmp-snare.wav");
        {
            juce::AudioBuffer<float> b (1, 4800); for (int i = 0; i < 4800; ++i) b.setSample (0, i, 0.5f * std::sin (i * 0.3f) * (1.0f - i / 4800.0f));
            juce::WavAudioFormat w; std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream()); os->setPosition (0); os->truncate();
            std::unique_ptr<juce::AudioFormatWriter> wr (w.createWriterFor (os.get(), 48000.0, 1, 16, {}, 0)); os.release(); wr->writeFromAudioSampleBuffer (b, 0, 4800);
        }
        expect (p->loadFile (snare, f), "load your own snare file");
        p->getStateInformation (mb);
        f.deleteFile();
        auto r = makeProc (hz::LicenceInfo::pro);
        r->setStateInformation (mb.getData(), (int) mb.getSize());
        expect (r->source (snare).path == f.getFullPathName() && r->current (snare) != nullptr, "missing file: kept in the session, built-in plays meanwhile");
    }
    hztest::runSavedSettingsTests<APP> ([] (APP& p) { p.applyStyle (3); p.setParam ("pitch", 14.0f); p.loadBuiltin (clap, 1); });

    std::printf ("\n== DRUM FINDER ==\n");
    {
        const auto shared = df::DrumLibrary::dataDir();
        std::printf ("  index folder (tests): %s\n", shared.getFullPathName().toRawUTF8());
        expect (shared.getFullPathName().endsWith ("finder-test"), "tests use a scratch index (AUTODRUMS_DATA_DIR)");
        // make a little sample folder from the built-ins
        auto lib = outDir.getChildFile ("finder-samples");
        lib.deleteRecursively(); lib.createDirectory();
        auto p = makeProc (hz::LicenceInfo::pro);
        auto writeSmp = [&] (int slot, int i, const juce::String& name)
        {
            p->loadBuiltin (slot, i);
            auto s = p->current (slot);
            juce::WavAudioFormat w; auto f = lib.getChildFile (name);
            std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
            std::unique_ptr<juce::AudioFormatWriter> wr (w.createWriterFor (os.get(), s->rate, 2, 16, {}, 0)); os.release();
            wr->writeFromAudioSampleBuffer (s->data, 0, s->data.getNumSamples());
        };
        writeSmp (snare, 0, "Snare A.wav"); writeSmp (snare, 1, "Snare B.wav"); writeSmp (snare, 2, "Snare C.wav");
        writeSmp (clap, 0, "Clap A.wav"); writeSmp (crash, 0, "Crash A.wav");
        p->loadBuiltin (snare, 0);
        p->library->addFolder (lib);
        p->library->waitUntilIdle (20000);
        hztest::pump (300);
        const auto st = p->library->status();
        expect (st.sounds == 5, "indexed 5 sounds (" + juce::String (st.sounds) + ")");
        auto bi = p->browseInfo (snare);
        expect (bi.total == 8 + 3 && bi.pos == 0, "snare slot browses 8 built-ins + 3 finder snares (" + juce::String (bi.total) + ")");
        juce::StringArray names;
        for (int i = 0; i < 11; ++i) { p->step (snare, 1); names.add (p->current (snare)->name); }
        expect (names[6] == "Crunch" && names[7] == "Snare A" && names[10] == "Garagey", "NEXT walks built-ins then DRUM FINDER, then wraps: " + names.joinIntoString (", "));
        p->step (snare, -1);
        expect (p->current (snare)->name == "Snare C", "PREV goes back (wraps to the last finder snare)");
        p->similar (snare);
        bi = p->browseInfo (snare);
        expect (bi.similar && bi.total == 4, "SIMILAR: a list of the other indexed sounds, nearest first (" + juce::String (bi.total) + ")");
        p->similar (snare);
        expect (! p->browseInfo (snare).similar, "SIMILAR again: back to every snare");
        p->library->removeFolder (lib.getFullPathName());
        p->library->waitUntilIdle (20000);
    }

    std::printf ("\n== Drag-out ==\n");
    {
        auto p = makeProc (hz::LicenceInfo::pro);
        p->applyStyle (0);
        auto dir = outDir.getChildFile ("drag");
        dir.deleteRecursively();
        const auto w = p->renderAudio (dir), m = p->renderMidi (dir);
        expect (w.existsAsFile() && w.getFileName().startsWith ("AutoRoll Tech House 8 bars"), "AUDIO: " + w.getFileName());
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (w));
        const double expectSec = (32.0 + 16.0) * 60.0 / p->hostBpm();
        expect (r != nullptr && std::abs (r->lengthInSamples / r->sampleRate - expectSec) < 0.01, "AUDIO is the roll + 4 drop bars long (" + juce::String (r ? r->lengthInSamples / r->sampleRate : 0.0, 2) + " s)");
        juce::MidiFile mf; juce::FileInputStream in (m); mf.readFrom (in);
        int notes = 0, snares = 0, crashes = 0;
        if (mf.getNumTracks() > 0) for (auto* ev : *mf.getTrack (0)) if (ev->message.isNoteOn()) { ++notes; snares += ev->message.getNoteNumber() == 38; crashes += ev->message.getNoteNumber() == 49; }
        expect (snares == 72 && crashes == 1 && notes == 72 + 1 + 16, "MIDI: 72 snares (the gap removes the last beat's 8), 1 crash, 16 kicks (" + juce::String (notes) + " notes)");
        auto f = makeProc (hz::LicenceInfo::none);
        expect (! f->renderAudio (dir).exists() && ! f->renderMidi (dir).exists(), "free: no drag-out");
    }
}

// ── Demos ────────────────────────────────────────────────────────────────────
static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
{
    f.deleteFile();
    juce::WavAudioFormat w;
    std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
    std::unique_ptr<juce::AudioFormatWriter> wr (w.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    os.release();
    wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static void demos (const juce::File& outDir)
{
    std::printf ("\n== Demos ==\n");
    struct D { const char* file; int style; float bpm; std::function<void (APP&)> tweak; double from; };
    const D list[] = {
        { "1 - Tech house roll into kick + crash drop.wav", 0, 126.0f, [] (APP& p) { p.setParam ("length", 2); }, -1.0 },
        { "2 - House roll with a gap.wav", 1, 124.0f, [] (APP& p) { p.setParam ("fill", fillGap); p.setParam ("fillLength", 1); }, -1.0 },
        { "3 - UK garage roll.wav", 2, 132.0f, [] (APP& p) { p.setParam ("kick", kickAfter); }, 0.0 },
    };
    for (auto& d : list)
    {
        auto p = makeProc (hz::LicenceInfo::pro, 44100.0);
        p->applyStyle (d.style);
        if (d.tweak) d.tweak (*p);
        const auto s = p->effectiveSettings (true);
        const double len = s.plan.lengthBars * 4.0;
        auto audio = p->renderOffline (44100.0, d.bpm, d.from * 4.0, len + 2 * 4.0, true);
        const float peak = juce::jmax (audio.getMagnitude (0, 0, audio.getNumSamples()), audio.getMagnitude (1, 0, audio.getNumSamples()));
        if (peak > 0.0f) audio.applyGain (juce::Decibels::decibelsToGain (-1.0f) / peak);   // demos peak at -1 dBFS
        // short fade at the very end (the drop bars ring on)
        const int fo = (int) (44100 * 0.25);
        for (int c = 0; c < 2; ++c) audio.applyGainRamp (c, audio.getNumSamples() - fo, fo, 1.0f, 0.0f);
        writeWav (outDir.getChildFile (d.file), audio, 44100.0);
        const double secs = audio.getNumSamples() / 44100.0;
        expect (secs < 15.0, juce::String (d.file) + ": " + juce::String (secs, 1) + " s (under 15 s), peak was " + juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dBFS");
    }
}

// ── UI snapshots ─────────────────────────────────────────────────────────────
static void snapshots (const juce::File& outDir)
{
    std::printf ("\n== UI snapshots ==\n");
    auto snap = [&] (const char* name, hz::LicenceInfo::Kind kind, std::function<void (APP&)> setup, std::function<void (AutoRollAudioProcessorEditor&)> ui = nullptr)
    {
        auto p = makeProc (kind);
        if (setup) setup (*p);
        // play a little through the roll so the playhead shows
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer mid;
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto* e = dynamic_cast<AutoRollAudioProcessorEditor*> (ed.get());
        p->audition = true;
        const int blocks = (int) (p->getEngine().getPlan().len > 0 ? 260 : 10);
        for (int i = 0; i < blocks; ++i) p->processBlock (buf, mid);
        if (auto* t = dynamic_cast<juce::Timer*> (ed.get())) for (int i = 0; i < 12; ++i) t->timerCallback();
        if (ui) ui (*e);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile (name); f.deleteFile();
        juce::FileOutputStream fo (f);
        juce::PNGImageFormat().writeImageToStream (img, fo);
        std::printf ("  %s\n", name);
    };
    snap ("ui-1-free.png", hz::LicenceInfo::none, nullptr);
    snap ("ui-2-tech-house.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (0); });
    snap ("ui-3-house.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (1); p.selectedSlot = 1; });
    snap ("ui-4-uk-garage.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (2); p.selectedSlot = 4; });
    snap ("ui-5-trance-build.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (3); });
    snap ("ui-6-hard-house-midi.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (4); p.setParam ("trigger", 1); });
    snap ("ui-7-upgrade-panel.png", hz::LicenceInfo::none, nullptr, [] (AutoRollAudioProcessorEditor& e) { e.openPro ("13 MORE STYLES ARE IN THE UPGRADE"); });
    snap ("ui-9-style-browser.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (5); }, [] (AutoRollAudioProcessorEditor& e) { e.showBrowser (true); });
    snap ("ui-10-style-browser-free.png", hz::LicenceInfo::none, nullptr, [] (AutoRollAudioProcessorEditor& e) { e.showBrowser (true); });
    snap ("ui-11-speed-garage.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (5); });
    snap ("ui-12-afro-house.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (11); p.selectedSlot = 4; });
    snap ("ui-13-big-room.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (13); p.selectedSlot = 3; });
    snap ("ui-14-jungle.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (9); });
    snap ("ui-15-techno.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (8); });
    snap ("ui-8-drum-finder.png", hz::LicenceInfo::pro, nullptr, [] (AutoRollAudioProcessorEditor& e)
    {
        hztest::clickButton (e, "DRUM FINDER");
    });
}

// ── Golden renders: the original 5 styles must render bit-identically forever (old sessions sound the same) ──
static juce::uint64 audioHash (const juce::AudioBuffer<float>& b)
{
    juce::uint64 h = 1469598103934665603ull;
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        const auto* d = reinterpret_cast<const juce::uint8*> (b.getReadPointer (c));
        for (size_t i = 0; i < (size_t) b.getNumSamples() * sizeof (float); ++i) { h ^= d[i]; h *= 1099511628211ull; }
    }
    return h ^ (juce::uint64) b.getNumSamples();
}

static juce::uint64 styleHash (int style, bool u)
{
    auto p = makeProc (u ? hz::LicenceInfo::pro : hz::LicenceInfo::none, 48000.0);
    p->applyStyle (style);
    const auto s = p->effectiveSettings (u);
    return audioHash (p->renderOffline (48000.0, styles[style].bpm, -16.0, s.plan.lengthBars * 4.0 + 8.0, u));
}

static const juce::uint64 goldenHashes[] = {   // AutoRoll 1.0.0 renders (arm64 test build), 2 Dec 2026
    0x745dbfb3d9286d25ull, 0xa6a0f1966e757764ull, 0x00a6600f2e698739ull, 0x2c04c8f4fc9dc812ull, 0x1c1f88b53a39cd8aull };
static const juce::uint64 goldenFree = 0xd9f71f60fe6d0593ull;

static void styleTests()
{
    std::printf ("\n== Styles (1.1) ==\n");
    expect (numStyles == 14 && numOriginalStyles == 5, "14 styles (5 from 1.0 + 9 new)");
    const char* orig[] = { "TECH HOUSE", "HOUSE", "UK GARAGE", "TRANCE BUILD", "HARD HOUSE" };
    bool order = true; for (int i = 0; i < 5; ++i) order &= juce::String (styles[i].name) == orig[i];
    expect (order, "the original 5 keep their indices 0-4 (sessions save the index)");
    {
        bool same = true; juce::String bad;
        for (int st = 0; st < 5; ++st) if (styleHash (st, true) != goldenHashes[st]) { same = false; bad << styles[st].name << " "; }
        expect (same, "the original 5 styles render bit-identically to 1.0.0 " + bad);
        expect (styleHash (0, false) == goldenFree, "the free TECH HOUSE render is bit-identical to 1.0.0");
    }
    {
        // distinct: every style's roll (hit times, voice, triplets, kick, fill, drop) is different from every other
        std::vector<juce::String> sig;
        for (int st = 0; st < numStyles; ++st)
        {
            auto p = makeProc (hz::LicenceInfo::pro);
            p->applyStyle (st);
            auto e = p->effectiveSettings (true);
            e.plan.bpm = styles[st].bpm;
            Plan q; build (e.plan, q);
            juce::String x;
            for (auto& ev : q.events) x << juce::String (ev.ppq, 4) << ":" << ev.slot << ":" << (int) ev.flags << " ";
            sig.push_back (x);
        }
        int dup = 0; juce::String pairs;
        for (int a = 0; a < numStyles; ++a) for (int b = a + 1; b < numStyles; ++b) if (sig[(size_t) a] == sig[(size_t) b]) { ++dup; pairs << styles[a].name << "=" << styles[b].name << " "; }
        expect (dup == 0, "all 14 styles have different onset patterns " + pairs);
        // near-twins differ in the ways that matter (swing / triplets, clap layer, pitch, gap, ladder, tempo)
        auto& h = styles[1]; auto& sg = styles[5]; auto& hh = styles[4];
        expect (sg.swing > 0.6f && sg.triplet == tripletEnd && h.swing == 0.5f && hh.swing == 0.5f, "SPEED GARAGE shuffles (62%) + triplet end; HOUSE / HARD HOUSE straight");
        expect (h.clap && hh.clap && ! sg.clap && h.pitch < sg.pitch && sg.pitch < hh.pitch, "clap: house + hard house layer it, speed garage doesn't; pitch rise house 0 < speed garage 2 < hard house 7");
        expect (h.bpm < sg.bpm && sg.bpm < hh.bpm, "tempo: house 124, speed garage 135, hard house 145");
    }
    {
        // every style plays (audio), all different renders
        std::set<juce::uint64> hashes; bool loud = true;
        for (int st = 0; st < numStyles; ++st)
        {
            auto p = makeProc (hz::LicenceInfo::pro, 48000.0);
            p->applyStyle (st);
            const auto e = p->effectiveSettings (true);
            auto a = p->renderOffline (48000.0, styles[st].bpm, -4.0, e.plan.lengthBars * 4.0 + 8.0, true);
            loud &= rms (a) > 1.0e-3;
            hashes.insert (audioHash (a));
        }
        expect (loud && (int) hashes.size() == numStyles, "every style renders audio, 14 different renders");
    }
    {
        auto p = makeProc (hz::LicenceInfo::pro);
        p->applyStyle (9);
        expect (p->source (snare).builtin == 5 && p->current (snare)->name == "Break", "JUNGLE / DNB loads the break snare");
        p->applyStyle (11);
        expect (p->source (fill).builtin == 3 && p->current (fill)->name == "Conga" && p->source (snare).builtin == 0, "AFRO HOUSE loads the conga (and the default snare back)");
        p->applyStyle (7);
        expect (p->current (clap)->name == "Hard" && (int) std::lround (p->param ("voice")) == 1 && p->param ("kickRoll") > 0.5f, "HARD DANCE: hard clap, rolls on the clap, kick roll");
        // your own sound stays put when you change style
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("autoroll-own-snare.wav");
        {
            juce::AudioBuffer<float> b (1, 4800); for (int i = 0; i < 4800; ++i) b.setSample (0, i, 0.5f * std::sin (i * 0.3f) * (1.0f - i / 4800.0f));
            juce::WavAudioFormat w; std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream()); os->setPosition (0); os->truncate();
            std::unique_ptr<juce::AudioFormatWriter> wr (w.createWriterFor (os.get(), 48000.0, 1, 16, {}, 0)); os.release(); wr->writeFromAudioSampleBuffer (b, 0, 4800);
        }
        p->loadFile (snare, f);
        p->applyStyle (9);
        expect (p->source (snare).path == f.getFullPathName(), "a snare of your own stays when the style changes");
        f.deleteFile();
    }
    {
        // free: only TECH HOUSE; the 1.1 features are locked like the other extras
        bool locked = true; for (int st = 1; st < numStyles; ++st) locked &= ! ar::gate::style (st, false);
        expect (locked && ar::gate::style (0, false), "free: TECH HOUSE only, the other 13 need the upgrade");
        auto p = makeProc (hz::LicenceInfo::none);
        p->applyStyle (13);
        const auto e = p->effectiveSettings (false);
        expect (e.plan.voice == snare && ! e.plan.kickRoll && e.plan.triplet == tripletOff, "free: no roll voice / kick roll / triplets (saved, not played)");
        expect (p->usesUpgradeSettings(), "a session with BIG ROOM settings shows the upgrade note when free");
    }
    {
        // state: a 1.1 style comes back exactly
        auto p = makeProc (hz::LicenceInfo::pro);
        p->applyStyle (5); p->setParam ("triplet", 2);
        juce::MemoryBlock mb; p->getStateInformation (mb);
        auto q = makeProc (hz::LicenceInfo::pro);
        q->setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true;
        for (auto* prm : p->getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
                if (auto* r2 = q->apvts.getParameter (r->getParameterID())) same &= std::abs (r->getValue() - r2->getValue()) < 1.0e-6f;
        expect (same && (int) std::lround (q->param ("style")) == 5 && q->source (snare).builtin == 4, "state: SPEED GARAGE + TRIPLETS ALL + its snare come back");
        expect (audioHash (p->renderOffline (48000.0, 135.0, -4.0, 40.0, true)) == audioHash (q->renderOffline (48000.0, 135.0, -4.0, 40.0, true)), "state: the reloaded session renders bit-identically");

        // a 1.0 session (no triplet / voice / kickRoll params, version 1.0.0) opens and sounds exactly the same
        for (int st = 0; st < 5; ++st)
        {
            auto o = makeProc (hz::LicenceInfo::pro);
            o->applyStyle (st);
            o->getStateInformation (mb);
            auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
            for (auto* id : { "triplet", "voice", "kickRoll" })
                for (auto* c = xml->getFirstChildElement(); c != nullptr; c = c->getNextElement())
                    if (c->getStringAttribute ("id") == id) { xml->removeChildElement (c, true); break; }
            xml->setAttribute ("version", "1.0.0");
            juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
            auto n = makeProc (hz::LicenceInfo::pro, 48000.0);
            n->applyStyle (13);   // something else first: the old session must replace it all
            n->setStateInformation (old.getData(), (int) old.getSize());
            const auto e = n->effectiveSettings (true);
            const auto h = audioHash (n->renderOffline (48000.0, styles[st].bpm, -16.0, e.plan.lengthBars * 4.0 + 8.0, true));
            expect (h == goldenHashes[st] && (int) std::lround (n->param ("style")) == st, juce::String ("a 1.0 session with ") + styles[st].name + " opens as " + styles[st].name + " and renders bit-identically");
        }
    }
}

// ── Style demos (TO CHECK): an 8-bar build into a 4-bar drop over a kick + bass bed ──
struct Bed { bool kick4; bool breakbeat; bool twoStep; };
static Bed bedFor (int st)
{
    const auto& s = styles[st];
    Bed b { false, false, false };
    if (s.kick == kickDrop) { if (s.group == groupBreaks) b.breakbeat = true; else b.twoStep = true; }
    else b.kick4 = s.kick == kickOff;
    return b;
}

static juce::AudioBuffer<float> styleDemo (int st, double rate)
{
    auto p = makeProc (hz::LicenceInfo::pro, rate);
    p->applyStyle (st);
    const auto e = p->effectiveSettings (true);
    const double bpm = styles[st].bpm, bar = 4.0, len = e.plan.lengthBars * bar;
    const double ctx = std::max (8.0 * bar, len);          // at least 8 bars of build (the roll sits at the end)
    const double from = len - ctx, to = len + 4.0 * bar;   // then 4 bars of drop
    auto a = p->renderOffline (rate, bpm, from, to, true);
    const double spq = rate * 60.0 / bpm;
    const auto bed = bedFor (st);
    const bool plugKickBefore = e.plan.kick == kickAround || e.plan.kick == kickThrough;
    // the bed: a sine kick where the plugin's own kick isn't playing, and a sub bass (offbeat 8ths; long notes for breaks)
    auto addKick = [&] (double rel, float g)
    {
        const int i0 = (int) std::lround ((rel - from) * spq);
        for (int i = 0; i < (int) (rate * 0.3) && i0 + i < a.getNumSamples(); ++i)
        {
            if (i0 + i < 0) continue;
            const double t = i / rate;
            const double ph = 2.0 * juce::MathConstants<double>::pi * (50.0 * t + (110.0 / 30.0) * (1.0 - std::exp (-30.0 * t)));
            const float v = g * 0.8f * (float) (std::sin (ph) * std::exp (-t * 9.0));
            a.addSample (0, i0 + i, v); a.addSample (1, i0 + i, v);
        }
    };
    const double leadStart = plugKickBefore ? -4.0 * bar : 0.0;
    for (double b = std::ceil (from); b < to; b += 1.0)
    {
        const bool preRoll = b < 0.0, inDrop = b >= len;
        if (preRoll && b < leadStart) addKick (b, 1.0f);                // groove before the plugin's own kick lead-in
        if (inDrop && bed.kick4) addKick (b, 1.0f);
    }
    for (double barStart = len; barStart < to; barStart += bar)
    {
        if (bed.breakbeat) { addKick (barStart, 1.0f); addKick (barStart + 2.5, 0.9f); }
        if (bed.twoStep)   { addKick (barStart, 1.0f); addKick (barStart + 2.75, 0.85f); }
    }
    if (bed.breakbeat || bed.twoStep) for (double b = std::ceil (from); b < std::min (0.0, to); b += bar) { addKick (b, 1.0f); addKick (b + (bed.breakbeat ? 2.5 : 2.75), 0.85f); }
    // sub bass: out during the roll (it comes back on the drop)
    const double notes[] = { 43.65, 43.65, 49.0, 38.89 };   // F1 F1 G1 D#1
    for (int i = 0; i < a.getNumSamples(); ++i)
    {
        const double rel = from + i / spq;
        if (rel >= 0.0 && rel < len) continue;
        const int barIdx = (int) std::floor ((rel - from) / bar);
        const double f = notes[barIdx & 3];
        const double inBeat = rel - std::floor (rel);
        double env;
        if (bed.breakbeat) env = 0.9;                                          // rolling sub
        else env = inBeat >= 0.5 ? std::exp (-(inBeat - 0.5) * 3.0) : 0.0;    // offbeat 8th bass
        if (env <= 0.0) continue;
        const double t = i / rate;
        float v = (float) (0.32 * env * std::sin (2.0 * juce::MathConstants<double>::pi * f * t));
        const double edge = std::min (inBeat < 0.5 ? 1.0 : (inBeat - 0.5) * spq / 200.0, 1.0);
        v *= (float) edge;
        a.addSample (0, i, v); a.addSample (1, i, v);
    }
    const float peak = juce::jmax (a.getMagnitude (0, 0, a.getNumSamples()), a.getMagnitude (1, 0, a.getNumSamples()));
    if (peak > 0.0f) a.applyGain (juce::Decibels::decibelsToGain (-1.0f) / peak);
    const int fo = (int) (rate * 0.25);
    for (int c = 0; c < 2; ++c) a.applyGainRamp (c, a.getNumSamples() - fo, fo, 1.0f, 0.0f);
    return a;
}

static void styleDemos (const juce::File& dir)
{
    std::printf ("\n== Style demos -> %s ==\n", dir.getFullPathName().toRawUTF8());
    dir.createDirectory();
    const double rate = 44100.0;
    for (int st = 0; st < numStyles; ++st)
    {
        auto a = styleDemo (st, rate);
        juce::String n = juce::String (st + 1).paddedLeft ('0', 2) + " - " + juce::String (styles[st].name).replace ("/", "-").replace ("  ", " ")
                       + " (" + juce::String (juce::roundToInt (styles[st].bpm)) + " BPM).wav";
        writeWav (dir.getChildFile (n), a, rate);
        std::printf ("  %s  %.1f s\n", n.toRawUTF8(), a.getNumSamples() / rate);
    }
    auto chain = [&] (std::initializer_list<int> list, const juce::String& name)
    {
        juce::AudioBuffer<float> all (2, 0);
        for (int st : list)
        {
            auto a = styleDemo (st, rate);
            const int at = all.getNumSamples(), gap = (int) (rate * 1.0);
            all.setSize (2, at + a.getNumSamples() + gap, true, true);
            for (int c = 0; c < 2; ++c) { all.copyFrom (c, at, a, c, 0, a.getNumSamples()); all.clear (c, at + a.getNumSamples(), gap); }
        }
        writeWav (dir.getChildFile (name), all, rate);
        std::printf ("  %s  %.1f s\n", name.toRawUTF8(), all.getNumSamples() / rate);
    };
    chain ({ 1, 5, 4 }, "00 - NEAR TWINS - House then Speed Garage then Hard House.wav");
    chain ({ 2, 5, 6 }, "00 - NEAR TWINS 2 - UK Garage then Speed Garage then Bassline.wav");
}

// ── CPU ──────────────────────────────────────────────────────────────────────
static void cpuTest()
{
    std::printf ("\n== CPU ==\n");
    auto p = makeProc (hz::LicenceInfo::pro, 48000.0, 128);
    p->applyStyle (3);
    p->setParam ("length", 4); p->setParam ("endRate", 3); p->setParam ("clap", 1); p->setParam ("riser", 100);
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    auto a = p->renderOffline (48000.0, 138.0, -8.0, 72.0, true);
    const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
    const double secs = a.getNumSamples() / 48000.0;
    expect (ms < secs * 1000.0 * 0.05, "trance 16 bars to 1/64 + clap + riser + everything: " + juce::String (100.0 * ms / (secs * 1000.0), 2) + "% of real time (under 5%)");
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: AutoRollTest <outdir> [quick] | ui <outdir> | demos <outdir>\n"); return 2; }
    const juce::String mode (argv[1]);
    const bool sub = mode == "ui" || mode == "demos" || mode == "styles" || mode == "golden";
    const juce::File outDir (sub ? juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : ".")
                                 : juce::File::getCurrentWorkingDirectory().getChildFile (mode));
    outDir.createDirectory();
    const auto finderDir = outDir.getChildFile ("finder-test");
    finderDir.deleteRecursively();
    setenv ("AUTODRUMS_DATA_DIR", finderDir.getFullPathName().toRawUTF8(), 1);   // never touch the real AutoDrums index in tests

    if (mode == "ui") { snapshots (outDir); return 0; }
    if (mode == "dbg")
    {
        auto p = makeProc (hz::LicenceInfo::pro, 44100.0);
        p->applyStyle (0);
        auto a = p->renderOffline (44100.0, 126.0, -1.0, 34.0, true);
        const double spq = 44100.0 * 60.0 / 126.0;
        for (double b : { -0.5, 0.0, 8.0, 16.0, 24.0, 28.0, 31.0, 32.0 })
        {
            const int i0 = (int) ((b + 1.0) * spq); const int n = (int) (spq * 0.5);
            std::printf ("beat %5.1f peak %.3f\n", b, a.getMagnitude (0, i0, juce::jmin (n, a.getNumSamples() - i0)));
        }
        std::printf ("snare data peak %.3f kick %.3f\n", p->current (snare)->data.getMagnitude (0, 0, p->current (snare)->data.getNumSamples()), p->current (kick)->data.getMagnitude (0, 0, p->current (kick)->data.getNumSamples()));
        return 0;
    }
    if (mode == "golden")
    {
        for (int st = 0; st < 5; ++st) std::printf ("style %d: 0x%016llxull\n", st, (unsigned long long) styleHash (st, true));
        std::printf ("free tech house: 0x%016llxull\n", (unsigned long long) styleHash (0, false));
        return 0;
    }
    if (mode == "styles") { styleDemos (outDir); return 0; }
    if (mode == "demos") { demos (outDir); return hztest::failures == 0 ? 0 : 1; }

    planTests();
    planTests11();
    syncTests();
    clickTests();
    processorTests (outDir);
    styleTests();
    demos (outDir);
    cpuTest();
    if (argc < 3 || juce::String (argv[2]) != "quick") snapshots (outDir);
    if (hztest::env ("HZ_KEY_PRO").isNotEmpty())
        hztest::runLicenceTests<APP> ("autoroll", [] (APP& p) { return p.unlocked.load(); });
    else
        std::printf ("\nLICENCE TESTS skipped (no HZ_KEY_* test keys / HZ_TEST_SERVER in the environment)\n");

    std::printf ("\n%s: %d failure(s)\n", hztest::failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", hztest::failures);
    return hztest::failures == 0 ? 0 : 1;
}
