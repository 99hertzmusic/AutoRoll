// AutoRoll 1.5 tests: BAR FILLS / crash lead-in / kick 1/16 entry / riser length (plan), your-edits-win spans + per-hit
// TUNE (edit layer), RANDOM per part + NEW ROLL (determinism per seed, locks, undo, save / load, ranges, crop, mute,
// edits win, no kick after the drop, no clipping), the knob dice, RANDOM SOUNDS (same pack, level match, SIMILAR,
// missing files), PRESETS (all 22, references hit by hit, free gating), the RISER lane's MUTE / SOLO, old sessions;
// the QUALITY CHECK (30 NEW ROLLs per style against the real-build stats) and the 1.5 review renders + snapshots.
// Included by Test/Main.cpp (uses its helpers).
#pragma once
#include <map>

namespace t15
{
using namespace roll;
using rnd::numParts;

inline std::vector<const Event*> laneEv (const Plan& p, int slot, uint8_t need = 0, uint8_t skip = 0)
{
    std::vector<const Event*> v;
    for (auto& e : p.events) if (e.slot == slot && (e.flags & need) == need && (e.flags & skip) == 0) v.push_back (&e);
    return v;
}

inline Plan planOf (APP& p, bool trim = false)
{
    auto e = p.effectiveSettings (p.unlocked.load());
    e.plan.bpm = p.hostBpm(); e.plan.beatsPerBar = 4.0;
    Plan q; build (e.plan, q);
    applyEdits (q, p.canEdit() ? p.currentEdits() : nullptr, trim);
    return q;
}

inline std::vector<std::pair<juce::String, float>> allParams (APP& p)
{
    std::vector<std::pair<juce::String, float>> v;
    for (auto* prm : p.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm)) v.push_back ({ r->getParameterID(), r->getValue() });
    return v;
}

inline juce::String sig (APP& p)
{
    juce::String s;
    for (auto& [id, v] : allParams (p)) s << id << "=" << juce::String (v, 6) << " ";
    for (int i = 0; i < numSlots; ++i) s << p.source (i).builtin << ":" << p.source (i).path << " ";
    return s;
}

inline juce::uint64 hashRender (APP& p, double bpm = 126.0)
{
    const auto pl = planOf (p, true);
    return audioHash (p.renderOffline (48000.0, bpm, pl.cropStart() - 1.0, pl.len + 8.0, true));
}

// ── A. Plan ─────────────────────────────────────────────────────────────────
inline void planTests15()
{
    std::printf ("\n== 1.5 BAR FILLS, crash lead-in, kick 1/16 entry, riser length ==\n");
    {
        Settings s; s.lengthBars = 8; s.startDiv = 8; s.endDiv = 8;   // a steady 1/8 roll
        Plan a; build (s, a);
        bool none = true; for (auto& e : a.events) none &= (e.flags & evFill) == 0;
        expect (none, "BAR FILLS off (the default): no fill hits (1.4 plans unchanged)");
        s.barFills = 2; s.barFillLen = 1; s.barFillRate = bf16;
        Plan b; build (s, b);
        auto f = laneEv (b, snare, evFill);
        bool where = ! f.empty(), gridOk = true, noRoll = true;
        for (auto* e : f)
        {
            const double bar = std::floor (e->ppq / 4.0) + 1.0;   // the window [bar*4 - 1, bar*4)
            where &= ((int) bar == 2 || (int) bar == 4 || (int) bar == 6) && e->ppq >= bar * 4.0 - 1.0 - 1.0e-9;
            gridOk &= std::abs (e->ppq / 0.25 - std::round (e->ppq / 0.25)) < 1.0e-6;
        }
        for (auto& e : b.events) if ((e.flags & evFill) == 0 && e.slot == snare)
            for (double w : { 7.0, 15.0, 23.0 }) noRoll &= ! (e.ppq >= w - 1.0e-9 && e.ppq < w + 1.0 - 1.0e-9);
        expect (where && gridOk && noRoll && f.size() == 12, "EVERY 2 BARS, 1 BEAT, 1/16: 4 hits at the end of bars 2, 4, 6 (not 8: the drop), the roll steps aside (" + juce::String ((int) f.size()) + ")");
        float lvlMin = 1.0f, lvlMax = 0.0f; for (auto* e : f) { lvlMin = std::min (lvlMin, e->gain); lvlMax = std::max (lvlMax, e->gain); }
        expect (lvlMax <= 1.0f && lvlMax / std::max (1.0e-6f, lvlMin) > 1.2f, "fill hits: the beat accented + a small crescendo, never over full level");
        s.barFillRate = bf16T; Plan c; build (s, c);
        auto t3 = laneEv (c, snare, evFill);
        expect (t3.size() == 18 && std::abs (t3[1]->ppq - t3[0]->ppq - 1.0 / 6.0) < 1.0e-6, "1/16T: 6 hits a beat");
        s.barFillRate = bfFlams; Plan d; build (s, d);
        expect (laneEv (d, snare, evFill | evGrace).size() == 6 && laneEv (d, snare, evFill, evGrace).size() == 6, "FLAMS: 1/8 flams, a grace note before each");
        s.barFillRate = bfPickup; Plan e; build (s, e);
        auto pk = laneEv (e, snare, evFill);
        expect (pk.size() == 9 && std::abs (pk[0]->ppq - 7.25) < 1.0e-9, "PICKUP: 3 hits into the bar (the rest of the window silent)");
        s.barFillRate = bf16; s.barFillVoice = bfPerc; Plan g; build (s, g);
        expect (laneEv (g, fill, evFill).size() == 12 && laneEv (g, snare, evFill).empty(), "on PERC: the fills play on the FILL / TOM slot (a run, high to low)");
        s.barFillVoice = bfRollVoice; s.barFills = 1; s.barFillGrow = true; Plan h; build (s, h);
        auto gr = laneEv (h, snare, evFill);
        int late = 0; for (auto* x : gr) late += x->ppq >= 24.0;
        expect (! gr.empty() && late == 8 && std::abs (gr.front()->ppq - 15.0) < 1.0e-9, "GROWS: every 4 bars, then every bar and twice as long in the last quarter (bar 7: 2 beats)");
        Settings fast; fast.lengthBars = 4; fast.startDiv = 16; fast.endDiv = 16; fast.barFills = 3; fast.barFillRate = bf16; Plan k; build (fast, k);
        fast.barFillRate = bfFlams; Plan k2; build (fast, k2);
        expect (laneEv (k, snare, evFill).empty() && ! laneEv (k2, snare, evFill).empty(), "a 1/16 fill over a 1/16 roll adds nothing (skipped); flams over it do play");
        Settings gap = s; gap.fill = fillGap; gap.fillLen = 3; gap.barFills = 3; gap.barFillGrow = false; Plan m; build (gap, m);
        bool clear = true; for (auto& x : m.events) clear &= ! ((x.flags & evFill) && x.ppq >= m.fillStart - 1.0e-9);
        expect (clear, "bar fills keep clear of the END FILL / GAP");
    }
    {
        Settings s; s.lengthBars = 4; s.kick = kickRollEnd; s.kickRollBars = 2;
        auto firstFast = [] (const Plan& p) { auto k = laneEv (p, kick); for (size_t i = 1; i < k.size(); ++i) if (k[i]->ppq - k[i - 1]->ppq < 0.3) return k[i - 1]->ppq; return -1.0; };
        Plan a; build (s, a); s.kickFast = 1; Plan b; build (s, b); s.kickFast = 2; Plan c; build (s, c);
        expect (std::abs (firstFast (a) - 14.0) < 1.0e-9 && std::abs (firstFast (b) - 15.0) < 1.0e-9 && std::abs (firstFast (c) - 12.0) < 1.0e-9,
                "kick roll's 1/16 entry: the last 2 beats (1.2), the last beat, the last bar");
        Settings cs; cs.lengthBars = 8; cs.crash = true; cs.crashBuild = 1; cs.crashLead = 1; Plan d; build (cs, d);
        std::vector<double> lead; for (auto* e : laneEv (d, crash)) if (e->ppq < 28.0) lead.push_back (e->ppq);
        expect (lead == std::vector<double> { 4.0, 12.0, 20.0, 24.0 }, "crash lead-in: every 2 bars, then every bar, then 1/4s");
        cs.crashLead = 2; Plan e2; build (cs, e2);
        int before = 0; for (auto* e : laneEv (e2, crash)) before += e->ppq < 28.0;
        expect (before == 0, "crash lead-in ONLY THE 1/4S: nothing before them");
        Settings rs; rs.lengthBars = 8; rs.riser = 1.0f; rs.riserLen = 2; Plan r; build (rs, r);
        expect (r.riserLevel (23.9) == 0.0f && r.riserLevel (24.1) > 0.0f && r.riserLevel (31.9) > 0.95f, "RISER length LAST 2 BARS: silent before, full at the drop");
        rs.riserLen = 0; Plan r0; build (rs, r0);
        expect (r0.riserLevel (16.0) == (float) std::pow (0.5, 2.0), "RISER length WHOLE ROLL = 1.4's curve exactly");
    }
}

