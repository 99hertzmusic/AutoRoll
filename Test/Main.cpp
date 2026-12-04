// AutoRoll offline tests (not shipped).
//   AutoRollTest <outdir> [quick]     every test; demos, UI snapshots and the drag-out files go to <outdir>
//   AutoRollTest ui <outdir>          UI snapshots only
//   AutoRollTest demos <outdir>       the demo WAVs only
//   AutoRollTest edit <outdir>        1.3: the note editor tests only (+ the edited / trimmed review WAVs)
//   AutoRollTest styles <outdir>      1.1: every style as an 8-bar build into a drop (+ the near-twins back to back)
//   AutoRollTest golden               prints the original 5 styles' render hashes (goldenHashes)
//   AutoRollTest render <style> <bpm> <bars> <out.wav>   one style's build (at least <bars>) into the drop + 2 bars
//   AutoRollTest t15 <outdir>        1.5: bar fills, RANDOM / NEW ROLL, RANDOM SOUNDS, presets, riser lane (Test/Tests15.h)
//   AutoRollTest quality             1.5: 30 NEW ROLLs per style against the real-build stats (pass rate per style)
//   AutoRollTest review15 <outdir>   1.5: one WAV per preset, the reference renders, 3 NEW ROLLs per main genre
//   AutoRollTest ui15 <outdir>       1.5: the RANDOM / NEW ROLL / presets / riser lane snapshots
//   AutoRollTest ui <outdir>          (also writes ui-8-drum-finder*.png: DRUM FINDER open on a slot)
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
    hz::LicenceInfo li; li.kind = kind; li.email = std::getenv ("AR_NO_EMAIL") ? "" : "sam@example.com";   // AR_NO_EMAIL=1: page shots with no email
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
        Settings s = techHouse(); s.crash = true; s.kick = kickOff;
        Plan p; build (s, p);
        int crashes = 0, kicks = 0;
        for (auto& e : p.events) { if (e.slot == crash) crashes += near (e.ppq, 32.0) ? 1 : 100; kicks += e.slot == kick; }
        expect (crashes == 1 && kicks == 0, "CRASH on the drop, KICK OFF: no kick at all");
        s.kick = kickDrop; build (s, p);
        int k = 0; for (auto& e : p.events) if (e.slot == kick) k += near (e.ppq, 32.0) ? 1 : 100;
        expect (k == 1, "KICK DROP HIT: one kick on the drop, nothing after it");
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
        Settings s; s.lengthBars = 16; s.startDiv = 2; s.endDiv = 64; s.curve = 0.0f; s.clap = true; s.kick = kickRollEnd; s.crash = true; s.crashBuild = 2;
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
        expect (ok && k.size() == 16 + 16 + 12, "KICK FOLLOWS THE ROLL: doubles it from 1/8 up to 1/16 notes, never under the 1/4 part (" + juce::String ((int) k.size()) + " kicks), none in the gap");
        expect (k.back() < 31.0, "KICK ROLL stops for the gap");
    }
}

// ── 1.2: no 4/4 kick, kick roll, 1/4 crashes, FEEL, low-pass opening, hard house ─
// The longest run of kicks exactly one beat apart (a 4/4 pattern = 4 or more in a row).
static int longestQuarterRun (const std::vector<double>& k)
{
    int best = k.empty() ? 0 : 1, run = 1;
    for (size_t i = 1; i < k.size(); ++i) { run = std::abs (k[i] - k[i - 1] - 1.0) < 1.0e-6 ? run + 1 : 1; best = std::max (best, run); }
    return best;
}