// ── B. Edit layer: spans, TUNE, regenLane ───────────────────────────────────
inline void editTests15()
{
    std::printf ("\n== 1.5 your edits win, per-hit TUNE ==\n");
    Settings s; s.lengthBars = 4; s.startDiv = 8; s.endDiv = 16;
    Plan gen; build (s, gen);
    Edits ed;
    addHit (ed, gen, snare, 5.1);
    expect (ed.spans[snare].size() == 1 && inSpans (ed.spans[snare], 5.1) && ! inSpans (ed.spans[snare], 6.0), "ADD marks your stretch (a 1/64 either side)");
    changeTune (ed, gen, { { snare, 5.1 } }, 7.0f);
    expect (std::abs (ed.hits[snare][(size_t) findHit (ed.hits[snare], 5.1)].semisOff - 7.0f) < 1.0e-6, "TUNE +7: the hit's own semitones");
    Plan withT = gen; applyEdits (withT, &ed, false);
    bool tunedEv = false; for (auto& e : withT.events) tunedEv |= e.slot == snare && std::abs (e.ppq - 5.1) < 1.0e-9 && e.semis > 6.9f;
    expect (tunedEv, "the tuned hit plays 7 st up (on top of PITCH)");
    setRate (ed, gen, 1u << snare, 8.0, 12.0, 32);
    Settings s2 = s; s2.startDiv = 16; s2.endDiv = 32; Plan gen2; build (s2, gen2);
    regenLane (ed, gen2, snare);
    bool kept = findHit (ed.hits[snare], 5.1) >= 0, near = false, stepKept = true, newOutside = false;
    for (auto& h : ed.hits[snare])
    {
        if (std::abs (h.ppq - 5.1) > 1.0e-9 && std::abs (h.ppq - 5.1) < spanPad) near = true;
        if (h.ppq >= 8.0 && h.ppq < 12.0) stepKept &= std::abs (h.ppq / 0.125 - std::round (h.ppq / 0.125)) < 1.0e-6;
        if (h.ppq >= 0.0 && h.ppq < 4.0 && std::abs (h.ppq / 0.25 - std::round (h.ppq / 0.25)) < 1.0e-6 && std::abs (std::fmod (h.ppq, 0.5) - 0.25) < 1.0e-6) newOutside = true;
    }
    expect (kept && ! near && stepKept && newOutside, "RANDOM re-makes the lane around your edits: your hit + your SET STEP stay, the new roll fills the rest");
    Edits gened; materialise (gened, gen, snare);
    regenLane (gened, gen2, snare);
    expect (! gened.edited[snare], "a lane nobody edited by hand (a preset's) goes back to following the dials");
    Edits mv; addHit (mv, gen, kick, 2.0); mv.spans[kick].clear(); std::vector<HitKey> mk { { kick, 2.0 } }; moveHits (mv, gen, mk, 0.5);
    expect (inSpans (mv.spans[kick], 2.0) && inSpans (mv.spans[kick], 2.5), "MOVE marks where it was and where it went");
}

// ── C-J. RANDOM / NEW ROLL ──────────────────────────────────────────────────
inline bool inRange (float v, const float* r, float tol) { return v >= std::min (r[0], r[1]) - tol && v <= std::max (r[0], r[1]) + tol; }

inline juce::String rangeProblems (APP& p, int st)
{
    const auto& R = rnd::styleRanges()[(size_t) st];
    juce::String bad;
    auto ci = [&p] (const char* id) { return (int) std::lround (p.param (id)); };
    auto w = [] (const rnd::W& x, int i) { return i >= 0 && i < 8 && x[(size_t) i] > 0.0f; };
    if (! inRange (p.param ("swing"), R.swing, 0.51f)) bad << "swing ";
    if (! inRange (p.param ("velocity"), R.vel, 0.26f)) bad << "velocity ";
    if (! inRange (p.param ("curve") / 100.0f, R.curve, 0.006f)) bad << "curve ";
    if (! inRange (p.param ("pitch"), R.pitch, 0.26f)) bad << "pitch ";
    if (! inRange (p.param ("filter") / 100.0f, R.filter, 0.006f)) bad << "filter ";
    if (! inRange (p.param ("space") / 100.0f, R.space, 0.006f)) bad << "space ";
    if (! inRange (p.param ("width") / 100.0f, R.width, 0.006f)) bad << "width ";
    if (! inRange (p.param ("riser") / 100.0f, R.riser, 0.006f)) bad << "riser ";
    if (! w (R.start, ci ("startRate"))) bad << "start ";
    if (! w (R.feel, ci ("velShape"))) bad << "feel ";
    if (! w (R.trip, ci ("triplet"))) bad << "triplet ";
    if (! w (R.kick, ci ("kick"))) bad << "kick ";
    if (! (w (R.fill, ci ("fill")) || (ci ("fill") == fillToms && R.perc[1] > 0.0f))) bad << "fill ";
    if (ci ("voice") == 1 && R.clap[2] <= 0.0f) bad << "voice-clap ";
    if (ci ("voice") == 2 && R.perc[3] <= 0.0f) bad << "voice-perc ";
    if (ci ("barFills") > 0 && ! (w (R.every, ci ("barFills")) || R.perc[2] > 0.0f)) bad << "barFills ";
    if (ci ("barFills") > 0 && ! w (R.bfRate, ci ("barFillRate")) && ! (ci ("barFillRate") == 0 && R.perc[2] > 0.0f)) bad << "barFillRate ";
    return bad;
}