static void planTests12()
{
    std::printf ("\n== 1.2: no 4/4 kick, kick roll, crashes, feel, filter ==\n");
    {
        // every kick mode x fill x length x KICK ROLL length x follow-the-roll: no kick after the drop (but the one DROP
        // HIT), none before the roll, never 4 kicks in a row a beat apart
        int bad = 0; juce::String why;
        for (int km = 0; km < numKickModes; ++km) for (int f = 0; f < 5; ++f) for (int L : lengthChoices) for (int kb : { 1, 2, 4 }) for (bool follow : { false, true })
        {
            Settings x = techHouse(); x.kick = km; x.fill = f; x.lengthBars = L; x.kickRollBars = kb; x.kickRoll = follow; x.crash = true; x.crashBuild = 2;
            Plan q; build (x, q);
            std::vector<double> k; int after = 0, before = 0;
            for (auto& e : q.events) if (e.slot == kick) { k.push_back (e.ppq); after += e.ppq > q.len + 1.0e-9 || (near (e.ppq, q.len) && ! (km == kickDrop || km == kickRollHit)); before += e.ppq < 0.0; }
            if (after || before || longestQuarterRun (k) >= 4) { ++bad; why = juce::String (kickNames[km]) + " fill " + juce::String (f) + " " + juce::String (L) + " bars"; }
            if (q.last > q.len + 2 * x.beatsPerBar + 1.0e-9 || q.first < 0.0) ++bad;
        }
        expect (bad == 0, "NO 4/4 KICK: every kick mode / fill / length: nothing after the drop but one DROP HIT, nothing before the roll, never 4 kicks a beat apart (" + juce::String (bad) + " bad " + why + ")");
    }
    {
        // TECH HOUSE kick roll: 1/8 from 2 bars before the drop, 1/16 for the last 2 beats, nothing before or after
        Settings s = techHouse(); s.kick = kickRollEnd; s.kickRollBars = 2;
        Plan p; build (s, p);
        std::vector<double> k; for (auto& e : p.events) if (e.slot == kick) k.push_back (e.ppq);
        bool ok = k.size() == 12 + 8 && near (k.front(), 24.0);
        for (size_t i = 0; ok && i < 12; ++i) ok = near (k[i], 24.0 + 0.5 * (double) i);
        for (size_t i = 0; ok && i < 8; ++i) ok = near (k[12 + i], 30.0 + 0.25 * (double) i);
        expect (ok, "KICK ROLL 2 bars: 12 x 1/8 from beat 25, then 8 x 1/16 over the last 2 beats (" + juce::String ((int) k.size()) + " kicks)");
        bool louder = true; for (size_t i = 2; i < k.size(); i += 2) { float g0 = 0, g1 = 0; for (auto& e : p.events) if (e.slot == kick) { if (near (e.ppq, k[i - 2])) g0 = e.gain; if (near (e.ppq, k[i])) g1 = e.gain; } louder &= g1 >= g0; }
        expect (louder, "KICK ROLL rises with the roll");
        s.kickRollBars = 1; build (s, p);
        k.clear(); for (auto& e : p.events) if (e.slot == kick) k.push_back (e.ppq);
        expect (k.size() == 4 + 8 && near (k.front(), 28.0) && near (k[4], 30.0), "KICK ROLL 1 bar: 1/8 on beats 29-30, 1/16 on 31-32");
        s.kickRollBars = 2; s.kick = kickRollHit; build (s, p);
        int drop = 0; for (auto& e : p.events) if (e.slot == kick && near (e.ppq, 32.0)) ++drop;
        expect (drop == 1, "ROLL + HIT: the same roll, then one kick on the drop");
        s.kick = kickRollEnd; s.fill = fillGap; s.fillLen = 1; build (s, p);
        double lastK = 0; for (auto& e : p.events) if (e.slot == kick) lastK = e.ppq;
        expect (lastK < 31.0, "KICK ROLL stops for a GAP");
    }
    {
        // the TECH HOUSE style as Sam described it: snare steps up, kick roll near the end at 1/8 then 1/16, crash on the 1/4
        auto p = std::make_unique<AutoRollAudioProcessor>();
        p->licenceWatcher.reset();
        hz::LicenceInfo li; li.kind = hz::LicenceInfo::pro; p->setLicenceInfo (li);
        p->applyStyle (0);
        auto e = p->effectiveSettings (true); e.plan.bpm = 126.0;
        Plan q; build (e.plan, q);
        std::vector<double> k, cr, sn;
        for (auto& ev : q.events) { if (ev.slot == kick) k.push_back (ev.ppq); if (ev.slot == crash) cr.push_back (ev.ppq); if (ev.flags & evRoll && ev.slot == snare) sn.push_back (ev.ppq); }
        std::set<double> gaps; for (size_t i = 1; i < sn.size(); ++i) gaps.insert (std::round ((sn[i] - sn[i - 1]) * 1000.0) / 1000.0);
        expect (gaps.size() == 3 && gaps.count (0.5) && gaps.count (0.25) && gaps.count (0.125), "TECH HOUSE snare steps: 1/8, 1/16, 1/32");
        expect (! k.empty() && near (k.front(), q.len - 8.0) && near (k[1] - k[0], 0.5) && near (k.back(), q.len - 0.25) && near (k.back() - k[k.size() - 2], 0.25),
                "TECH HOUSE kick roll: in 2 bars before the drop at 1/8, 1/16 at the end, last kick 1/16 before the drop");
        bool quarters = true; int inLast2 = 0;
        for (double t : cr) if (t >= q.len - 8.0 - 1.0e-9 && t < q.len) { ++inLast2; quarters &= near (t, std::round (t)); }
        expect (inLast2 == 8 && quarters && near (cr.back(), q.len), "TECH HOUSE crash on every 1/4 for the last 2 bars (8), and on the drop");
        int afterDrop = 0; for (double t : k) afterDrop += t >= q.len - 1.0e-9;
        expect (afterDrop == 0, "TECH HOUSE: no kick on or after the drop");
    }
    {
        // HARD HOUSE as Sam described it: a 1/16 snare from the start (no speed steps), velocity that goes up and down
        // while the level rises, coming up out of a filter
        auto p = std::make_unique<AutoRollAudioProcessor>();
        p->licenceWatcher.reset();
        hz::LicenceInfo li; li.kind = hz::LicenceInfo::pro; p->setLicenceInfo (li);
        p->applyStyle (4);
        auto e = p->effectiveSettings (true); e.plan.bpm = 145.0;
        Plan q; build (e.plan, q);
        std::vector<double> t; std::vector<float> db;
        for (auto& ev : q.events) if ((ev.flags & evRoll) && ev.slot == snare) { t.push_back (ev.ppq); db.push_back (juce::Decibels::gainToDecibels (ev.gain)); }
        bool even = t.size() == 128;
        for (size_t i = 0; even && i < t.size(); ++i) even = near (t[i], 0.25 * (double) i, 1.0e-9);
        expect (even, "HARD HOUSE: 1/16 from the first hit to the drop, 8 bars = 128 hits, no steps (" + juce::String ((int) t.size()) + ")");
        // up and down: many direction changes; but each bar louder on average than the one before
        int turns = 0; for (size_t i = 2; i < db.size(); ++i) turns += (db[i] - db[i - 1]) * (db[i - 1] - db[i - 2]) < 0.0f;
        bool rising = true; float prev = -1000.0f;
        for (int b = 0; b < 8; ++b) { float m = 0; for (int i = 0; i < 16; ++i) m += db[(size_t) (b * 16 + i)]; m /= 16.0f; rising &= m > prev; prev = m; }
        float lo = 0, hi = -100; for (int i = 16; i < 32; ++i) { lo = std::min (lo, db[(size_t) i]); hi = std::max (hi, db[(size_t) i]); }
        expect (turns > 60 && rising && hi - lo > 4.0f, "HARD HOUSE velocity goes up and down (" + juce::String (turns) + " turns, " + juce::String (hi - lo, 1) + " dB in bar 2) and every bar is louder than the last");
        bool opens = q.s.filterMode == filterLowPass;
        float last = 0.0f;
        for (int i = 0; i <= 32 && opens; ++i) { const float hz = q.lowPassHz (q.len * i / 32.0 - (i == 32 ? 1.0e-6 : 0.0)); opens = hz >= last; last = hz; }
        expect (opens && q.lowPassHz (0.0) < 400.0f && q.lowPassHz (q.len - 1.0e-6) > 19000.0f && q.lowPassHz (q.len) >= 20000.0f,
                "HARD HOUSE filter rises: a low-pass from " + juce::String (q.lowPassHz (0.0), 0) + " Hz opening to 20 kHz at the drop");
        int kicks = 0; for (auto& ev : q.events) kicks += ev.slot == kick;
        expect (kicks == 0, "HARD HOUSE: just the snare (no kick)");
    }
    {
        // FEEL: RAMP is 1.1's smooth ramp; ACCENTS puts the beat loudest; all stay under the drop's 0 dB
        Settings s; s.lengthBars = 2; s.startDiv = 16; s.endDiv = 16; s.velStartDb = -12.0f;
        Plan r; build (s, r);
        s.velShape = velAccents; Plan a; build (s, a);
        bool rampMono = true; for (size_t i = 1; i < r.events.size(); ++i) rampMono &= r.events[i].gain >= r.events[i - 1].gain;
        bool beatLoud = true, under = true;
        for (size_t i = 0; i + 3 < a.events.size(); i += 4) { beatLoud &= a.events[i].gain > a.events[i + 1].gain && a.events[i].gain > a.events[i + 3].gain; }
        for (auto& e : a.events) under &= e.gain <= 1.0f;
        expect (rampMono && beatLoud && under, "FEEL: RAMP only rises; ACCENTS: the hit on each beat is loudest; never over full level");
    }
    {
        // 1/4 crashes: on the beats of the last bar (or 2), none in a gap, and only with CRASH on
        Settings s = techHouse(); s.crash = true; s.crashBuild = 1;
        Plan p; build (s, p);
        std::vector<double> c; for (auto& e : p.events) if (e.slot == crash) c.push_back (e.ppq);
        expect (c.size() == 4 + 2 + 1 && near (c[2], 28.0) && near (c[5], 31.0) && near (c.back(), 32.0), "1/4 CRASH 1 bar: one a bar before, every beat of the last bar, then the drop");
        s.crash = false; build (s, p);
        int n = 0; for (auto& e : p.events) n += e.slot == crash;
        expect (n == 0, "CRASH off: no 1/4 crashes either");
    }
    {
        // BUILD (hard house kick): sparse kicks that come closer, never a groove
        Settings s = techHouse(); s.kick = kickBuild;
        Plan p; build (s, p);
        std::vector<double> k; for (auto& e : p.events) if (e.slot == kick) k.push_back (e.ppq);
        const std::vector<double> want { 0.0, 8.0, 16.0, 20.0, 24.0, 26.0, 28.0, 29.0, 30.0, 30.5, 31.0, 31.5 };
        bool ok = k.size() == want.size(); for (size_t i = 0; ok && i < k.size(); ++i) ok = near (k[i], want[i]);
        expect (ok && longestQuarterRun (k) < 4, "KICK BUILD: every 2 bars, every bar, half notes, then 1/4 + 1/8 into the drop (" + juce::String ((int) k.size()) + " kicks)");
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
        EngineSettings s; s.plan = techHouse(); s.plan.crash = true; s.plan.crashBuild = 2; s.plan.kick = kickRollEnd; s.plan.fill = fill; s.plan.fillLen = 1;
        s.plan.filterMode = fill % 2 ? filterLowPass : filterHighPass; s.plan.filter = 0.7f; s.plan.velShape = fill % 3;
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
        expect (r.plan.crash && r.plan.kick == kickRollEnd && r.plan.crashBuild == 2 && r.plan.fill == fillNone && r.plan.filterMode == filterLowPass && std::abs (r.plan.velStartDb + 12.0f) < 0.01f, "free: the dials still hold the tech house values (saved, not played)");
        expect (e.plan.crashBuild == 0 && e.plan.filterMode == filterHighPass && e.plan.velShape == velAccents, "free: no 1/4 crashes or low-pass; the FEEL (accents) is free");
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
        const double expectSec = (32.0 + 8.0) * 60.0 / p->hostBpm();
        expect (r != nullptr && std::abs (r->lengthInSamples / r->sampleRate - expectSec) < 0.01, "AUDIO is the roll + 2 bars for the crash to ring (" + juce::String (r ? r->lengthInSamples / r->sampleRate : 0.0, 2) + " s)");
        juce::MidiFile mf; juce::FileInputStream in (m); mf.readFrom (in);
        int notes = 0, snares = 0, crashes = 0, kicks = 0;
        if (mf.getNumTracks() > 0) for (auto* ev : *mf.getTrack (0)) if (ev->message.isNoteOn()) { ++notes; snares += ev->message.getNoteNumber() == 38; crashes += ev->message.getNoteNumber() == 49; kicks += ev->message.getNoteNumber() == 36; }
        const auto& pl = p->uiPlan();
        expect (snares == pl.rollHits && crashes == 2 + 8 + 1 && kicks == 12 + 8 && notes == snares + crashes + kicks,
                "MIDI: " + juce::String (snares) + " snares, 11 crashes (2 bars, 8 quarters, the drop), 20 kicks (the kick roll) = " + juce::String (notes) + " notes");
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
        { "1 - Tech house roll with a kick roll and 1-4 crashes.wav", 0, 126.0f, [] (APP& p) { p.setParam ("length", 2); p.setParam ("kickRollBars", 0); p.setParam ("crashBuild", 1); }, -1.0 },
        { "2 - House roll with a gap.wav", 1, 124.0f, [] (APP& p) { p.setParam ("fill", fillGap); p.setParam ("fillLength", 1); }, -1.0 },
        { "3 - UK garage roll.wav", 2, 132.0f, [] (APP& p) { p.setParam ("kick", kickDrop); }, 0.0 },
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

// ── 1.3 NOTE EDITOR ──────────────────────────────────────────────────────────
static std::vector<Event> laneOf (const Plan& p, int slot)
{
    std::vector<Event> v;
    for (auto& e : p.events) if (e.slot == slot) v.push_back (e);
    return v;
}
static bool hasHit (const Plan& p, int slot, double t) { for (auto& e : p.events) if (e.slot == slot && std::abs (e.ppq - t) < 1.0e-6) return true; return false; }
static const Event* hitAt (const Plan& p, int slot, double t) { for (auto& e : p.events) if (e.slot == slot && std::abs (e.ppq - t) < 1.0e-6) return &e; return nullptr; }
// first sample where two renders differ
static int firstDiff (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    const int n = juce::jmin (a.getNumSamples(), b.getNumSamples());
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < 2; ++c) if (std::abs (a.getSample (c, i) - b.getSample (c, i)) > 1.0e-6f) return i;
    return -1;
}
static double rmsRange (const juce::AudioBuffer<float>& b, int from, int to)
{
    double s = 0.0; int n = 0;
    for (int c = 0; c < 2; ++c) for (int i = juce::jmax (0, from); i < juce::jmin (to, b.getNumSamples()); ++i) { s += b.getSample (c, i) * b.getSample (c, i); ++n; }
    return n > 0 ? std::sqrt (s / n) : 0.0;
}

static void editTests (const juce::File& outDir)
{
    std::printf ("\n== Note editor (1.3) ==\n");
    const double bpm = 126.0, rate = 48000.0, spq = rate * 60.0 / bpm;
    auto edit = [] (APP& p, std::function<bool (Edits&, const Plan&)> op) { return p.edit (op); };
    {
        auto p = makeProc (hz::LicenceInfo::pro, rate);
        p->applyStyle (0);   // TECH HOUSE: 8 bars, 1/8 > 1/16 > 1/32 snare, kick roll, 1/4 crashes
        const auto gen = p->genPlan();
        const auto snares0 = laneOf (gen, snare);
        expect (! p->isEdited() && p->uiPlan().events.size() == gen.events.size(), "a new session is the plain roll (not EDITED)");

        // ADD: a snare between two 1/8 hits, on the grid, at a level shaped like its neighbours
        expect (! hasHit (gen, snare, 0.25) && hasHit (gen, snare, 0.0) && hasHit (gen, snare, 0.5), "tech house starts at 1/8 (0, 0.5...)");
        expect (edit (*p, [] (Edits& x, const Plan& g) { return addHit (x, g, snare, 0.25); }), "ADD a snare at 0.25");
        const auto* a = hitAt (p->uiPlan(), snare, 0.25);
        const float g0 = hitAt (gen, snare, 0.0)->gain, g1 = hitAt (gen, snare, 0.5)->gain;
        expect (a != nullptr && p->isEdited() && (int) laneOf (p->uiPlan(), snare).size() == (int) snares0.size() + 1, "ADD: the lane has one more hit and shows EDITED");
        expect (a != nullptr && a->gain > juce::jmin (g0, g1) * 0.5f && a->gain < juce::jmax (g0, g1) * 1.5f && (a->flags & evRoll),
                "ADD: its level follows the contour (" + juce::String (juce::Decibels::gainToDecibels (a != nullptr ? a->gain : 0.0f), 1) + " dB between "
                + juce::String (juce::Decibels::gainToDecibels (g0), 1) + " and " + juce::String (juce::Decibels::gainToDecibels (g1), 1) + ")");
        expect (! edit (*p, [] (Edits& x, const Plan& g) { return addHit (x, g, snare, 0.25); }), "ADD on an existing hit does nothing");
        // the other lanes still follow the style
        expect (laneOf (p->uiPlan(), kick).size() == laneOf (gen, kick).size() && laneOf (p->uiPlan(), crash).size() == laneOf (gen, crash).size(), "untouched lanes (kick, crash) are the style's");

        // MOVE
        std::vector<HitKey> keys { { snare, 0.25 } };
        expect (edit (*p, [&keys] (Edits& x, const Plan& g) { return moveHits (x, g, keys, 0.125); }) && std::abs (keys[0].ppq - 0.375) < 1.0e-9, "MOVE it to 0.375");
        expect (hasHit (p->uiPlan(), snare, 0.375) && ! hasHit (p->uiPlan(), snare, 0.25), "MOVE: at 0.375, gone from 0.25");
        std::vector<HitKey> over { { snare, 0.375 } };
        edit (*p, [&over] (Edits& x, const Plan& g) { return moveHits (x, g, over, 0.125); });
        expect (hasHit (p->uiPlan(), snare, 0.5) && (int) laneOf (p->uiPlan(), snare).size() == (int) snares0.size(), "MOVE onto another hit replaces it (no doubled hit)");
        p->undoEdit();
        expect (hasHit (p->uiPlan(), snare, 0.375) && (int) laneOf (p->uiPlan(), snare).size() == (int) snares0.size() + 1, "UNDO the move");
        p->redoEdit();
        expect ((int) laneOf (p->uiPlan(), snare).size() == (int) snares0.size(), "REDO it");
        p->undoEdit();

        // VELOCITY
        const float before = hitAt (p->uiPlan(), snare, 1.0)->gain;
        edit (*p, [] (Edits& x, const Plan& g) { return changeLevel (x, g, { { snare, 1.0 } }, -6.0f); });
        expect (std::abs (hitAt (p->uiPlan(), snare, 1.0)->gain / before - 0.501f) < 0.002f, "LEVEL: -6 dB on one hit");
        edit (*p, [] (Edits& x, const Plan& g) { return changeLevel (x, g, { { snare, 1.0 } }, 60.0f); });
        expect (std::abs (hitAt (p->uiPlan(), snare, 1.0)->gain - 1.0f) < 1.0e-6f, "LEVEL: capped at 0 dB");

        // DELETE
        expect (edit (*p, [] (Edits& x, const Plan& g) { return deleteHits (x, g, { { snare, 0.375 }, { snare, 2.0 } }); }), "DELETE two hits");
        expect (! hasHit (p->uiPlan(), snare, 0.375) && ! hasHit (p->uiPlan(), snare, 2.0) && (int) laneOf (p->uiPlan(), snare).size() == (int) snares0.size() - 1, "DELETE: both gone");

        // SET STEP: bar 2 of the snare at 1/32, bar 3 at 1/16T
        int made = 0;
        edit (*p, [&made] (Edits& x, const Plan& g) { made = setRate (x, g, 1u << snare, 4.0, 8.0, 32); return made > 0; });
        std::vector<double> bar2; std::vector<float> lv2;
        for (auto& e : p->uiPlan().events) if (e.slot == snare && e.ppq >= 4.0 && e.ppq < 8.0) { bar2.push_back (e.ppq); lv2.push_back (e.gain); }
        bool even = (int) bar2.size() == 32;
        for (size_t i = 0; even && i < bar2.size(); ++i) even = near (bar2[i], 4.0 + 0.125 * (double) i, 1.0e-9);
        expect (made == 32 && even, "SET STEP 1/32 on bar 2: 32 hits every 1/32 (" + juce::String ((int) bar2.size()) + ")");
        float firstBeat = 0, lastBeat = 0; for (int i = 0; i < 8; ++i) { firstBeat += lv2[(size_t) i]; lastBeat += lv2[(size_t) (24 + i)]; }
        const float fast = juce::Decibels::gainToDecibels (lv2[3]), slowBefore = juce::Decibels::gainToDecibels (hitAt (p->genPlan(), snare, 3.5)->gain);
        expect (lastBeat > firstBeat && fast > slowBefore - 8.0f && fast < slowBefore + 3.0f, "SET STEP keeps the rising contour (bar 2's last beat louder than its first; levels near the hits around it)");
        edit (*p, [] (Edits& x, const Plan& g) { return setRate (x, g, 1u << snare, 8.0, 12.0, 24); });
        int trip = 0; bool tripGrid = true;
        for (auto& e : p->uiPlan().events) if (e.slot == snare && e.ppq >= 8.0 && e.ppq < 12.0) { tripGrid &= near (std::fmod (e.ppq - 8.0, 1.0 / 6.0), 0.0, 1.0e-9) || near (std::fmod (e.ppq - 8.0, 1.0 / 6.0), 1.0 / 6.0, 1.0e-9); ++trip; }
        expect (trip == 24 && tripGrid, "SET STEP 1/16T on bar 3: 24 triplet hits");
        expect (laneOf (p->uiPlan(), kick).size() == laneOf (gen, kick).size(), "SET STEP only touched the snare");

        // the rises still follow the dials on edited hits; an untouched lane still follows its dials
        const float s0 = hitAt (p->uiPlan(), snare, 6.0)->semis;
        p->setParam ("pitch", 12.0f);
        const float s1 = hitAt (p->uiPlan(), snare, 6.0)->semis;
        expect (std::abs (s0) < 1.0e-6f && std::abs (s1 - 12.0f * std::pow (6.0f / 32.0f, 2.0f)) < 1.0e-4f, "PITCH still rises on edited hits");
        p->setParam ("kickRollBars", 0);
        expect (laneOf (p->uiPlan(), kick).size() < laneOf (gen, kick).size(), "an untouched lane follows its dial (KICK ROLL 1 bar)");
        p->setParam ("kickRollBars", 1); p->setParam ("pitch", 0.0f);

        // LENGTH: edits stay lined up with the drop
        const auto* late = hitAt (p->uiPlan(), snare, 6.0);
        expect (late != nullptr, "a set-step hit at 6.0");
        p->setParam ("length", 2);   // 4 bars: len 16; 6.0 from the start of 8 bars = 26 beats before the drop -> before the new start
        expect (std::abs (p->uiPlan().len - 16.0) < 1.0e-9 && ! hasHit (p->uiPlan(), snare, 6.0 - 16.0), "LENGTH 4: hits that fall before the new start don't play");
        edit (*p, [] (Edits& x, const Plan& g) { return addHit (x, g, snare, g.len - 0.375); });   // 0.375 before the drop
        p->setParam ("length", 3);
        expect (hasHit (p->uiPlan(), snare, 32.0 - 0.375) && hasHit (p->uiPlan(), snare, 6.0), "LENGTH back to 8: the edits are where they were, against the drop");

        // RESET
        expect (p->resetEdits() && ! p->isEdited(), "RESET");
        bool same = p->uiPlan().events.size() == gen.events.size();
        for (size_t i = 0; same && i < gen.events.size(); ++i) same = near (p->uiPlan().events[i].ppq, gen.events[i].ppq) && p->uiPlan().events[i].gain == gen.events[i].gain;
        expect (same, "RESET: exactly the style's roll again");
        p->undoEdit();
        expect (p->isEdited() && laneOf (p->uiPlan(), snare).size() != snares0.size(), "UNDO the reset: edits are back");

        // a new STYLE starts without the edits; UNDO brings the style and the edits back
        p->applyStyle (4);
        expect (! p->isEdited() && (int) std::lround (p->param ("style")) == 4, "picking a style clears the edits");
        p->undoEdit();
        expect (p->isEdited() && (int) std::lround (p->param ("style")) == 0 && std::abs (p->uiPlan().len - 32.0) < 1.0e-9, "UNDO the style pick: TECH HOUSE and the edits again");
    }

    std::printf ("\n-- the audio follows the edits (sample-accurate) --\n");
    {
        auto p = makeProc (hz::LicenceInfo::pro, rate);
        p->applyStyle (0);
        p->setParam ("riser", 0.0f);
        const auto base = p->renderOffline (rate, bpm, 0.0, 34.0, true);
        auto check = [&] (const juce::String& what, double expectAt)
        {
            const auto b = p->renderOffline (rate, bpm, 0.0, 34.0, true);
            // (a sound's first samples fade in over 8 samples, so the first audible difference can be a few samples in)
            const int d = firstDiff (base, b), want = (int) std::ceil (expectAt * spq - 1.0e-4);
            expect (d >= want && d <= want + 8, what + ": the render changes exactly there (sample " + juce::String (d) + ", expected " + juce::String (want) + ")");
        };
        edit (*p, [] (Edits& x, const Plan& g) { return addHit (x, g, kick, 2.0); });
        check ("ADD a kick at beat 2", 2.0);
        p->resetEdits();
        std::vector<HitKey> k { { snare, 3.0 } };
        edit (*p, [&k] (Edits& x, const Plan& g) { return moveHits (x, g, k, 0.25); });
        check ("MOVE the snare at beat 3 to 3.25", 3.0);
        p->resetEdits();
        edit (*p, [] (Edits& x, const Plan& g) { return deleteHits (x, g, { { snare, 5.0 } }); });
        check ("DELETE the snare at beat 5", 5.0);
        p->resetEdits();
        edit (*p, [] (Edits& x, const Plan& g) { return changeLevel (x, g, { { snare, 6.0 } }, -9.0f); });
        check ("LEVEL -9 dB on beat 6", 6.0);
        p->resetEdits();
        edit (*p, [] (Edits& x, const Plan& g) { return setRate (x, g, 1u << snare, 8.0, 12.0, 32); });
        check ("SET STEP 1/32 on bar 3", 8.0);   // from its first hit (re-levelled to the contour)
        p->resetEdits();
        // a lane copied into the edit layer but not changed plays the same as the style
        edit (*p, [] (Edits& x, const Plan& g) { materialise (x, g, snare); materialise (x, g, kick); materialise (x, g, crash); return true; });
        {
            const auto b = p->renderOffline (rate, bpm, 0.0, 34.0, true);
            double worst = 0.0;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) worst = juce::jmax (worst, (double) std::abs (b.getSample (c, i) - base.getSample (c, i)));
            expect (worst < 1.0e-4, "every lane in the edit layer, nothing changed: sounds the same as the style (max diff " + juce::String (worst, 7) + ")");
        }
        p->resetEdits();
        expect (sameAudio (base, p->renderOffline (rate, bpm, 0.0, 34.0, true)), "RESET: bit-identical to the style again");
    }

    std::printf ("\n-- START / END markers = a CROP (1.3.1) --\n");
    {
        auto p = makeProc (hz::LicenceInfo::pro, rate);
        p->applyStyle (0);
        p->setParam ("dropBar", 33);
        const auto full = p->renderOffline (rate, bpm, 0.0, 40.0, true);
        const auto fullPlan = p->playPlan();
        expect (Timeline::lengthText (20.0, 4.0) == "5 bars" && Timeline::lengthText (18.0, 4.0) == "4 bars 2 beats" && Timeline::lengthText (4.0, 4.0) == "1 bar",
                "lengths read in bars (+ beats)");
        // "start at 4": START on the line of bar 4 (beat 12), END on the drop = the end of bar 8 -> bars 4-8 = 5 bars
        expect (edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, g.len); }) && p->isEdited(), "START on bar 4");
        {
            const auto& pp = p->playPlan();
            expect (std::abs (pp.cropLen() - 20.0) < 1.0e-9 && std::abs (pp.cropStart() - 12.0) < 1.0e-9 && pp.cropShift == 0.0, "crop 4-8 = 5 bars, bar 1 of it = beat 12, it already ends on the drop");
            bool inside = true; for (auto& e : pp.events) inside &= e.ppq >= 12.0 - 1.0e-9;
            expect (inside && hasHit (pp, crash, 32.0), "it plays bars 4-8 and the drop crash");
        }
        const auto cut = p->renderOffline (rate, bpm, 0.0, 40.0, true);
        expect (rmsRange (cut, 0, (int) std::floor (12.0 * spq)) == 0.0, "not a sample plays before its bar 1 (riser too)");
        expect (sameAudio (juce::AudioBuffer<float> (cut), cut) && rmsRange (cut, (int) (12.0 * spq), (int) (34.0 * spq)) > 0.01, "bars 4-8 and the drop play");

        // END before the drop: the crop moves later so its END is on the drop
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, 24.0); });
        {
            const auto& pp = p->playPlan();
            const auto lastGen = [&] { double t = 0; for (auto& e : fullPlan.events) if (e.ppq < 24.0 - 1.0e-9) t = e.ppq; return t; }();
            double lastCrop = 0; for (auto& e : pp.events) if (e.ppq < pp.len - 1.0e-9) lastCrop = e.ppq;
            expect (std::abs (pp.cropShift - 8.0) < 1.0e-9 && std::abs (pp.cropStart() - 20.0) < 1.0e-9 && std::abs (lastCrop - (lastGen + 8.0)) < 1.0e-9,
                    "crop 4-6 (3 bars) plays from beat 20; its last hit (" + juce::String (lastGen, 3) + ") lands " + juce::String (32.0 - lastCrop, 3) + " before the drop, as before END");
            expect (hasHit (pp, crash, 32.0) && ! hasHit (pp, crash, 24.0 + 8.0 - 1.0e-3), "the drop crash is still on the drop");
            int kicksAfter = 0; for (auto& e : pp.events) kicksAfter += e.slot == kick && e.ppq > pp.len + 1.0e-9;
            expect (kicksAfter == 0, "cropped: still no kick after the drop");
            // every hit of the stretch, same level / pitch / pan, 8 beats later
            bool same = true; int n = 0;
            for (auto& e : fullPlan.events)
                if (e.ppq >= 12.0 - 1.0e-9 && e.ppq < 24.0 - 1.0e-9)
                {
                    const auto* c = hitAt (pp, e.slot, e.ppq + 8.0);
                    same &= c != nullptr && c->gain == e.gain && c->semis == e.semis && c->pan == e.pan; ++n;
                }
            expect (same && n > 20, "the stretch keeps its sound: " + juce::String (n) + " hits, same level, pitch and pan, just later");
            expect (std::abs (pp.filterHz (20.0) - fullPlan.filterHz (12.0)) < 1.0e-3f && std::abs (pp.lowPassHz (25.0) - fullPlan.lowPassHz (17.0)) < 1.0e-2f
                    && std::abs (pp.riserLevel (31.0) - fullPlan.riserLevel (23.0)) < 1.0e-6f, "filter, low-pass and riser are read where the stretch came from (not re-shaped)");
        }
        // sample for sample: the cropped roll = that stretch of the full roll, moved (impulses, so nothing rings over)
        {
            auto render = [&] (const EditsPtr& ed, double fromQ, double toQ)
            {
                RollEngine e; e.prepare (rate, 512);
                auto s = plainSettings (9); s.plan.bpm = 125.0; s.plan.filter = 0.0f; s.plan.space = 0.0f; s.plan.riser = 0.0f; s.plan.pitch = 0.0f;
                s.plan.crash = true; s.plan.crashBuild = 2; s.plan.kick = kickRollHit; s.plan.velShape = velAccents;
                e.setSettings (s); e.setEdits (ed);
                for (int sl = 0; sl < numSlots; ++sl) e.setSample (sl, impulseSample (rate));
                HostSim h; h.sr = rate; h.bpm = 125.0; h.ppq = fromQ;
                const double spq125 = rate * 60.0 / 125.0;   // 23040: whole samples per beat
                return runHost (e, h, (int) std::lround ((toQ - fromQ) * spq125), 512);
            };
            auto ed = std::make_shared<Edits>(); ed->madeLen = 32.0; ed->markFrom = 12.0; ed->markTo = 24.0;
            // roll starts at bar 1 (ppq 0) with drop bar 9; render beats 12-24 of the plain roll and 20-32 of the crop
            const auto a = render (nullptr, 12.0, 24.0), b = render (ed, 20.0, 32.0);
            double worst = 0.0; for (size_t i = 0; i < a.size(); ++i) worst = juce::jmax (worst, (double) std::abs (a[i] - b[i]));
            int hits = 0; for (float v : b) hits += std::abs (v) > 1.0e-3f;
            expect (a.size() == b.size() && worst < 1.0e-6 && hits > 30, "the crop is the stretch sample for sample, 8 beats later (" + juce::String (hits) + " hits, max diff " + juce::String (worst, 8) + ")");
        }
        // drag-out: exactly the cropped roll from its bar 1 (+ the drop + 2 bars), the same audio as it plays
        auto dir = outDir.getChildFile ("drag-crop"); dir.deleteRecursively();
        const auto w = p->renderAudio (dir), m = p->renderMidi (dir);
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (w));
        const auto pp = p->playPlan();
        const auto ref = p->renderOffline (r != nullptr ? r->sampleRate : rate, p->hostBpm(), pp.cropStart(), pp.last, true);
        juce::AudioBuffer<float> wav (2, r != nullptr ? (int) r->lengthInSamples : 0);
        if (r != nullptr) r->read (&wav, 0, wav.getNumSamples(), 0, true, true);
        double wd = 0.0; for (int c = 0; c < 2; ++c) for (int i = 0; i < juce::jmin (wav.getNumSamples(), ref.getNumSamples()); ++i) wd = juce::jmax (wd, (double) std::abs (wav.getSample (c, i) - ref.getSample (c, i)));
        expect (r != nullptr && wav.getNumSamples() == ref.getNumSamples() && std::abs (r->lengthInSamples / r->sampleRate - (12.0 + 8.0) * 60.0 / p->hostBpm()) < 0.01 && wd < 1.0e-6,
                "AUDIO drag: the 3-bar crop + 2 drop bars, sample for sample as it plays (24-bit, max diff " + juce::String (wd, 8) + ")");
        juce::MidiFile mf; juce::FileInputStream in (m); mf.readFrom (in);
        int notes = 0, crashes = 0; double firstTick = 1.0e9, lastTick = 0.0;
        if (mf.getNumTracks() > 0) for (auto* ev : *mf.getTrack (0)) if (ev->message.isNoteOn()) { ++notes; crashes += ev->message.getNoteNumber() == 49; firstTick = juce::jmin (firstTick, ev->message.getTimeStamp()); lastTick = juce::jmax (lastTick, ev->message.getTimeStamp()); }
        int inCrop = 0; for (auto& e : fullPlan.events) inCrop += (e.ppq >= 12.0 - 1.0e-9 && e.ppq < 24.0 - 1.0e-9) || e.ppq >= 32.0 - 1.0e-9;
        expect (notes == inCrop && firstTick == 0.0 && std::abs (lastTick - 12.0 * 960) < 1.0e-6, "MIDI drag: " + juce::String (notes) + " notes = the crop + the drop, from 0, the drop at its bar 4");
        // MIDI NOTE trigger: the note is the crop's bar 1
        {
            RollEngine e; e.prepare (rate, 256);
            auto s = p->effectiveSettings (true); s.trigger = midiNote; s.plan.bpm = bpm; e.setSettings (s); e.setEdits (p->editsPtr());
            Transport t; t.playing = true; t.bpm = bpm; t.ppq = 100.0;
            float L[256], R[256]; const int note = 0;
            e.process (L, R, 256, t, &note, 1);
            expect (std::abs (e.uiRel.load() - (20.0 + 256 * bpm / 60.0 / rate)) < 1.0e-6, "MIDI NOTE: the note starts the crop (its bar 1)");
        }
        // non-destructive: edits in the cut-away bars are kept and come back with the markers
        p->resetEdits();
        edit (*p, [] (Edits& x, const Plan& g) { return addHit (x, g, kick, 2.0); });   // a kick in bar 1
        const auto before = p->renderOffline (rate, bpm, 0.0, 40.0, true);
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, 24.0); });
        expect (! hasHit (p->playPlan(), kick, 2.0) && hasHit (p->uiPlan(), kick, 2.0), "cropped: the kick in bar 1 doesn't play, but it's kept (shown faintly)");
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 4.0, 24.0); });
        expect (std::abs (p->playPlan().cropStart() - 12.0) < 1.0e-9, "dragging START back renumbers live (bar 2 is now bar 1)");
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 0.0, g.len); });
        expect (sameAudio (before, p->renderOffline (rate, bpm, 0.0, 40.0, true)) && hasHit (p->playPlan(), kick, 2.0), "markers dragged all the way back: bit-identical to before the crop, the kick is back");
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, 24.0); });
        p->undoEdit();
        expect (sameAudio (before, p->renderOffline (rate, bpm, 0.0, 40.0, true)), "UNDO the crop: bit-identical again");
        p->resetEdits();
        expect (sameAudio (full, p->renderOffline (rate, bpm, 0.0, 40.0, true)), "RESET: the style's roll, bit-identical");
        // with no other edits, a crop undone = the plain roll (no edit layer at all)
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, g.len); });
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 0.0, g.len); });
        expect (! p->isEdited(), "crop dragged back with nothing else edited: not EDITED");
        // LENGTH: the crop stays the same distance from the drop
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, 24.0); });
        p->setParam ("length", 4);
        expect (std::abs (p->uiPlan().markFrom - 44.0) < 1.0e-9 && std::abs (p->uiPlan().markTo - 56.0) < 1.0e-9, "LENGTH 16: the crop stays the same distance from the drop");
        p->setParam ("length", 3);
        // the review WAV: bars 4 to 8 of the tech house build, cropped (its bar 1 = old bar 4)
        p->resetEdits();
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, g.len); });
        auto trimmed = p->renderOffline (44100.0, bpm, 12.0, 40.0, true);
        writeWav (outDir.getChildFile ("edit-3 - tech house cropped to bars 4-8.wav"), trimmed, 44100.0);
        p->resetEdits();
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, 24.0); });
        auto early = p->renderOffline (44100.0, bpm, 20.0, 40.0, true);
        writeWav (outDir.getChildFile ("edit-4 - tech house cropped to bars 4-6, into the drop.wav"), early, 44100.0);
    }


    std::printf ("\n-- zoom: hit-testing at every zoom --\n");
    {
        auto p = makeProc (hz::LicenceInfo::pro, rate);
        p->applyStyle (3);   // TRANCE BUILD: 16 bars
        p->setParam ("length", 4); p->setParam ("curveType", 0); p->setParam ("endRate", 3);   // 16 bars, steps to 1/64
        std::unique_ptr<juce::AudioProcessorEditor> edp (p->createEditor());
        auto& tl = dynamic_cast<AutoRollAudioProcessorEditor*> (edp.get())->notes();
        const auto& pl = p->uiPlan();
        auto check = [&] (const juce::String& what, double minGapPx)
        {
            int tried = 0, ok = 0; float minGap = 1.0e9f;
            const auto ev = laneOf (pl, snare);
            for (size_t i = 0; i < ev.size(); ++i)
            {
                const float x = tl.xOf (ev[i].ppq);
                if (! tl.inView (x)) continue;
                const float gapL = i > 0 ? x - tl.xOf (ev[i - 1].ppq) : 1.0e9f, gapR = i + 1 < ev.size() ? tl.xOf (ev[i + 1].ppq) - x : 1.0e9f;
                if (juce::jmin (gapL, gapR) < minGapPx) continue;   // too close to click apart at this zoom
                minGap = juce::jmin (minGap, juce::jmin (gapL, gapR));
                int slot = -1; double q = -1.0;
                ++tried; ok += tl.hitAt ({ x + 1.0f, tl.laneCentreY (snare) }, slot, q) && slot == snare && std::abs (q - ev[i].ppq) < 1.0e-9;
            }
            expect (tried > 10 && ok == tried, what + ": " + juce::String (ok) + "/" + juce::String (tried) + " hits grabbed where they're drawn");
            return minGap;
        };
        tl.setZoom (1.0, 0.0);
        check ("zoomed out (the whole 16 bars)", 4.0);
        tl.setZoom (tl.maxZoom(), 60.0);   // the last bar of 1/64s
        const float g64 = check ("zoomed all the way in on the 1/64 run", 0.0);
        expect (g64 >= 8.0f, "zoomed in, 1/64 hits are " + juce::String (g64, 1) + " px apart (easy to click)");
        tl.setZoom (4.0, 30.0);
        check ("zoom x4", 4.0);
        int slot = -1; double q = 0.0;
        tl.setZoom (tl.maxZoom(), 60.0);
        tl.hitAt ({ tl.xOf (62.0) + 0.5f, tl.laneCentreY (kick) }, slot, q);
        expect (slot == kick && std::abs (q - 62.0) < 0.004, "zoomed in, an empty spot in the kick lane maps to its beat (" + juce::String (q, 4) + ")");
        tl.fit();
        for (int i = 0; i < 40; ++i) tl.tick();
        expect (std::abs (tl.zoomLevel() - 1.0) < 1.0e-9, "FIT: back to the whole roll");
        p->uiZoom = 3.0; p->uiViewStart = 12.0;
        juce::MemoryBlock mb; p->getStateInformation (mb);
        auto q2 = makeProc (hz::LicenceInfo::pro, rate); q2->setStateInformation (mb.getData(), (int) mb.getSize());
        expect (q2->uiZoom == 3.0 && q2->uiViewStart == 12.0, "the zoom is saved with the session (a view setting)");
    }

    std::printf ("\n-- save / load --\n");
    {
        auto p = makeProc (hz::LicenceInfo::pro, rate);
        p->applyStyle (4);
        edit (*p, [] (Edits& x, const Plan& g) { return addHit (x, g, kick, 4.0); });
        edit (*p, [] (Edits& x, const Plan& g) { return setRate (x, g, 1u << snare, 8.0, 16.0, 8); });
        edit (*p, [] (Edits& x, const Plan& g) { return changeLevel (x, g, { { snare, 9.0 } }, -7.3f); });
        edit (*p, [] (Edits& x, const Plan& g) { return deleteHits (x, g, { { crash, g.len } }); });
        edit (*p, [] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 4.0, 28.0); });
        const auto a = p->renderOffline (rate, 145.0, 0.0, 34.0, true);
        juce::MemoryBlock mb; p->getStateInformation (mb);
        auto q = makeProc (hz::LicenceInfo::pro, rate);
        q->setStateInformation (mb.getData(), (int) mb.getSize());
        expect (q->isEdited() && sameAudio (a, q->renderOffline (rate, 145.0, 0.0, 34.0, true)), "edits + markers come back with the session: bit-identical render");
        expect (std::abs (q->uiPlan().markFrom - 4.0) < 1.0e-9 && std::abs (q->uiPlan().markTo - 28.0) < 1.0e-9, "markers come back (4 - 28)");
        // a session without edits (1.1 / 1.2, or after RESET) loads as the plain roll and clears any edits
        auto plain = makeProc (hz::LicenceInfo::pro, rate);
        plain->applyStyle (4);
        juce::MemoryBlock pb; plain->getStateInformation (pb);
        expect (! juce::String::fromUTF8 ((const char*) pb.getData(), (int) pb.getSize()).contains ("Edits"), "an unedited session saves no edit layer (same state as 1.2)");
        q->setStateInformation (pb.getData(), (int) pb.getSize());
        expect (! q->isEdited() && ! q->canUndoEdit(), "loading an unedited session: no edits, nothing to undo");
        // free: can't edit; an edited session keeps its edits but plays the style until the upgrade
        auto f = makeProc (hz::LicenceInfo::none, rate);
        expect (! f->canEdit() && ! f->edit ([] (Edits& x, const Plan& g) { return addHit (x, g, snare, 0.25); }) && ! f->isEdited(), "free: editing needs the upgrade");
        f->setStateInformation (mb.getData(), (int) mb.getSize());
        auto fFree = makeProc (hz::LicenceInfo::none, rate);
        fFree->setStateInformation (mb.getData(), (int) mb.getSize());
        fFree->setStateInformation (pb.getData(), (int) pb.getSize());
        expect (f->usesUpgradeSettings() && f->isEdited(), "free: the edits stay in the session (upgrade settings)");
        expect (sameAudio (f->renderOffline (rate, 145.0, 0.0, 34.0, false), fFree->renderOffline (rate, 145.0, 0.0, 34.0, false)), "free: they don't play (the free roll plays)");
        hz::LicenceInfo li; li.kind = hz::LicenceInfo::pro; f->setLicenceInfo (li);
        expect (sameAudio (a, f->renderOffline (rate, 145.0, 0.0, 34.0, true)), "after the upgrade the same session plays the edits");
    }

    std::printf ("\n-- never a 4/4 kick after the drop (unless you draw one) --\n");
    {
        bool none = true; juce::String bad;
        for (int st = 0; st < numStyles; ++st)
        {
            auto p = makeProc (hz::LicenceInfo::pro, rate);
            p->applyStyle (st);
            const double L = p->uiPlan().len;
            // edits on the other lanes, a kick added before the drop, a marker move
            edit (*p, [L] (Edits& x, const Plan& g) { return setRate (x, g, (1u << snare) | (1u << clap), L - 4.0, L, 32) > 0; });
            edit (*p, [] (Edits& x, const Plan& g) { return addHit (x, g, kick, 1.0); });
            std::vector<HitKey> k { { kick, 1.0 } };
            edit (*p, [&k] (Edits& x, const Plan& g) { return moveHits (x, g, k, 1000.0); });   // dragged far right: stops on the drop
            for (auto& e : p->uiPlan().events) if (e.slot == kick && e.ppq > L + 1.0e-9) { none = false; bad << styles[st].name << " "; }
            const auto a = p->renderOffline (rate, styles[st].bpm, 0.0, L + 8.0, true);
            int kicksAfter = 0; for (auto& e : p->uiPlan().events) kicksAfter += e.slot == kick && e.ppq >= L - 1.0e-9;
            none &= kicksAfter <= 1;   // at most the one DROP HIT
            juce::ignoreUnused (a);
        }
        expect (none, "every style + edits: no kick after the drop, at most one on it " + bad);
        auto p = makeProc (hz::LicenceInfo::pro, rate);
        p->applyStyle (0);
        edit (*p, [] (Edits& x, const Plan& g) { return addHit (x, g, kick, g.len + 4.0); });   // clamped onto the drop
        int onDrop = 0, after = 0; for (auto& e : p->uiPlan().events) if (e.slot == kick) { onDrop += std::abs (e.ppq - 32.0) < 1.0e-9; after += e.ppq > 32.0 + 1.0e-9; }
        expect (onDrop == 1 && after == 0, "a kick drawn past the drop lands on the drop (the editor ends there)");
        // you CAN draw your own 1/4 kicks if you want them (SET STEP 1/4 on the kick lane)
        edit (*p, [] (Edits& x, const Plan& g) { return setRate (x, g, 1u << kick, 16.0, 24.0, 4) > 0; });
        expect (laneOf (p->uiPlan(), kick).size() > laneOf (p->genPlan(), kick).size() && hasHit (p->uiPlan(), kick, 17.0), "drawn 1/4 kicks play (only because you drew them)");
    }

    std::printf ("\n-- review WAVs --\n");
    {
        // the tech house roll as the style makes it, and edited: a 1/16T bar, a kick drawn on 1 and 3 of bar 6, the
        // snare on beat 4 of bar 7 pushed louder, two hits removed before the 1/32 run
        auto p = makeProc (hz::LicenceInfo::pro, 44100.0);
        p->applyStyle (0);
        auto orig = p->renderOffline (44100.0, bpm, -4.0, 40.0, true);
        edit (*p, [] (Edits& x, const Plan& g) { return setRate (x, g, 1u << snare, 16.0, 20.0, 24) > 0; });
        edit (*p, [] (Edits& x, const Plan& g) { return addHit (x, g, kick, 20.0) && addHit (x, g, kick, 22.0); });
        edit (*p, [] (Edits& x, const Plan& g) { return changeLevel (x, g, { { snare, 27.0 } }, 6.0f); });
        edit (*p, [] (Edits& x, const Plan& g) { return deleteHits (x, g, { { snare, 23.5 }, { snare, 23.75 } }); });
        auto edited = p->renderOffline (44100.0, bpm, -4.0, 40.0, true);
        writeWav (outDir.getChildFile ("edit-1 - tech house as the style makes it.wav"), orig, 44100.0);
        writeWav (outDir.getChildFile ("edit-2 - tech house edited.wav"), edited, 44100.0);
        expect (! sameAudio (orig, edited), "review WAVs written (original vs edited)");
    }
}