inline void randomTests (const juce::File& outDir)
{
    std::printf ("\n== 1.5 RANDOM + NEW ROLL ==\n");
    {   // determinism per seed
        auto a = makeProc (hz::LicenceInfo::pro), b = makeProc (hz::LicenceInfo::pro), c = makeProc (hz::LicenceInfo::pro);
        for (auto* p : { a.get(), b.get(), c.get() }) { p->applyStyle (5); p->setRandomSeed (p == c.get() ? 99 : 42); }
        for (int i = 0; i < 3; ++i) { a->newRoll (false); b->newRoll (false); c->newRoll (false); }
        a->randomPart (rnd::pRoll, false); b->randomPart (rnd::pRoll, false); c->randomPart (rnd::pRoll, false);
        expect (sig (*a) == sig (*b) && hashRender (*a) == hashRender (*b), "the same seed gives the same rolls (dials, sounds, audio)");
        expect (sig (*a) != sig (*c), "a different seed gives different rolls");
        // saved with the session: after a reload the next press is the same as without the reload
        juce::MemoryBlock mb; a->getStateInformation (mb);
        auto r = makeProc (hz::LicenceInfo::pro); r->setStateInformation (mb.getData(), (int) mb.getSize());
        expect (sig (*r) == sig (*a) && hashRender (*r) == hashRender (*a), "a NEW ROLL comes back identically after a reload");
        a->newRoll (false); r->newRoll (false);
        expect (sig (*r) == sig (*a) && r->randomCount() == a->randomCount(), "... and the next press after the reload is the same as without it (seed + count saved)");
    }
    {   // one undo step, redo
        auto p = makeProc (hz::LicenceInfo::pro); p->applyStyle (0); p->setRandomSeed (7);
        const auto h0 = hashRender (*p); const auto s0 = sig (*p);
        p->newRoll (false);
        const auto h1 = hashRender (*p); const auto s1 = sig (*p);
        expect (h1 != h0, "NEW ROLL changes the roll");
        p->undoEdit();
        expect (sig (*p) == s0 && hashRender (*p) == h0, "NEW ROLL is ONE undo step (dials, sounds, edits back exactly)");
        p->redoEdit();
        expect (sig (*p) == s1 && hashRender (*p) == h1, "REDO brings the NEW ROLL back exactly");
        for (int part = 0; part < numParts; ++part)
        {
            const auto b = sig (*p);
            p->randomPart (part, false);
            p->undoEdit();
            if (sig (*p) != b) { expect (false, juce::String ("RANDOM ") + rnd::partNames[part] + " undoes in one step"); break; }
            if (part == numParts - 1) expect (true, "every part's RANDOM undoes in one step (all 11)");
        }
    }
    {   // locks
        auto p = makeProc (hz::LicenceInfo::pro); p->applyStyle (0); p->setRandomSeed (3);
        p->setPartLocked (rnd::pRoll, true); p->setPartLocked (rnd::pKick, true); p->setSoundLocked (snare, true);
        const float st = p->param ("startRate"), en = p->param ("endRate"), cu = p->param ("curve"), k = p->param ("kick");
        bool held = true, otherMoved = false; const auto sn = p->source (snare);
        for (int i = 0; i < 12; ++i)
        {
            const float sw = p->param ("barFills");
            p->newRoll (false);
            held &= p->param ("startRate") == st && p->param ("endRate") == en && p->param ("curve") == cu && p->param ("kick") == k
                    && p->source (snare).builtin == sn.builtin && p->source (snare).path == sn.path;
            otherMoved |= p->param ("barFills") != sw;
        }
        expect (held && otherMoved, "LOCK: NEW ROLL leaves the locked ROLL, KICK and SNARE sound alone (the rest changes)");
        expect (! p->randomPart (rnd::pRoll, false), "the dice of a locked part does nothing");
        juce::MemoryBlock mb; p->getStateInformation (mb);
        auto q = makeProc (hz::LicenceInfo::pro); q->setStateInformation (mb.getData(), (int) mb.getSize());
        expect (q->isPartLocked (rnd::pRoll) && q->isPartLocked (rnd::pKick) && ! q->isPartLocked (rnd::pClap) && q->isSoundLocked (snare) && ! q->isSoundLocked (kick),
                "locks are saved with the session");
        p->setPartLocked (rnd::pSounds, true);
        bool all = true; for (int s = 0; s < numSlots; ++s) all &= p->isSoundLocked (s);
        expect (all && p->isPartLocked (rnd::pSounds), "the SOUNDS padlock locks all five sounds");
    }
    {   // crop + mute / solo respected
        auto p = makeProc (hz::LicenceInfo::pro); p->applyStyle (0); p->setRandomSeed (11);
        p->edit ([] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 8.0, g.len); });
        p->muteSolo (kick, false); p->muteSolo (clap, true);
        const float k = p->param ("kick"), kb = p->param ("kickRollBars");
        for (int i = 0; i < 6; ++i) p->newRoll (false);
        expect (p->currentEdits() != nullptr && std::abs (p->currentEdits()->markFrom - 8.0) < 1.0e-9 && p->currentEdits()->markTo < 0.0, "NEW ROLL keeps the crop");
        expect (p->isMuted (kick) && p->isSoloed (clap) && p->param ("kick") == k && p->param ("kickRollBars") == kb, "NEW ROLL keeps MUTE / SOLO and leaves a muted lane (KICK) as it was");
    }
    {   // your edits win
        auto p = makeProc (hz::LicenceInfo::pro); p->applyStyle (1); p->setRandomSeed (5);
        p->edit ([] (Edits& x, const Plan& g) { return addHit (x, g, snare, 6.1); });
        p->edit ([] (Edits& x, const Plan& g) { return changeLevel (x, g, { { snare, 6.1 } }, -9.0f); });
        const float g0 = p->currentEdits()->hits[snare][(size_t) findHit (p->currentEdits()->hits[snare], 6.1)].gain;
        bool ok = true;
        for (int i = 0; i < 5; ++i)
        {
            p->randomPart (i % 2 ? rnd::pRoll : rnd::pBarFills, false);
            const auto pl = planOf (*p);
            int at = 0, near = 0;
            for (auto& e : pl.events) if (e.slot == snare) { if (std::abs (e.ppq - 6.1) < 1.0e-9) { ++at; ok &= std::abs (e.gain - g0) < 1.0e-6; } else if (std::abs (e.ppq - 6.1) < spanPad) ++near; }
            ok &= at == 1 && near == 0;
        }
        p->newRoll (false);
        ok &= findHit (p->currentEdits()->hits[snare], 6.1) >= 0;
        expect (ok, "your edits win: a hit you added + levelled stays (same level) through RANDOM ROLL / BAR FILLS / NEW ROLL, nothing lands on it");
        // a 1.4 session's edited lane (no record of where): all of it is yours
        auto o = makeProc (hz::LicenceInfo::pro); o->applyStyle (0);
        o->edit ([] (Edits& x, const Plan& g) { return deleteHits (x, g, { { snare, 0.0 } }); });
        juce::MemoryBlock mb; o->getStateInformation (mb);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        if (auto* ev = xml->getChildByName ("Edits")) { ev->removeAttribute ("v15"); for (auto* l : ev->getChildIterator()) l->removeAttribute ("spans"); }
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        auto n = makeProc (hz::LicenceInfo::pro); n->setStateInformation (old.getData(), (int) old.getSize());
        const auto before = n->currentEdits()->hits[snare].size();
        n->randomPart (rnd::pRoll, false);
        expect (n->currentEdits() != nullptr && n->currentEdits()->edited[snare] && n->currentEdits()->hits[snare].size() == before, "a lane edited before 1.5 is all yours: RANDOM leaves it as it is");
    }
    {   // ranges: 40 NEW ROLLs per style stay inside the style's real ranges
        int bad = 0; juce::String what;
        for (int st = 0; st < numStyles; ++st)
        {
            auto p = makeProc (hz::LicenceInfo::pro); p->applyStyle (st); p->setRandomSeed (1000 + (juce::uint64) st);
            for (int i = 0; i < 40; ++i)
            {
                p->newRoll (i % 4 == 3);
                const auto r = rangeProblems (*p, st);
                if (r.isNotEmpty()) { ++bad; if (what.length() < 200) what << styles[st].name << ": " << r << "; "; }
            }
        }
        expect (bad == 0, "560 NEW ROLLs (40 per style, some SHIFT): every dial inside its style's measured range " + what);
    }
    {   // the knob dice
        auto p = makeProc (hz::LicenceInfo::pro); p->applyStyle (2); p->setRandomSeed (9);
        bool ok = true;
        for (int i = 0; i < 30; ++i) { p->randomKnob ("swing"); ok &= p->param ("swing") >= 55.0f - 0.01f && p->param ("swing") <= 67.0f + 0.01f; }
        const float before = p->param ("pitch");
        p->randomKnob ("pitch"); p->undoEdit();
        expect (ok && p->param ("pitch") == before, "knob dice: UK GARAGE swing stays 55-67 %; one undo step");
        p->setParam ("kickFilter", 2.0f); p->randomKnob ("kickCutoff");
        expect (p->param ("kickCutoff") >= 79.0f && p->param ("kickCutoff") <= 1501.0f, "knob dice on a high-pass cutoff stays 80 Hz - 1.5 kHz");
    }
    {   // free: no RANDOM
        auto p = makeProc (hz::LicenceInfo::none);
        const auto s0 = sig (*p);
        expect (! p->newRoll (false) && ! p->randomPart (rnd::pRoll, false) && ! p->randomKnob ("curve") && ! p->randomSound (snare, false) && sig (*p) == s0,
                "free: NEW ROLL, RANDOM, the knob dice and RANDOM SOUNDS are the upgrade (nothing changes)");
    }
    juce::ignoreUnused (outDir);
}

// ── RANDOM SOUNDS ───────────────────────────────────────────────────────────
inline void soundTests15 (const juce::File& outDir)
{
    std::printf ("\n== 1.5 RANDOM SOUNDS ==\n");
    auto lib = outDir.getChildFile ("random-sounds-lib");
    lib.deleteRecursively();
    const char* packs[] = { "Tech House Pack A", "Garage Kit B" };
    const char* sub[] = { "Snares", "Claps", "Cymbals", "Kicks", "Toms and Percussion" };
    const char* kind[] = { "Snare", "Clap", "Crash", "Kick", "Tom" };
    {
        auto w = makeProc (hz::LicenceInfo::pro);
        for (int pk = 0; pk < 2; ++pk)
            for (int slot = 0; slot < numSlots; ++slot)
                for (int i = 0; i < AutoRollAudioProcessor::numBuiltins (slot); ++i)
                {
                    if ((i + pk) % 2) continue;   // each pack gets half the sounds
                    w->loadBuiltin (slot, i);
                    auto smp = w->current (slot);
                    auto dir = lib.getChildFile (packs[pk]).getChildFile (sub[slot]); dir.createDirectory();
                    auto f = dir.getChildFile (juce::String (kind[slot]) + " " + juce::String (pk) + juce::String (i) + ".wav");
                    juce::AudioBuffer<float> b (smp->data); b.applyGain (pk == 0 ? 0.5f : 1.0f);
                    juce::WavAudioFormat wf; std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
                    std::unique_ptr<juce::AudioFormatWriter> wr (wf.createWriterFor (os.get(), smp->rate, 2, 24, {}, 0)); os.release();
                    wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                }
        w->library->addFolder (lib);
        w->library->waitUntilIdle (30000);
        hztest::pump (300);
    }
    auto p = makeProc (hz::LicenceInfo::pro); p->applyStyle (0); p->setRandomSeed (21);
    int fromLib = 0, samePack = 0, packCount = 0, matched = 0, checked = 0;
    for (int i = 0; i < 24; ++i)
    {
        float before[numSlots]; for (int s = 0; s < numSlots; ++s) before[s] = p->slotLoudnessDb (s);
        p->randomPart (rnd::pSounds, false);
        juce::String snarePack = p->source (snare).path.isNotEmpty() ? juce::File (p->source (snare).path).getParentDirectory().getParentDirectory().getFileName() : juce::String();
        for (int s = 0; s < numSlots; ++s)
        {
            const auto src = p->source (s);
            if (src.path.isNotEmpty()) { ++fromLib; if (snarePack.isNotEmpty() && s != snare) { ++packCount; samePack += juce::File (src.path).getParentDirectory().getParentDirectory().getFileName() == snarePack; } }
            const float lv = p->param (s == snare ? "snareLevel" : s == clap ? "clapLevel" : s == crash ? "crashLevel" : s == kick ? "kickLevel" : "fillLevel");
            if (lv > -23.9f && lv < 5.9f) { ++checked; matched += std::abs (p->slotLoudnessDb (s) - before[s]) <= 1.5f; }
        }
    }
    expect (fromLib > 20, "RANDOM SOUNDS draws on your DRUM FINDER folders (" + juce::String (fromLib) + " picks)");
    expect (packCount > 0 && samePack >= packCount * 7 / 10, "a kit from one pack where it can: " + juce::String (samePack) + " of " + juce::String (packCount) + " came from the snare's pack");
    expect (checked > 0 && matched == checked, "level-matched within 1.5 dB: " + juce::String (matched) + " / " + juce::String (checked));
    {
        p->randomSound (kick, false);
        const auto cur = p->current (kick);
        p->randomSound (kick, true);
        expect (p->source (kick).path.isNotEmpty() && p->current (kick) != cur, "SHIFT on a slot's dice: a SIMILAR sound from your folders");
    }
    {   // missing files: the kicks are gone from disk -> a built-in
        lib.getChildFile (packs[0]).getChildFile ("Kicks").deleteRecursively();
        lib.getChildFile (packs[1]).getChildFile ("Kicks").deleteRecursively();
        bool ok = true;
        for (int i = 0; i < 10; ++i) { p->randomSound (kick, false); ok &= p->current (kick) != nullptr && (p->source (kick).path.isEmpty() || juce::File (p->source (kick).path).existsAsFile()); }
        expect (ok, "a sound file that has gone missing falls back to a built-in");
    }
    {   // no library: the style's built-ins
        auto q = makeProc (hz::LicenceInfo::pro); q->applyStyle (9); q->setRandomSeed (2);
        juce::ignoreUnused (q);
        int brk = 0;
        for (int i = 0; i < 12; ++i) { q->randomSound (snare, false); brk += q->source (snare).path.isEmpty() && (q->source (snare).builtin == 5 || q->source (snare).builtin == 7 || q->source (snare).builtin == 1); }
        expect (brk >= 3, "JUNGLE's RANDOM snare leans on the break-type built-ins");
    }
    p->library->removeFolder (lib.getFullPathName());
    lib.deleteRecursively();
}

// ── Presets ─────────────────────────────────────────────────────────────────
inline void presetTests()
{
    std::printf ("\n== 1.5 PRESETS ==\n");
    expect (numPresets() == 22, "22 presets: 16 genre presets + 6 reference rolls");
    int refs = 0, frees = 0; std::set<int> styleSet;
    for (auto& pr : presets()) { refs += pr.ref != nullptr; frees += pr.free; if (! pr.ref) styleSet.insert (pr.style); }
    expect (refs == 6 && frees == 3 && styleSet.size() >= 12, "6 references, 3 free (tech house), the genre presets cover 12+ styles");
    bool allOk = true; juce::String bad;
    for (int i = 0; i < numPresets(); ++i)
    {
        auto p = makeProc (hz::LicenceInfo::pro);
        p->applyStyle (13);
        const auto s0 = sig (*p); const auto h0 = hashRender (*p);
        const auto& pr = presets()[(size_t) i];
        bool ok = p->loadPreset (i) && (int) std::lround (p->param ("style")) == pr.style && p->currentPreset() == i;
        for (auto& d : pr.dials) ok &= std::abs (p->param (d.id) - d.v) < 0.51f;
        const auto pl = planOf (*p);
        ok &= rms (p->renderOffline (48000.0, pr.bpm, -1.0, pl.len + 4.0, true)) > 1.0e-3;
        if (pr.ref != nullptr)
        {
            int n = 0; for (int s = 0; s < numSlots; ++s) if (p->currentEdits()->edited[(size_t) s]) n += (int) p->currentEdits()->hits[(size_t) s].size();
            ok &= n == pr.refCount;
        }
        else
        {
            int fills = 0; for (auto& e : pl.events) fills += (e.flags & evFill) != 0;
            ok &= fills > 0;   // every genre preset has bar fills
        }
        ok &= p->undoEdit() && sig (*p) == s0 && hashRender (*p) == h0;
        if (! ok) { allOk = false; bad << pr.name << " "; }
    }
    expect (allOk, "every preset loads (style + dials + hits), plays, has its bar fills / reference hits, and is ONE undo step " + bad);
    {
        auto p = makeProc (hz::LicenceInfo::pro);
        int d2 = -1; for (int i = 0; i < numPresets(); ++i) if (juce::String (presets()[(size_t) i].name) == "PITCH DIVE ROLL") d2 = i;
        p->loadPreset (d2);
        const auto pl = planOf (*p);
        float lo = 0.0f, last = 0.0f; for (auto& e : pl.events) if (e.slot == snare) { lo = std::min (lo, e.semis); last = e.semis; }
        expect (lo < -23.0f && last > -14.0f && last < -11.0f, "PITCH DIVE ROLL: per-hit tune dives to -23.5 st and swoops back up (" + juce::String (lo, 1) + " / " + juce::String (last, 1) + ")");
        int d1 = -1; for (int i = 0; i < numPresets(); ++i) if (juce::String (presets()[(size_t) i].name) == "KICK PITCH RAMP") d1 = i;
        p->loadPreset (d1);
        const auto p1 = planOf (*p);
        int kicks = 0, snares = 0; float sag = 0.0f, top = 0.0f;
        for (auto& e : p1.events) { if (e.slot == kick) { ++kicks; if (e.ppq < 24.0) sag = std::min (sag, e.semis); top = e.semis; } snares += e.slot == snare; }
        expect (kicks == 80 && snares == 0 && sag < -3.0f && top > 7.0f, "KICK PITCH RAMP: 80 kicks over 8 bars, the sag (-3.8 st) then the climb (+7.9 st), no snare");
        // everything editable afterwards
        expect (p->edit ([] (Edits& x, const Plan& g) { return addHit (x, g, kick, 1.25); }), "a reference preset is editable (add a hit)");
    }
    {   // free
        auto p = makeProc (hz::LicenceInfo::none);
        expect (p->loadPreset (0) && p->loadPreset (1) && p->loadPreset (2) && ! p->loadPreset (3) && ! p->loadPreset (21), "free: GROOVE HOLD, FLAM TURNAROUND, TRIPLET TAG load; the others need the upgrade");
        p->loadPreset (0);
        expect (p->effectiveSettings (false).plan.barFills == 2 && ! p->usesUpgradeSettings(), "free plays the free presets' bar fills (and it isn't flagged as upgrade settings)");
        p->setParam ("barFillRate", (float) bf32);
        expect (p->effectiveSettings (false).plan.barFills == 0 && p->usesUpgradeSettings(), "other BAR FILLS settings are saved but play only after the upgrade");
    }
}