// ── 1.4 per-sound controls + MUTE / SOLO ─────────────────────────────────────
static void soundTests (const juce::File& outDir)
{
    std::printf ("\n== Per-sound controls + mute / solo (1.4) ==\n");
    const double rate = 48000.0, bpm = 124.0;
    auto setup = [] (APP& p)
    {
        p.applyStyle (1);   // HOUSE: snare + clap + crash + flam
        p.setParam ("kick", kickRollHit); p.setParam ("fill", fillToms); p.setParam ("riser", 30.0f);
    };
    auto fx = [] (APP& p, int slot, int k, float v) { p.setParam (AutoRollAudioProcessor::fxId (slot, k).toRawUTF8(), v); };
    auto render = [&] (APP& p) { return p.renderOffline (rate, bpm, 0.0, 40.0, true); };
    auto maxDiff = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        double w = 0.0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < juce::jmin (a.getNumSamples(), b.getNumSamples()); ++i) w = juce::jmax (w, (double) std::abs (a.getSample (c, i) - b.getSample (c, i)));
        return w;
    };
    auto p = makeProc (hz::LicenceInfo::pro, rate);
    setup (*p);
    const auto base = render (*p);
    // each control changes the render of its own slot only: (all, changed) - (all) == (solo, changed) - (solo)
    {
        const char* ctl[] = { "PAN", "FILTER", "SPACE", "TUNE", "DRIVE" };
        bool allOk = true; juce::String bad;
        for (int slot = 0; slot < numSlots; ++slot)
            for (int c = 0; c < 5; ++c)
            {
                auto change = [&] (APP& q, bool on)
                {
                    if (c == 0) fx (q, slot, 0, on ? 80.0f : 0.0f);
                    if (c == 1) { fx (q, slot, 1, on ? 1.0f : 0.0f); fx (q, slot, 2, 800.0f); }
                    if (c == 2) fx (q, slot, 4, on ? 70.0f : 0.0f);
                    if (c == 3) fx (q, slot, 5, on ? 5.0f : 0.0f);
                    if (c == 4) fx (q, slot, 7, on ? 80.0f : 0.0f);
                };
                change (*p, true); const auto all1 = render (*p); change (*p, false);
                fx (*p, slot, 9, 1.0f);
                const auto solo0 = render (*p); change (*p, true); const auto solo1 = render (*p); change (*p, false);
                fx (*p, slot, 9, 0.0f);
                double d = 0.0, moved = 0.0;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < base.getNumSamples(); ++i)
                    {
                        const double da = all1.getSample (ch, i) - base.getSample (ch, i), ds = solo1.getSample (ch, i) - solo0.getSample (ch, i);
                        d = juce::jmax (d, std::abs (da - ds)); moved = juce::jmax (moved, std::abs (da));
                    }
                const bool ok = d < 2.0e-4 && moved > 1.0e-3;
                if (! ok) { allOk = false; bad << slotNames[slot] << " " << ctl[c] << " (" << juce::String (d, 6) << "/" << juce::String (moved, 4) << ") "; }
            }
        expect (allOk, "every control (pan, filter, space, tune, drive) on every sound changes that sound only " + bad);
        expect (maxDiff (base, render (*p)) == 0.0, "all back to 0: bit-identical to the 1.3 render (defaults change nothing)");
    }
    // pan law: equal power (sin / cos), +100 % = 0.85 of the way (as the roll's own pan)
    {
        auto q = makeProc (hz::LicenceInfo::pro, rate);
        q->applyStyle (0); q->setParam ("width", 0.0f); q->setParam ("space", 0.0f); q->setParam ("riser", 0.0f);
        fx (*q, snare, 9, 1.0f);
        auto energy = [] (const juce::AudioBuffer<float>& b, int ch) { double e = 0; for (int i = 0; i < b.getNumSamples(); ++i) e += b.getSample (ch, i) * b.getSample (ch, i); return e; };
        const auto c0 = q->renderOffline (rate, 126.0, 0.0, 33.0, true);
        fx (*q, snare, 0, 100.0f);
        const auto r1 = q->renderOffline (rate, 126.0, 0.0, 33.0, true);
        // 1.5.1 PAN is AUTO-PAN: the hits take turns left / right (equal power each), so both sides get energy,
        // the total is kept, and the sound really moved
        const double ratio = energy (r1, 1) / juce::jmax (1.0e-12, energy (r1, 0));
        expect (std::abs (energy (c0, 0) - energy (c0, 1)) < 0.01 * energy (c0, 0) && ratio > 0.5 && ratio < 2.0 && maxDiff (c0, r1) > 1.0e-3
                && std::abs ((energy (r1, 0) + energy (r1, 1)) / (energy (c0, 0) + energy (c0, 1)) - 1.0) < 0.02,
                "auto-pan: centre = equal, AUTO-PAN 100 bounces L/R (R/L energy " + juce::String (ratio, 2) + "), total power kept");
    }
    // filter BUILD vs static: a low-pass at 500 Hz that opens with the build is far brighter just before the drop
    {
        auto q = makeProc (hz::LicenceInfo::pro, rate);
        q->applyStyle (0); q->setParam ("filter", 0.0f); q->setParam ("riser", 0.0f); q->setParam ("space", 0.0f);
        fx (*q, snare, 9, 1.0f); fx (*q, snare, 1, 1.0f); fx (*q, snare, 2, 500.0f);
        auto hf = [] (const juce::AudioBuffer<float>& b, double fromQ, double toQ, double spq)
        { double e = 0; for (int i = (int) (fromQ * spq) + 1; i < (int) (toQ * spq); ++i) { const double d = b.getSample (0, i) - b.getSample (0, i - 1); e += d * d; } return e; };
        const double spq = rate * 60.0 / 126.0;
        const auto st = q->renderOffline (rate, 126.0, 0.0, 33.0, true);
        fx (*q, snare, 3, 1.0f);
        const auto bu = q->renderOffline (rate, 126.0, 0.0, 33.0, true);
        const double early = hf (bu, 0.0, 4.0, spq) / juce::jmax (1.0e-12, hf (st, 0.0, 4.0, spq)), late = hf (bu, 28.0, 32.0, spq) / juce::jmax (1.0e-12, hf (st, 28.0, 32.0, spq));
        expect (early < 2.0 && late > 8.0, "FILTER BUILD: about the same as static at the start (x" + juce::String (early, 2) + " highs), wide open before the drop (x" + juce::String (late, 1) + ")");
    }
    // MUTE / SOLO
    {
        fx (*p, clap, 8, 1.0f);
        const auto noClap = render (*p);
        fx (*p, clap, 8, 0.0f);
        for (int s = 0; s < numSlots; ++s) fx (*p, s, 9, s == clap ? 1.0f : 0.0f);
        const auto onlyClap = render (*p);
        for (int s = 0; s < numSlots; ++s) fx (*p, s, 8, 1.0f);
        const auto none = render (*p);   // (the riser stays: it isn't a lane)
        for (int s = 0; s < numSlots; ++s) { fx (*p, s, 8, 0.0f); fx (*p, s, 9, 0.0f); }
        double d = 0.0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < base.getNumSamples(); ++i)
            d = juce::jmax (d, (double) std::abs ((base.getSample (c, i) - noClap.getSample (c, i)) - (onlyClap.getSample (c, i) - none.getSample (c, i))));
        expect (d < 2.0e-4 && maxDiff (base, noClap) > 1.0e-3, "MUTE clap removes exactly the clap (all - muted == clap solo), diff " + juce::String (d, 7));
        auto aud = [&] { juce::String a; for (int s = 0; s < numSlots; ++s) a << (p->isAudible (s) ? "1" : "0"); return a; };
        p->muteSolo (snare, true); p->muteSolo (kick, true);
        expect (aud() == "10010", "two solos add up (snare + kick heard): " + aud());
        p->muteSolo (kick, false);
        expect (aud() == "10000", "MUTE beats SOLO on the same lane: " + aud());
        p->muteSolo (crash, true, AutoRollAudioProcessor::msExclusive);
        expect (aud() == "00100" && ! p->isSoloed (snare), "ALT-click solo: only the crash: " + aud());
        p->muteSolo (crash, true, AutoRollAudioProcessor::msClearAll);
        expect (aud() == "11101", "CMD-click: solos cleared (the kick is still muted): " + aud());
        // undo each step (same history as the note edits), through the parameters (the host sees it)
        const juce::String states[] = { "00100", "10000", "10010", "10000", "11111" };
        bool undoOk = true;
        for (auto& st : states) { p->undoEdit(); undoOk &= aud() == st; }
        expect (undoOk && maxDiff (base, render (*p)) == 0.0, "UNDO walks back clear-all, exclusive, mute, solo, solo: each state exact, then the render is the original");
        p->redoEdit(); p->redoEdit();
        expect (aud() == "10010", "REDO: " + aud());
        p->muteSolo (snare, true, AutoRollAudioProcessor::msClearAll);
        // drag-out follows MUTE / SOLO
        p->muteSolo (clap, false);
        auto dir = outDir.getChildFile ("drag-mute"); dir.deleteRecursively();
        const auto m = p->renderMidi (dir);
        juce::MidiFile mf; juce::FileInputStream in (m); mf.readFrom (in);
        int claps = 0, snares = 0; if (mf.getNumTracks() > 0) for (auto* ev : *mf.getTrack (0)) if (ev->message.isNoteOn()) { claps += ev->message.getNoteNumber() == 39; snares += ev->message.getNoteNumber() == 38; }
        expect (claps == 0 && snares > 10, "MIDI drag with the clap muted: no clap notes (" + juce::String (snares) + " snares)");
        const auto w = p->renderAudio (dir);
        expect (w.existsAsFile() && maxDiff (noClap, render (*p)) == 0.0, "AUDIO drag = the render with the clap muted");
        // save / load
        fx (*p, kick, 0, -40.0f); fx (*p, kick, 1, 2.0f); fx (*p, kick, 2, 180.0f); fx (*p, kick, 3, 1.0f); fx (*p, crash, 4, 50.0f); fx (*p, snare, 5, 3.0f); fx (*p, snare, 6, 1.0f); fx (*p, fill, 7, 40.0f);
        const auto a = render (*p);
        juce::MemoryBlock mb; p->getStateInformation (mb);
        auto q = makeProc (hz::LicenceInfo::pro, rate); q->setStateInformation (mb.getData(), (int) mb.getSize());
        expect (maxDiff (a, render (*q)) == 0.0 && ! q->isAudible (clap), "per-sound controls + mute come back with the session: bit-identical");
        // free: the per-sound controls don't play (saved), MUTE / SOLO work
        auto f = makeProc (hz::LicenceInfo::none, rate);
        f->setStateInformation (mb.getData(), (int) mb.getSize());
        const auto e = f->effectiveSettings (false);
        expect (e.fx[kick].pan == 0.0f && e.fx[kick].filterType == 0 && e.fx[snare].tune == 0.0f && f->usesUpgradeSettings(), "free: per-sound controls are saved but don't play (upgrade)");
        expect (f->muteSolo (snare, false) && ! f->isAudible (snare) && f->undoEdit() && f->isAudible (snare), "free: MUTE / SOLO (and their undo) work");
        // CPU with every chain on
        for (int s = 0; s < numSlots; ++s) { fx (*q, s, 1, 1.0f); fx (*q, s, 3, 1.0f); fx (*q, s, 4, 40.0f); fx (*q, s, 7, 50.0f); fx (*q, s, 5, 2.0f); }
        q->applyStyle (3); q->setParam ("length", 4); q->setParam ("endRate", 3); q->setParam ("clap", 1); q->setParam ("riser", 100);
        for (int s = 0; s < numSlots; ++s) { fx (*q, s, 1, 1.0f); fx (*q, s, 3, 1.0f); fx (*q, s, 4, 40.0f); fx (*q, s, 7, 50.0f); fx (*q, s, 5, 2.0f); }
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto big = q->renderOffline (48000.0, 138.0, -8.0, 72.0, true);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0, secs = big.getNumSamples() / 48000.0;
        expect (ms < secs * 1000.0 * 0.05, "CPU, trance 16 bars to 1/64 with every sound's filter + drive + space + tune on: " + juce::String (100.0 * ms / (secs * 1000.0), 2) + "% of real time");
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
    // DRUM FINDER: index a small sample folder (Sam's built-in kits, written out as packs), then open the browser
    {
        auto lib = outDir.getChildFile ("finder-ui-samples");
        lib.deleteRecursively();
        auto p = makeProc (hz::LicenceInfo::pro);
        const char* packs[] = { "Snares", "Claps", "Cymbals", "Kicks", "Toms and Percussion" };
        const char* kind[] = { "Snare", "Clap", "Crash", "Kick", "Tom" };
        for (int slot = 0; slot < numSlots; ++slot)
            for (int i = 0; i < AutoRollAudioProcessor::numBuiltins (slot); ++i)
            {
                p->loadBuiltin (slot, i);
                auto smp = p->current (slot);
                auto dir = lib.getChildFile ("99Hertz Drum Kit").getChildFile (packs[slot]); dir.createDirectory();
                auto f = dir.getChildFile (juce::String (kind[slot]) + " - " + AutoRollAudioProcessor::builtinName (slot, i) + ".wav");
                juce::WavAudioFormat w; std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
                std::unique_ptr<juce::AudioFormatWriter> wr (w.createWriterFor (os.get(), smp->rate, 2, 16, {}, 0)); os.release();
                wr->writeFromAudioSampleBuffer (smp->data, 0, smp->data.getNumSamples());
            }
        p->library->addFolder (lib);
        p->library->waitUntilIdle (30000);
        hztest::pump (300);
    }
    auto finderShot = [] (int slot, bool select) { return [slot, select] (AutoRollAudioProcessorEditor& e)
    {
        e.openFinder (slot);
        auto& panel = e.finder().panel;
        panel.showAll();
        if (select && panel.numRows() > 1) panel.selectRow (1);
        hztest::pump (100);
    }; };
    snap ("ui-8-drum-finder-snare.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (0); }, finderShot (snare, true));
    snap ("ui-8b-drum-finder-kick.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (0); }, finderShot (kick, false));
    snap ("ui-8c-drum-finder-free.png", hz::LicenceInfo::none, nullptr, finderShot (snare, false));
    snap ("ui-16-hard-house.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (4); });
    snap ("ui-17-tech-house-kick-menu-closed.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (0); p.selectedSlot = 3; });
    // 1.3 NOTE EDITOR
    snap ("ui-18-notes-tech-house.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (0); });
    snap ("ui-19-notes-hard-house.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (4); });
    auto editedSetup = [] (APP& p)
    {
        p.applyStyle (0);
        p.edit ([] (Edits& x, const Plan& g) { return setRate (x, g, 1u << snare, 16.0, 20.0, 24) > 0; });
        p.edit ([] (Edits& x, const Plan& g) { return addHit (x, g, kick, 20.0) && addHit (x, g, kick, 22.0); });
        p.edit ([] (Edits& x, const Plan& g) { return changeLevel (x, g, { { snare, 27.0 } }, 6.0f); });
        p.edit ([] (Edits& x, const Plan& g) { return deleteHits (x, g, { { snare, 23.5 }, { snare, 23.75 } }); });
        p.edit ([] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, g.len); });
    };
    snap ("ui-20-notes-edited-bars-4-to-8.png", hz::LicenceInfo::pro, editedSetup);
    snap ("ui-21-notes-edited-step-pills.png", hz::LicenceInfo::pro, editedSetup, [] (AutoRollAudioProcessorEditor& e)
    {
        e.notes().selectRange (1u << snare, 24.0, 28.0);   // bar 7 of the snare selected: STEP pills show
    });
    snap ("ui-22-notes-markers-4-to-7.png", hz::LicenceInfo::pro, [] (APP& p)
    {
        p.applyStyle (0);
        p.edit ([] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, 24.0); });
    });
    snap ("ui-23-notes-free.png", hz::LicenceInfo::none, [] (APP& p) { p.applyStyle (0); });
    // 1.3.1 crop + zoom
    snap ("ui-24-crop-bars-4-to-8.png", hz::LicenceInfo::pro, [] (APP& p)
    {
        p.applyStyle (0);
        p.edit ([] (Edits& x, const Plan& g) { return addHit (x, g, kick, 2.0); });   // kept in the cut-away bars
        p.edit ([] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, g.len); });
    });
    snap ("ui-25-crop-bars-4-to-6-into-the-drop.png", hz::LicenceInfo::pro, [] (APP& p)
    {
        p.applyStyle (0);
        p.edit ([] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 12.0, 24.0); });
    });
    snap ("ui-26-zoomed-in-1-64.png", hz::LicenceInfo::pro, [] (APP& p)
    {
        p.applyStyle (3); p.setParam ("length", 4); p.setParam ("curveType", 0); p.setParam ("endRate", 3);
    }, [] (AutoRollAudioProcessorEditor& e) { e.notes().setZoom (8.0, 52.0); });
    // 1.4 per-sound controls + mute / solo
    snap ("ui-27-kick-sound-low-pass-build.png", hz::LicenceInfo::pro, [] (APP& p)
    {
        p.applyStyle (0);
        auto fx = [&p] (int k, float v) { p.setParam (AutoRollAudioProcessor::fxId (kick, k).toRawUTF8(), v); };
        fx (1, 1.0f); fx (2, 180.0f); fx (3, 1.0f); fx (0, -30.0f); fx (7, 35.0f);
        p.selectedSlot = kick;
    });
    snap ("ui-28-mute-solo.png", hz::LicenceInfo::pro, [] (APP& p)
    {
        p.applyStyle (1); p.setParam ("kick", kickRollHit);
        p.muteSolo (clap, false); p.muteSolo (snare, true); p.muteSolo (kick, true);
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

// AutoRoll 1.2.0 renders of the original five (arm64 test build). 1.2 changed them on purpose (no 4/4 kick, kick roll,
// feel, filter); these pin 1.2 from here on. `AutoRollTest golden` prints them.
static const juce::uint64 goldenHashes[] = {
    0xe3f0bf0e97a51dbeull, 0x1c591fd61b30a87full, 0xf3149ca25d8294bdull, 0xf0f3fbcc80184f75ull, 0x5eb26daaa277a9b1ull };
static const juce::uint64 goldenFree = 0xf7569114661d6ca0ull;

static void styleTests()
{
    std::printf ("\n== Styles (1.2) ==\n");
    expect (numStyles == 14 && numOriginalStyles == 5, "14 styles (5 from 1.0 + 9 new)");
    const char* orig[] = { "TECH HOUSE", "HOUSE", "UK GARAGE", "TRANCE BUILD", "HARD HOUSE" };
    bool order = true; for (int i = 0; i < 5; ++i) order &= juce::String (styles[i].name) == orig[i];
    expect (order, "the original 5 keep their indices 0-4 (sessions save the index)");
    {
        bool same = true; juce::String bad;
        for (int st = 0; st < 5; ++st) if (styleHash (st, true) != goldenHashes[st]) { same = false; bad << styles[st].name << " "; }
        expect (same, "the original 5 styles render bit-identically to 1.2.0 " + bad);
        expect (styleHash (0, false) == goldenFree, "the free TECH HOUSE render is bit-identical to 1.2.0");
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
        expect (h.clap && ! hh.clap && ! sg.clap && startChoices[hh.startIdx] == 16 && endChoices[hh.endIdx] == 16 && startChoices[h.startIdx] < endChoices[h.endIdx],
                "HOUSE: snare + clap, speeds up; HARD HOUSE: just a snare at one speed (1/16); SPEED GARAGE: no clap");
        expect (hh.velShape == velWave && hh.filterMode == filterLowPass && sg.filterMode == filterLowPass && h.filterMode == filterHighPass, "HARD HOUSE: wave feel out of a low-pass; SPEED GARAGE opens a low-pass too; HOUSE high-pass");
        expect (h.bpm < sg.bpm && sg.bpm < hh.bpm, "tempo: house 124, speed garage 135, hard house 145");
        bool noGroove = true; for (auto& st : styles) noGroove &= st.kick == kickOff || st.kick == kickDrop || st.kick == kickRollEnd || st.kick == kickRollHit || st.kick == kickBuild;
        expect (noGroove && styles[0].kick == kickRollEnd && styles[0].crashBuild == 2, "every style's kick is off, a roll, a build or a hit (TECH HOUSE: kick roll + 1/4 crashes)");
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
        expect (p->current (clap)->name == "Hard" && (int) std::lround (p->param ("voice")) == 1 && (int) std::lround (p->param ("kick")) == kickRollEnd, "HARD DANCE: hard clap, rolls on the clap, kick roll");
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
        expect (e.plan.voice == snare && ! e.plan.kickRoll && e.plan.kick == kickOff && e.plan.crashBuild == 0 && e.plan.triplet == tripletOff, "free: no roll voice / kick roll / 1/4 crashes / triplets (saved, not played)");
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
        {
            const auto h1 = audioHash (p->renderOffline (48000.0, 135.0, -4.0, 40.0, true)), h1b = audioHash (p->renderOffline (48000.0, 135.0, -4.0, 40.0, true));
            const auto h2 = audioHash (q->renderOffline (48000.0, 135.0, -4.0, 40.0, true));
            if (h1 != h2)
            {
                auto a = p->effectiveSettings (true).plan, b = q->effectiveSettings (true).plan;
                std::printf ("  DBG deterministic=%d planSame=%d kick %d/%d kr %d/%d cb %d/%d fm %d/%d vs %d/%d\n", (int) (h1 == h1b), (int) (a == b), a.kick, b.kick, a.kickRollBars, b.kickRollBars, a.crashBuild, b.crashBuild, a.filterMode, b.filterMode, a.velShape, b.velShape);
                std::printf ("  DBG len %d/%d ct %d/%d st %d/%d en %d/%d cu %.9g/%.9g vel %.9g/%.9g sw %.9g/%.9g pi %.9g/%.9g fi %.9g/%.9g sp %.9g/%.9g wi %.9g/%.9g cl %d/%d cr %d/%d fill %d/%d fl %d/%d ri %.9g/%.9g tr %d/%d vo %d/%d kr %d/%d bpb %g/%g bpm %g/%g\n",
                    a.lengthBars, b.lengthBars, a.curveType, b.curveType, a.startDiv, b.startDiv, a.endDiv, b.endDiv, a.curve, b.curve, a.velStartDb, b.velStartDb, a.swing, b.swing, a.pitch, b.pitch, a.filter, b.filter, a.space, b.space, a.width, b.width,
                    (int) a.clap, (int) b.clap, (int) a.crash, (int) b.crash, a.fill, b.fill, a.fillLen, b.fillLen, a.riser, b.riser, a.triplet, b.triplet, a.voice, b.voice, (int) a.kickRoll, (int) b.kickRoll, a.beatsPerBar, b.beatsPerBar, a.bpm, b.bpm);
                for (int sl = 0; sl < numSlots; ++sl) std::printf ("  DBG slot %d %s / %s\n", sl, p->current (sl)->name.toRawUTF8(), q->current (sl)->name.toRawUTF8());
            }
            expect (h1 == h2, "state: the reloaded session renders bit-identically");
        }

        // a 1.1 session (no FEEL / FILTER TYPE / 1/4 CRASH / KICK ROLL params, KICK = OUT + BACK) opens as the same style
        // with 1.1's sound minus the 4/4 kick: ramp, high-pass, no 1/4 crashes, kick off
        for (int st = 0; st < numStyles; ++st)
        {
            auto o = makeProc (hz::LicenceInfo::pro);
            o->applyStyle (st);
            o->setParam ("kick", 3.0f);   // 1.1's OUT + BACK
            o->getStateInformation (mb);
            auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
            for (auto* id : { "velShape", "filterMode", "crashBuild", "kickRollBars" })
                for (auto* c = xml->getFirstChildElement(); c != nullptr; c = c->getNextElement())
                    if (c->getStringAttribute ("id") == id) { xml->removeChildElement (c, true); break; }
            xml->setAttribute ("version", "1.1.0");
            juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
            auto n = makeProc (hz::LicenceInfo::pro, 48000.0);
            n->applyStyle (13);   // something else first: the old session must replace it all
            n->setStateInformation (old.getData(), (int) old.getSize());
            const auto e = n->effectiveSettings (true);
            Plan q; auto ps = e.plan; ps.bpm = styles[st].bpm; build (ps, q);
            int kicks = 0; for (auto& ev : q.events) kicks += ev.slot == kick;
            const bool ok = (int) std::lround (n->param ("style")) == st && e.plan.velShape == velRamp && e.plan.filterMode == filterHighPass
                            && e.plan.crashBuild == 0 && e.plan.kick == kickOff && (kicks == 0 || e.plan.kickRoll);
            if (! ok || st < 2) expect (ok, juce::String ("a 1.1 session with ") + styles[st].name + " opens as " + styles[st].name + " with 1.1's sound and no 4/4 kick");
        }
    }
}

// ── Style demos (TO CHECK): at least 8 bars of build into the drop, then 2 bars of one plain held sub note ──
// 1.2: no kick bed. (1.1's demos had AutoRoll's own OUT + BACK / IN TILL FILL kick playing 4/4 for 4 bars from the
// drop, which is what Sam heard; UK garage / jungle / breaks also had a sine 2-step / break kick from the test bed.)
static juce::AudioBuffer<float> styleDemo (int st, double rate, double bpmOverride = 0.0, int minBars = 8)
{
    auto p = makeProc (hz::LicenceInfo::pro, rate);
    p->applyStyle (st);
    const auto e = p->effectiveSettings (true);
    const double bpm = bpmOverride > 0.0 ? bpmOverride : styles[st].bpm, bar = 4.0, len = e.plan.lengthBars * bar;
    // the roll sits at the end of the build; a short roll (1-4 bars) gets one bar of silence before it, not 7
    const double from = len >= minBars * bar ? len - std::max (minBars * bar, len) : -bar, to = len + 2.0 * bar;   // the drop, then 2 bars
    auto a = p->renderOffline (rate, bpm, from, to, true);
    const double spq = rate * 60.0 / bpm;
    // one held sub note from the drop (F1), so you hear where it lands: a plain tone, not a beat
    const int d0 = (int) std::lround ((len - from) * spq);
    for (int i = d0; i < a.getNumSamples(); ++i)
    {
        const double t = (i - d0) / rate;
        const double env = std::min (1.0, t / 0.03) * std::min (1.0, (a.getNumSamples() - i) / (rate * 0.4));
        const float v = (float) (0.22 * env * std::sin (2.0 * juce::MathConstants<double>::pi * 43.65 * t));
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

#include "Tests15.h"


// 1.5.1 AUTO TURN-DOWN: with the window open, switching on KICK roll + CLAP + CRASH lowers OUTPUT (0.3 s later) so the
// roll stays under -1 dBFS with no limiting; it never turns up, and a quiet roll is left alone
static void turnDownTests()
{
    std::printf ("\n== auto turn-down ==\n");
    auto pk = [] (const juce::AudioBuffer<float>& b) { return juce::jmax (b.getMagnitude (0, 0, b.getNumSamples()), b.getMagnitude (1, 0, b.getNumSamples())); };
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    {
        auto p = makeProc (hz::LicenceInfo::pro, 48000.0);
        p->applyStyle (0);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        pump (100);
        const float before = p->param ("output");
        p->setParam ("kick", 4.0f); p->setParam ("clap", 1.0f); p->setParam ("crash", 1.0f);
        pump (150);
        expect (std::abs (p->param ("output") - before) < 0.01f, "waits for you to stop clicking (nothing at 0.15 s)");
        pump (600);
        const float after = p->param ("output");
        const auto a = p->renderOffline (48000.0, p->hostBpm(), p->playPlan().cropStart() - 0.25, p->playPlan().len + 8.0, true);   // same span as the check; limiter off in tests
        expect (after < before - 0.5f && pk (a) <= 0.892f, "TECH HOUSE + kick roll + clap + crash: OUTPUT " + juce::String (before, 1) + " -> " + juce::String (after, 1)
                + " dB, peak " + juce::String (juce::Decibels::gainToDecibels (pk (a)), 2) + " dBFS without the limiter");
        p->setParam ("output", -20.0f);
        p->setParam ("crash", 0.0f);
        pump (700);
        expect (std::abs (p->param ("output") + 20.0f) < 0.01f, "never turns up: a quiet OUTPUT stays where you put it");
    }
}

// 1.5.1 MY PRESETS: save -> change everything -> load gives the same roll back (dials, sounds, edited hits), as one UNDO
static void myPresetTests()
{
    std::printf ("\n== MY PRESETS ==\n");
    for (auto& f : AutoRollAudioProcessor::userPresets()) f.deleteFile();
    auto p = makeProc (hz::LicenceInfo::pro, 48000.0);
    p->applyStyle (6); p->setParam ("crash", 1.0f); p->setParam ("kick", 4.0f); p->setParam ("snarePan", 40.0f);
    p->edit ([] (Edits& x, const Plan& g) { return addHit (x, g, snare, 1.25); });
    auto state = [&p]
    {
        juce::MemoryBlock mb; p->getStateInformation (mb);
        auto x = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        x->removeAttribute ("viewZoom"); x->removeAttribute ("viewStart"); x->removeAttribute ("randCount");
        return x->toString();
    };
    const auto saved = state();
    expect (p->saveUserPreset ("my test roll") && AutoRollAudioProcessor::userPresets().size() == 1, "SAVE writes MY TEST ROLL.autoroll");
    expect (p->currentUserPreset() == "my test roll", "the saved one is shown as current");
    p->applyStyle (2); p->setParam ("crash", 0.0f); p->setParam ("snarePan", 0.0f);
    p->edit ([] (Edits& x, const Plan& g) { return addHit (x, g, snare, 2.75); });
    const auto changed = state();
    expect (changed != saved, "(the roll really changed before loading)");
    expect (p->loadUserPreset (AutoRollAudioProcessor::userPresets()[0]), "loads");
    expect (state() == saved, "loading gives back exactly the saved roll: dials, sounds, edited hits");
    expect (p->canUndoEdit() && p->undoEdit() && state() == changed, "UNDO goes back to the roll before loading (one step)");
    expect (! p->saveUserPreset ("   "), "a blank name isn't saved");
    for (auto& f : AutoRollAudioProcessor::userPresets()) f.deleteFile();
}

// 1.5.1 SAFETY LIMITER: nothing over -1 dBFS with everything on, no added clicks, and exports line up exactly
// (below the ceiling the limited render equals the unlimited one sample for sample: the 1 ms lookahead is compensated)
static void limiterTests()
{
    std::printf ("\n== safety limiter ==\n");
    RollEngine::safetyLimiter = true;
    auto pk = [] (const juce::AudioBuffer<float>& b) { return juce::jmax (b.getMagnitude (0, 0, b.getNumSamples()), b.getMagnitude (1, 0, b.getNumSamples())); };
    auto d2 = [] (const juce::AudioBuffer<float>& b) { float m = 0.0f; for (int ch = 0; ch < 2; ++ch) { auto* x = b.getReadPointer (ch); for (int i = 2; i < b.getNumSamples(); ++i) m = juce::jmax (m, std::abs (x[i] - 2.0f * x[i - 1] + x[i - 2])); } return m; };
    float worst = 0.0f; bool clickOk = true; juce::String clicks;
    for (int st = 0; st < numStyles; ++st)
    {
        auto p = makeProc (hz::LicenceInfo::pro, 48000.0);
        p->applyStyle (st);
        p->setParam ("kick", 4.0f); p->setParam ("clap", 1.0f); p->setParam ("crash", 1.0f); p->setParam ("output", 0.0f);
        const double len = p->uiPlan().len;
        const auto on = p->renderOffline (48000.0, 128.0, 0.0, len + 40.0, true);
        RollEngine::safetyLimiter = false;
        const auto off = p->renderOffline (48000.0, 128.0, 0.0, len + 40.0, true);
        RollEngine::safetyLimiter = true;
        worst = juce::jmax (worst, pk (on));
        const float g = RollEngine::limCeiling / juce::jmax (RollEngine::limCeiling, pk (off));   // the unlimited render turned down to the ceiling
        std::printf ("  %-15s limited %.4f   original %.4f   turned down %.4f   GR %.1f dB\n", styles[st].name, d2 (on), d2 (off), d2 (off) * g, -juce::Decibels::gainToDecibels (g));
        if (d2 (on) > d2 (off) * 1.02f + 1.0e-4f) { clickOk = false; clicks << styles[st].name << " "; }
    }
    expect (worst <= RollEngine::limCeiling + 1.0e-4f, "every style, kick roll + snare + clap + crash, OUTPUT 0 dB: peak " + juce::String (juce::Decibels::gainToDecibels (worst), 2) + " dBFS (ceiling -1)");
    expect (clickOk, "the limiter adds no clicks (2nd difference no sharper than without it) " + clicks);
    {
        auto p = makeProc (hz::LicenceInfo::pro, 48000.0);
        p->applyStyle (0); p->setParam ("output", -24.0f);
        const auto on = p->renderOffline (48000.0, 126.0, 0.0, 40.0, true);
        RollEngine::safetyLimiter = false;
        const auto off = p->renderOffline (48000.0, 126.0, 0.0, 40.0, true);
        RollEngine::safetyLimiter = true;
        float diff = 0.0f; for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < on.getNumSamples(); ++i) diff = juce::jmax (diff, std::abs (on.getSample (ch, i) - off.getSample (ch, i)));
        expect (on.getNumSamples() == off.getNumSamples() && diff < 1.0e-6f, "below the ceiling: identical, sample for sample (exports line up), diff " + juce::String (diff, 8));
        AutoRollAudioProcessor q; q.prepareToPlay (48000.0, 512);
        expect (q.getLatencySamples() == 49, "reports 1 ms latency at 48 kHz (" + juce::String (q.getLatencySamples()) + " samples) so the DAW lines it up");
    }
    RollEngine::safetyLimiter = false;
}

// 3 Dec 2026 (Sam): does the end clip when kick, snare (+ clap) and crashes all play together? Every style with
// KICK = Roll + hit, CLAP and CRASH on, rendered through the drop; peak in dBFS at the style's OUTPUT and at 0 dB
static void peakCheck()
{
    RollEngine::safetyLimiter = true;
    std::printf ("\n== peaks: kick roll + hit, snare, clap, crash all on ==\n");
    float worst = -100.0f;
    for (int st = 0; st < numStyles; ++st)
    {
        auto p = makeProc (hz::LicenceInfo::pro, 48000.0);
        p->applyStyle (st);
        p->setParam ("kick", 4.0f); p->setParam ("clap", 1.0f); p->setParam ("crash", 1.0f);
        const double len = p->uiPlan().len, bpm = 128.0;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        p->peakGuard(); p->setParam ("output", -3.0f);
        const double guardMs = juce::Time::getMillisecondCounterHiRes() - t0;
        auto a = p->renderOffline (48000.0, bpm, 0.0, len + 40.0, true);
        auto pk = [] (const juce::AudioBuffer<float>& b) { return juce::Decibels::gainToDecibels (juce::jmax (b.getMagnitude (0, 0, b.getNumSamples()), b.getMagnitude (1, 0, b.getNumSamples())), -100.0f); };
        int over = 0; for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < a.getNumSamples(); ++i) if (std::abs (a.getSample (ch, i)) > 1.0f) ++over;
        const float out = p->param ("output"), at = pk (a);
        p->setParam ("output", 0.0f);
        auto b = p->renderOffline (48000.0, bpm, 0.0, len + 40.0, true);
        int over0 = 0; for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (ch, i)) > 1.0f) ++over0;
        std::printf ("%-16s OUTPUT %5.1f dB: peak %6.2f dBFS (%d samples over 0)   at 0 dB: peak %6.2f dBFS (%d over)   peak check %.0f ms\n",
                     styles[st].name, out, at, over, pk (b), over0, guardMs);
        worst = juce::jmax (worst, at);
    }
    std::printf ("worst at the styles' own OUTPUT: %.2f dBFS\n", worst);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: AutoRollTest <outdir> [quick] | ui <outdir> | demos <outdir>\n"); return 2; }
    const juce::String mode (argv[1]);
    const bool sub = mode == "ui" || mode == "demos" || mode == "edit" || mode == "sound" || mode == "styles" || mode == "golden" || mode == "render"
                     || mode == "t15" || mode == "quality" || mode == "review15" || mode == "ui15" || mode == "peaks";
    const juce::File outDir (sub ? juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : ".")
                                 : juce::File::getCurrentWorkingDirectory().getChildFile (mode));
    if (mode != "render") outDir.createDirectory();
    const auto finderDir = outDir.getChildFile ("finder-test");
    finderDir.deleteRecursively();
    setenv ("AUTODRUMS_DATA_DIR", finderDir.getFullPathName().toRawUTF8(), 1);   // never touch the real AutoDrums index in tests
    RollEngine::safetyLimiter = false;   // 1.5.1: the timing / mix tests check the engine itself (limiterTests() checks the limiter)
    const auto presetDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("AutoRollTest-presets");
    presetDir.deleteRecursively(); presetDir.createDirectory();
    setenv ("AUTOROLL_PRESET_DIR", presetDir.getFullPathName().toRawUTF8(), 1);   // never touch ~/Music/99Hertz/AutoRoll/Presets

    if (mode == "ui") { snapshots (outDir); t15::snapshots15 (outDir); return 0; }
    if (mode == "ui15") { t15::snapshots15 (outDir); return 0; }
    if (mode == "peaks") { peakCheck(); return 0; }
    if (mode == "quality") { t15::qualityTests(); std::printf ("\n%d failure(s)\n", hztest::failures); return hztest::failures == 0 ? 0 : 1; }
    if (mode == "review15") { t15::reviewRenders (outDir); return 0; }
    if (mode == "t15")
    {
        t15::planTests15(); t15::editTests15(); t15::randomTests (outDir); t15::soundTests15 (outDir); t15::presetTests(); t15::riserAndSessionTests();
        std::printf ("\n%d failure(s)\n", hztest::failures); return hztest::failures == 0 ? 0 : 1;
    }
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
    if (mode == "render" && argc >= 6)
    {
        const int st = juce::jlimit (0, numStyles - 1, juce::String (argv[2]).getIntValue());
        auto a = styleDemo (st, 44100.0, juce::String (argv[3]).getDoubleValue(), juce::String (argv[4]).getIntValue());
        writeWav (juce::File::getCurrentWorkingDirectory().getChildFile (argv[5]), a, 44100.0);
        return 0;
    }
    if (mode == "demos") { demos (outDir); return hztest::failures == 0 ? 0 : 1; }
    if (mode == "sound") { soundTests (outDir); std::printf ("\n%d failure(s)\n", hztest::failures); return hztest::failures == 0 ? 0 : 1; }
    if (mode == "edit") { editTests (outDir); std::printf ("\n%d failure(s)\n", hztest::failures); return hztest::failures == 0 ? 0 : 1; }

    planTests();
    planTests11();
    planTests12();
    syncTests();
    clickTests();
    processorTests (outDir);
    styleTests();
    editTests (outDir);
    soundTests (outDir);
    demos (outDir);
    cpuTest();
    // 1.5
    t15::planTests15();
    t15::editTests15();
    t15::randomTests (outDir);
    t15::soundTests15 (outDir);
    t15::presetTests();
    t15::riserAndSessionTests();
    t15::qualityTests();
    limiterTests();
    myPresetTests();
    turnDownTests();
    if (argc < 3 || juce::String (argv[2]) != "quick") { snapshots (outDir); t15::snapshots15 (outDir); }
    if (hztest::env ("HZ_KEY_PRO").isNotEmpty())
        hztest::runLicenceTests<APP> ("autoroll", [] (APP& p) { return p.unlocked.load(); });
    else
        std::printf ("\nLICENCE TESTS skipped (no HZ_KEY_* test keys / HZ_TEST_SERVER in the environment)\n");

    std::printf ("\n%s: %d failure(s)\n", hztest::failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", hztest::failures);
    return hztest::failures == 0 ? 0 : 1;
}