// ── RISER lane M / S, old sessions ──────────────────────────────────────────
inline void riserAndSessionTests()
{
    std::printf ("\n== 1.5 RISER lane, old sessions ==\n");
    auto p = makeProc (hz::LicenceInfo::pro); p->applyStyle (13);
    auto all = p->renderOffline (48000.0, 128.0, -1.0, 36.0, true);
    p->muteSolo (AutoRollAudioProcessor::riserLane, false);
    auto noRiser = p->renderOffline (48000.0, 128.0, -1.0, 36.0, true);
    p->muteSolo (AutoRollAudioProcessor::riserLane, false);
    p->muteSolo (AutoRollAudioProcessor::riserLane, true);
    auto onlyRiser = p->renderOffline (48000.0, 128.0, -1.0, 36.0, true);
    double d = 0.0; for (int c = 0; c < 2; ++c) for (int i = 0; i < all.getNumSamples(); ++i) d = std::max (d, (double) std::abs (all.getSample (c, i) - noRiser.getSample (c, i) - onlyRiser.getSample (c, i)));
    expect (rms (onlyRiser) > 1.0e-3 && ! sameAudio (all, noRiser) && d < 1.0e-3, "RISER M / S: mute takes the riser out, solo leaves only it (all = rest + riser, diff " + juce::String (d, 6) + ")");
    p->undoEdit(); p->undoEdit(); p->undoEdit();
    expect (! p->isMuted (AutoRollAudioProcessor::riserLane) && ! p->isSoloed (AutoRollAudioProcessor::riserLane), "RISER M / S are undoable like the other lanes");
    // a 1.4 session (none of the 1.5 dials) loads exactly as before
    auto o = makeProc (hz::LicenceInfo::pro); o->applyStyle (0); o->setParam ("curve", 61.0f);
    const auto h0 = hashRender (*o);
    juce::MemoryBlock mb; o->getStateInformation (mb);
    auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
    for (auto* id : { "barFills", "barFillLen", "barFillRate", "barFillVoice", "barFillGrow", "crashLead", "kickFast", "riserLen", "riserMute", "riserSolo" })
        for (auto* c = xml->getFirstChildElement(); c != nullptr; c = c->getNextElement()) if (c->getStringAttribute ("id") == id) { xml->removeChildElement (c, true); break; }
    for (auto* a : { "randSeed", "randCount", "partLocks", "soundLocks", "preset" }) xml->removeAttribute (a);
    xml->setAttribute ("version", "1.4.0");
    juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
    auto n = makeProc (hz::LicenceInfo::pro); n->applyStyle (7); n->loadPreset (8);
    n->setStateInformation (old.getData(), (int) old.getSize());
    expect (hashRender (*n) == h0 && n->param ("barFills") == 0.0f && n->currentPreset() == -1, "a 1.4 session opens bit-identically (no bar fills, no preset)");
}

// ── QUALITY CHECK: 30 NEW ROLLs per style against the real-build stats ──────
struct QcResult { int pass = 0, total = 0; std::map<juce::String, int> fails; };

inline juce::String qcRoll (APP& p, int st)
{
    const auto& R = rnd::styleRanges()[(size_t) st];
    juce::String bad;
    const auto pl = planOf (p);
    const auto& s = pl.s;
    const int voice = rollVoice (s);
    const double bpb = s.beatsPerBar, end = std::min (pl.fillStart, pl.len);
    // rates: never faster than 1/64 on one sound (flam grace notes aside), the ladder inside the style's set
    for (int slot = 0; slot < numSlots; ++slot)
    {
        auto v = laneEv (pl, slot, 0, evGrace);
        for (size_t i = 1; i < v.size(); ++i) if (v[i]->ppq - v[i - 1]->ppq < 0.0625 - 1.0e-6) { bad << "clash(" << slotNames[slot] << ") "; break; }
    }
    if (R.start[(size_t) juce::jlimit (0, 3, (int) std::lround (p.param ("startRate")))] <= 0.0f) bad << "rate ";
    // the roll's own hits
    std::vector<double> t, db;
    for (auto& e : pl.events) if (e.slot == voice && (e.flags & evRoll) && ! (e.flags & (evLayer | evFill | evGrace))) { t.push_back (e.ppq); db.push_back (20.0 * std::log10 (std::max (1.0e-6f, e.gain))); }
    if (t.size() < 8) return bad + "too-few-hits ";
    // accent variance: what's left after a moving average (real builds: never flat, ~4-7 dB spread at most)
    {
        double ss = 0.0; int n = 0;
        for (size_t i = 0; i < db.size(); ++i)
        {
            double m = 0.0; int k = 0;
            for (size_t j = (size_t) std::max (0, (int) i - 4); j < std::min (db.size(), i + 5); ++j) { m += db[j]; ++k; }
            ss += std::pow (db[i] - m / k, 2.0); ++n;
        }
        const double sd = std::sqrt (ss / std::max (1, n));
        const bool ramp = s.velShape == velRamp;
        if ((! ramp && sd < 0.8) || sd > 8.0) bad << "accents(" << juce::String (sd, 1) << ") ";
    }
    // level rise: first bar vs the last bar before the end fill
    {
        // the first vs the last quarter of the roll, at most a bar (an 8-bar build: its first and last bar)
        const double w = juce::jlimit (1.0, bpb, end / 4.0);
        double a = 0.0, b = 0.0; int na = 0, nb = 0;
        for (size_t i = 0; i < t.size(); ++i) { if (t[i] < w) { a += db[i]; ++na; } if (t[i] >= end - w && t[i] < end) { b += db[i]; ++nb; } }
        if (na && nb)
        {
            const double rise = b / nb - a / na;
            if (rise < R.rise[0] - 0.5 || rise > R.rise[1] + 0.5) bad << "rise(" << juce::String (rise, 1) << ") ";
        }
    }
    // the kick: never after the drop (one DROP HIT at most), never a 4/4 run
    {
        auto k = laneEv (pl, kick);
        for (auto* e : k) if (e->ppq > pl.len + 1.0e-9 || (e->ppq >= pl.len - 1.0e-9 && s.kick != kickDrop && s.kick != kickRollHit)) { bad << "kick-after-drop "; break; }
        int run = 1, best = 1;
        for (size_t i = 1; i < k.size(); ++i) { if (std::abs (k[i]->ppq - k[i - 1]->ppq - 1.0) < 1.0e-6) best = std::max (best, ++run); else run = 1; }
        if (best >= 4) bad << "4/4-kick ";
    }
    // the bar fills stay clear of the end fill
    for (auto& e : pl.events) if ((e.flags & evFill) && e.ppq >= pl.fillStart - 1.0e-9) { bad << "fill-overlap "; break; }
    // audio: the build rises (level + filter) and never clips
    {
        const double bpm = p.hostBpm();
        auto a = p.renderOffline (48000.0, bpm, 0.0, pl.len + 2.0 * bpb, true);
        const double spq = 48000.0 * 60.0 / bpm;
        auto rmsDb = [&] (double q0, double q1)
        {
            const int i0 = (int) (q0 * spq), i1 = std::min (a.getNumSamples(), (int) (q1 * spq));
            double ss = 0.0; for (int c = 0; c < 2; ++c) for (int i = i0; i < i1; ++i) ss += (double) a.getSample (c, i) * a.getSample (c, i);
            return 10.0 * std::log10 (std::max (1.0e-12, ss / std::max (1, 2 * (i1 - i0))));
        };
        if (rmsDb (end - bpb, end) - rmsDb (0.0, bpb) < 1.5) bad << "no-audio-rise ";
        const float peak = std::max (a.getMagnitude (0, 0, a.getNumSamples()), a.getMagnitude (1, 0, a.getNumSamples()));
        if (peak > 1.0f) bad << "clip ";
    }
    return bad;
}

inline std::vector<QcResult> qualityCheck (bool print)
{
    if (print) std::printf ("\n== 1.5 QUALITY CHECK: 30 NEW ROLLs per style vs the real builds ==\n");
    std::vector<QcResult> out ((size_t) numStyles);
    for (int st = 0; st < numStyles; ++st)
    {
        auto p = makeProc (hz::LicenceInfo::pro, 48000.0);
        p->setUiTempo (styles[st].bpm);
        p->applyStyle (st);
        p->setRandomSeed (0x5eed0000ull + (juce::uint64) st);
        auto& r = out[(size_t) st];
        for (int i = 0; i < 30; ++i)
        {
            p->newRoll (false);
            const auto bad = qcRoll (*p, st);
            ++r.total;
            if (bad.isEmpty()) ++r.pass;
            else { if (print && std::getenv ("AR_QC_DETAIL") != nullptr) std::printf ("    %s #%d: %s | %s | %s | len %d\n", styles[st].name, i, bad.toRawUTF8(), p->describePart (rnd::pRoll).toRawUTF8(), p->describePart (rnd::pEndFill).toRawUTF8(), (int) std::lround (p->param ("length")));
                   juce::StringArray w; w.addTokens (bad, " ", {}); w.removeEmptyStrings(); for (auto& x : w) ++r.fails[x.upToFirstOccurrenceOf ("(", false, false)]; }
        }
        if (print)
        {
            juce::String f; for (auto& [k, v] : r.fails) f << k << " x" << v << "  ";
            std::printf ("  %-15s %2d / %d pass  %s\n", styles[st].name, r.pass, r.total, f.toRawUTF8());
        }
    }
    return out;
}

inline void qualityTests()
{
    const auto q = qualityCheck (true);
    int pass = 0, total = 0, worst = 100;
    for (auto& r : q) { pass += r.pass; total += r.total; worst = std::min (worst, 100 * r.pass / std::max (1, r.total)); }
    expect (pass * 100 >= total * 95 && worst >= 85, "QUALITY CHECK: " + juce::String (pass) + " / " + juce::String (total) + " NEW ROLLs pass (" + juce::String (100.0 * pass / total, 1) + " %, worst style " + juce::String (worst) + " %)");
}

// ── 1.5 review renders (TO CHECK) ───────────────────────────────────────────
inline juce::AudioBuffer<float> renderBuild (APP& p, double bpm, bool subNote = true)
{
    p.setUiTempo (bpm);
    const auto pl = planOf (p, true);
    const double from = pl.cropStart() - 4.0, to = pl.len + 8.0;
    auto a = p.renderOffline (44100.0, bpm, from, to, true);
    if (subNote)
    {
        const double spq = 44100.0 * 60.0 / bpm;
        const int d0 = (int) std::lround ((pl.len - from) * spq);
        for (int i = d0; i < a.getNumSamples(); ++i)
        {
            const double t = (i - d0) / 44100.0;
            const double env = std::min (1.0, t / 0.03) * std::min (1.0, (a.getNumSamples() - i) / (44100.0 * 0.4));
            const float v = (float) (0.22 * env * std::sin (2.0 * juce::MathConstants<double>::pi * 43.65 * t));
            a.addSample (0, i, v); a.addSample (1, i, v);
        }
    }
    const float peak = std::max (a.getMagnitude (0, 0, a.getNumSamples()), a.getMagnitude (1, 0, a.getNumSamples()));
    if (peak > 0.0f) a.applyGain (juce::Decibels::decibelsToGain (-1.0f) / peak);
    const int fo = (int) (44100.0 * 0.25);
    for (int c = 0; c < 2; ++c) a.applyGainRamp (c, a.getNumSamples() - fo, fo, 1.0f, 0.0f);
    return a;
}

inline juce::String fileSafe (juce::String s) { return s.replace ("/", "-").replace ("  ", " ").replace ("'", ""); }

inline void reviewRenders (const juce::File& dir)
{
    std::printf ("\n== 1.5 review renders -> %s ==\n", dir.getFullPathName().toRawUTF8());
    auto pdir = dir.getChildFile ("presets"); pdir.createDirectory();
    dir.getChildFile ("reference A-B").createDirectory();
    for (int i = 0; i < numPresets(); ++i)
    {
        const auto& pr = presets()[(size_t) i];
        auto p = makeProc (hz::LicenceInfo::pro, 44100.0);
        p->setUiTempo (pr.bpm);
        p->loadPreset (i);
        auto a = renderBuild (*p, pr.bpm, pr.ref == nullptr);
        const juce::String n = juce::String (i + 1).paddedLeft ('0', 2) + " - " + fileSafe (pr.name) + " (" + fileSafe (juce::String (styles[pr.style].name)).toLowerCase()
                             + ", " + juce::String (juce::roundToInt (pr.bpm)) + " BPM)" + (pr.free ? " FREE" : "") + ".wav";
        writeWav ((pr.ref != nullptr ? dir.getChildFile ("reference A-B") : pdir).getChildFile (pr.ref != nullptr ? "AutoRoll - " + n : n), a, 44100.0);
        std::printf ("  %s\n", n.toRawUTF8());
    }
    auto ndir = dir.getChildFile ("new roll examples"); ndir.createDirectory();
    const int mains[] = { 0, 1, 2, 5, 4, 3, 8, 9, 10, 11, 13, 12, 6 };
    for (int st : mains)
        for (int k = 0; k < 3; ++k)
        {
            auto p = makeProc (hz::LicenceInfo::pro, 44100.0);
            p->setUiTempo (styles[st].bpm);
            p->applyStyle (st);
            p->setRandomSeed (0xabc000ull + (juce::uint64) st * 16 + (juce::uint64) k);
            p->newRoll (false);
            auto a = renderBuild (*p, styles[st].bpm);
            const juce::String n = fileSafe (juce::String (styles[st].name)) + " - NEW ROLL " + juce::String (k + 1) + " (" + juce::String (juce::roundToInt (styles[st].bpm)) + " BPM).wav";
            writeWav (ndir.getChildFile (n), a, 44100.0);
            std::printf ("  %s  [%s | %s]\n", n.toRawUTF8(), p->describePart (rnd::pRoll).toRawUTF8(), p->describePart (rnd::pBarFills).toRawUTF8());
        }
}

// ── 1.5 UI snapshots ────────────────────────────────────────────────────────
inline void snapshots15 (const juce::File& outDir)
{
    std::printf ("\n== 1.5 UI snapshots ==\n");
    auto snap = [&] (const char* name, hz::LicenceInfo::Kind kind, std::function<void (APP&)> setup, std::function<void (AutoRollAudioProcessorEditor&)> ui = nullptr)
    {
        auto p = makeProc (kind);
        p->setRandomSeed (77);
        if (setup) setup (*p);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer mid;
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        auto* e = dynamic_cast<AutoRollAudioProcessorEditor*> (ed.get());
        p->audition = true;
        for (int i = 0; i < 200; ++i) p->processBlock (buf, mid);
        if (auto* t = dynamic_cast<juce::Timer*> (ed.get())) for (int i = 0; i < 12; ++i) t->timerCallback();
        if (ui) ui (*e);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile (name); f.deleteFile();
        juce::FileOutputStream fo (f);
        juce::PNGImageFormat().writeImageToStream (img, fo);
        std::printf ("  %s\n", name);
    };
    snap ("ui-29-new-roll-tech-house.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (0); }, [] (AutoRollAudioProcessorEditor& e) { e.doNewRoll (false); });
    snap ("ui-30-random-locks-every-lane.png", hz::LicenceInfo::pro, [] (APP& p)
    {
        p.applyStyle (5); p.newRoll (false);
        p.setPartLocked (rnd::pKick, true); p.setPartLocked (rnd::pCrash, true); p.setPartLocked (rnd::pSwing, true); p.setSoundLocked (snare, true);
    }, [] (AutoRollAudioProcessorEditor& e) { e.showKnobDice (true); e.doRandom (rnd::pBarFills, false); });
    snap ("ui-31-presets-browser.png", hz::LicenceInfo::pro, [] (APP& p) { p.loadPreset (0); }, [] (AutoRollAudioProcessorEditor& e) { e.showPresets (true); });
    snap ("ui-32-presets-browser-free.png", hz::LicenceInfo::none, nullptr, [] (AutoRollAudioProcessorEditor& e) { e.showPresets (true); });
    snap ("ui-32b-my-presets.png", hz::LicenceInfo::pro, [] (APP& p)
    {   // 1.5.1 MY PRESETS with three saved rolls, the last one lit
        for (auto& f : AutoRollAudioProcessor::userPresets()) f.deleteFile();
        p.applyStyle (0); p.saveUserPreset ("WAREHOUSE BUILD");
        p.applyStyle (6); p.saveUserPreset ("BASSLINE INTO DROP 2");
        p.applyStyle (2); p.saveUserPreset ("LOGIC ROLL 3 DEC");
    }, [] (AutoRollAudioProcessorEditor& e) { e.showPresets (true); });
    snap ("ui-33-riser-lane-big-room.png", hz::LicenceInfo::pro, [] (APP& p) { p.applyStyle (13); p.setParam ("riser", 90.0f); p.setParam ("riserLen", 1.0f); p.muteSolo (AutoRollAudioProcessor::riserLane, true); });
    snap ("ui-34-preset-groove-hold-bar-fills.png", hz::LicenceInfo::pro, [] (APP& p) { p.loadPreset (0); });
    snap ("ui-35-preset-warehouse-shuffle-flams.png", hz::LicenceInfo::pro, [] (APP& p) { p.loadPreset (8); });
    snap ("ui-36-ref-pitch-dive-roll-tune.png", hz::LicenceInfo::pro, [] (APP& p) { p.loadPreset (20); });
    snap ("ui-37-ref-kick-pitch-ramp.png", hz::LicenceInfo::pro, [] (APP& p) { p.loadPreset (19); p.selectedSlot = kick; });
    snap ("ui-38-free.png", hz::LicenceInfo::none, [] (APP& p) { p.loadPreset (1); });
}
} // namespace t15
