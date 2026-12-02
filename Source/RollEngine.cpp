#include "RollEngine.h"

namespace roll
{
// ── Samples ──────────────────────────────────────────────────────────────────
SamplePtr makeSample (const juce::AudioBuffer<float>& audio, double rate, const juce::String& name, const juce::String& path,
                      int builtin, bool makeReverse)
{
    auto s = std::make_shared<Sample>();
    s->rate = rate > 0.0 ? rate : 44100.0;
    s->name = name; s->path = path; s->builtin = builtin;
    const int ch = audio.getNumChannels(), n = audio.getNumSamples();
    if (ch <= 0 || n <= 0) return s;

    float peak = 0.0f;
    for (int c = 0; c < ch; ++c) peak = juce::jmax (peak, audio.getMagnitude (c, 0, n));
    if (peak <= 1.0e-6f) return s;
    auto mag = [&] (int i) { float m = 0.0f; for (int c = 0; c < ch; ++c) m = juce::jmax (m, std::abs (audio.getSample (c, i))); return m; };
    int start = 0;
    while (start < n - 1 && mag (start) < peak * 0.01f) ++start;      // skip silence before the hit (tight timing)
    start = juce::jmax (0, start - 8);
    int end = n;
    while (end > start + 1 && mag (end - 1) < peak * 0.0005f) --end;  // and the silent tail
    end = juce::jmin (n, end + 64);
    const int len = juce::jmin (end - start, (int) (s->rate * 6.0));
    s->data.setSize (2, len);
    for (int c = 0; c < 2; ++c) s->data.copyFrom (c, 0, audio, juce::jmin (c, ch - 1), start, len);
    if (start > 0) for (int c = 0; c < 2; ++c) s->data.applyGainRamp (c, 0, juce::jmin (8, len), 0.0f, 1.0f);
    // every sound plays at the same peak (-1 dBFS), so a quiet snare from a pack still rolls up to the kick's level
    if (const float pk = juce::jmax (s->data.getMagnitude (0, 0, len), s->data.getMagnitude (1, 0, len)); pk > 1.0e-6f)
        s->data.applyGain (0.89f / pk);
    const int fo = juce::jmin (64, len);
    for (int c = 0; c < 2; ++c) s->data.applyGainRamp (c, len - fo, fo, 1.0f, 0.0f);

    std::vector<float> mono ((size_t) len);
    for (int i = 0; i < len; ++i) mono[(size_t) i] = 0.5f * (s->data.getSample (0, i) + s->data.getSample (1, i));
    s->feat = df::analyse (mono.data(), len, s->rate, len / s->rate);

    if (makeReverse)
    {
        // The hit with a 1.2 s reverb tail, played backwards: it swells up into the drop.
        const int tail = (int) (s->rate * 1.2);
        juce::AudioBuffer<float> wet (2, len + tail);
        wet.clear();
        for (int c = 0; c < 2; ++c) wet.copyFrom (c, 0, s->data, c, 0, len);
        juce::Reverb rv;
        juce::Reverb::Parameters rp; rp.roomSize = 0.78f; rp.damping = 0.45f; rp.wetLevel = 0.55f; rp.dryLevel = 0.8f; rp.width = 1.0f;
        rv.setParameters (rp); rv.setSampleRate (s->rate);
        rv.processStereo (wet.getWritePointer (0), wet.getWritePointer (1), wet.getNumSamples());
        wet.reverse (0, wet.getNumSamples());
        const float m = juce::jmax (wet.getMagnitude (0, 0, wet.getNumSamples()), wet.getMagnitude (1, 0, wet.getNumSamples()));
        if (m > 0.0f) wet.applyGain (s->data.getMagnitude (0, 0, len) / m);
        const int fi = juce::jmin (wet.getNumSamples(), (int) (s->rate * 0.02)), fe = juce::jmin (wet.getNumSamples(), (int) (s->rate * 0.003));
        for (int c = 0; c < 2; ++c)
        {
            wet.applyGainRamp (c, 0, fi, 0.0f, 1.0f);
            wet.applyGainRamp (c, wet.getNumSamples() - fe, fe, 1.0f, 0.0f);
        }
        s->reverse = std::move (wet);
    }
    return s;
}

// ── Engine ───────────────────────────────────────────────────────────────────
RollEngine::RollEngine() {}

void RollEngine::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    maxBlockSize = juce::jmax (1, maxBlock);
    bus.setSize (6, subBlock, false, true, false);
    reverb.setSampleRate (sr);
    juce::Reverb::Parameters rp; rp.roomSize = 0.82f; rp.damping = 0.42f; rp.wetLevel = 1.0f; rp.dryLevel = 0.0f; rp.width = 1.0f;
    reverb.setParameters (rp);
    reset();
}

void RollEngine::reset()
{
    for (auto& v : voices) { v.active = false; v.smp.reset(); }
    reverb.reset();
    for (auto* f : { &hp[0], &hp[1], &sendHp[0], &sendHp[1], &riserBp[0], &riserBp[1], &lp[0], &lp[1] }) f->clear();
    hpHz = 20.0f; lpHz = 20000.0f; sendG = 0.0f; riserG = 0.0f; riserF = 350.0f; gateG = 1.0f; outG = settings.output;
    gapCleared = false;
    lastSource = 0; haveExpected = false; anchorValid = false; anchorBase = 0;
    auditionPpq = 0.0; freePpq = 0.0;
    havePlan = false;
}

void RollEngine::preview (int slot)
{
    Event e; e.slot = juce::jlimit (0, numSlots - 1, slot); e.gain = 0.8f;
    startVoice (e, 0, 0.0);
}

void RollEngine::previewSample (SamplePtr smp)
{
    if (smp == nullptr) return;
    Event e; e.slot = snare; e.gain = 0.8f; e.flags = evLayer;   // evLayer: not the roll bus's own sound
    startVoice (e, 0, 0.0, &smp);
}

int RollEngine::activeVoices() const
{
    int n = 0;
    for (auto& v : voices) n += v.active ? 1 : 0;
    return n;
}

void RollEngine::rebuildIfNeeded (double bpm, double bpb)
{
    settings.plan.bpm = bpm;
    settings.plan.beatsPerBar = bpb;
    if (havePlan && settings.plan == planned.plan && edits == plannedEdits) return;
    build (settings.plan, plan);
    applyEdits (plan, edits.get(), true);
    planned = settings;
    plannedEdits = edits;
    havePlan = true;
}

void RollEngine::fadeAll (int samples, bool rollOnly)
{
    samples = juce::jmax (1, samples);
    for (auto& v : voices)
    {
        if (! v.active || (rollOnly && ! v.rollBus)) continue;
        if (v.delay > 0) { v.active = false; continue; }   // not started yet: just drop it
        if (v.fadeOut < 0 || v.fadeOut > samples) { v.fadeOut = samples; v.fadeOutLen = samples; }
    }
}

void RollEngine::startVoice (const Event& e, int delay, double elapsed, const SamplePtr* override)
{
    const auto& sp = override != nullptr ? *override : samples[(size_t) juce::jlimit (0, numSlots - 1, e.slot)];
    if (sp == nullptr) return;
    const bool rev = (e.flags & evReverse) != 0;
    const auto& buf = rev ? sp->reverse : sp->data;
    const int len = buf.getNumSamples();
    if (len < 4) return;
    const double inc = sp->rate / sr * std::pow (2.0, (double) e.semis / 12.0);
    // where in the source this sound is "now" (it may have started before this point, or start later)
    double src = 0.0;
    if (rev) src = len - (plan.len - e.ppq) * samplesPerQuarter() * inc;   // ends exactly on the drop
    src += elapsed * inc;
    if (src < 0.0) { delay += (int) std::ceil (-src / inc); src = 0.0; }
    if (src >= len - 2) return;

    // per-slot limit: the oldest of this slot fades in ~3 ms
    int count = 0, oldest = -1;
    for (int i = 0; i < maxVoices; ++i)
    {
        const auto& v = voices[(size_t) i];
        if (! v.active || v.slot != e.slot || v.fadeOut >= 0) continue;
        ++count;
        if (oldest < 0 || v.age < voices[(size_t) oldest].age) oldest = i;
    }
    if (count >= perSlotVoices && oldest >= 0)
    {
        auto& o = voices[(size_t) oldest];
        if (o.delay > 0) o.active = false;
        else { o.fadeOut = o.fadeOutLen = (int) (sr * 0.003); }
    }
    int idx = -1;
    for (int i = 0; i < maxVoices; ++i) if (! voices[(size_t) i].active) { idx = i; break; }
    if (idx < 0)
    {
        // pool full (very rare): reuse the voice closest to silence
        int best = 0, bestScore = std::numeric_limits<int>::max();
        for (int i = 0; i < maxVoices; ++i)
        {
            const auto& v = voices[(size_t) i];
            const int score = v.fadeOut >= 0 ? v.fadeOut : (int) (1000000 + v.age % 1000000);
            if (score < bestScore) { bestScore = score; best = i; }
        }
        idx = best;
    }
    auto& v = voices[(size_t) idx];
    v.smp = sp;
    v.d[0] = buf.getReadPointer (0); v.d[1] = buf.getReadPointer (buf.getNumChannels() > 1 ? 1 : 0);
    v.len = len; v.pos = src; v.inc = inc;
    const float g = e.gain * settings.slotGain[(size_t) juce::jlimit (0, numSlots - 1, e.slot)];
    const float pan = juce::jlimit (-0.85f, 0.85f, e.pan);
    const float th = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    v.gl = g * std::cos (th) * juce::MathConstants<float>::sqrt2;
    v.gr = g * std::sin (th) * juce::MathConstants<float>::sqrt2;
    v.slot = e.slot; v.delay = juce::jmax (0, delay);
    v.rollBus = override == nullptr && (e.slot == snare || e.slot == clap || e.slot == fill || (e.flags & evRoll) != 0);   // a KICK ROLL rides the sweep too
    if (override != nullptr) { v.gl = v.gr = 0.8f; }
    v.fadeOut = -1; v.fadeOutLen = 1;
    const bool partWay = src > 0.0;
    v.fadeInLen = partWay ? (int) (sr * (rev && elapsed <= 0.0 ? 0.01 : 0.004)) : 0;
    v.fadeIn = v.fadeInLen;
    v.age = ++ageCounter;
    v.active = true;
}

void RollEngine::catchUp (double rel)
{
    // Sounds that started before `rel` and are still ringing there start part-way in (after a jump / start).
    const double spq = samplesPerQuarter();
    const double lookback = 4.0 * curBpm / 60.0;   // 4 s
    int i = firstAtOrAfter (plan, rel);
    int started = 0;
    for (int j = i - 1; j >= 0 && started < 16; --j)
    {
        const auto& e = plan.events[(size_t) j];
        if (e.ppq < rel - lookback) break;
        if ((e.flags & evGrace) != 0) continue;
        startVoice (e, 0, (rel - e.ppq) * spq);
        ++started;
    }
}

void RollEngine::process (float* L, float* R, int n, const Transport& t, const int* notes, int numNotes)
{
    juce::FloatVectorOperations::clear (L, n);
    juce::FloatVectorOperations::clear (R, n);
    if (n <= 0) return;
    curBpm = t.bpm > 1.0 ? t.bpm : 120.0;
    curBpb = t.beatsPerBar > 0.0 ? t.beatsPerBar : 4.0;
    rebuildIfNeeded (curBpm, curBpb);
    const double qps = curBpm / 60.0 / sr;

    const int source = t.playing ? 1 : (audition ? 2 : 3);
    if (source != lastSource)
    {
        if (lastSource == 1 || lastSource == 2) fadeAll ((int) (sr * 0.02));
        haveExpected = false;
        if (source == 2) auditionPpq = plan.markFrom - curBpb;     // one bar before the roll (1.3: the START marker)
        if (source == 3) freePpq = 0.0;
        if (anchorBase != source && settings.trigger == midiNote) anchorValid = false;   // a note from the other clock
    }
    if (source == 1 && settings.trigger == atBar)
    {
        anchorPpq = (juce::jmax (1, settings.dropBar) - 1) * curBpb - plan.len;
        anchorValid = true; anchorBase = 1;
    }
    else if (source == 2) { anchorPpq = 0.0; anchorValid = true; anchorBase = 2; }
    else if (settings.trigger == atBar) anchorValid = false;

    double pos = source == 1 ? t.ppq : source == 2 ? auditionPpq : freePpq;
    const bool looping = source == 1 ? (t.looping && t.loopEnd > t.loopStart + 1.0e-6) : source == 2;
    // AUDITION loops the roll (1.3: between the markers) with a bar before it and the drop bars after it
    const double ls = source == 1 ? t.loopStart : plan.markFrom - curBpb;
    const double le = source == 1 ? t.loopEnd : (plan.markTo >= plan.len - 1.0e-9 ? plan.len + 2.0 * curBpb : plan.markTo + curBpb);

    double windowFrom = pos;
    bool restart = ! haveExpected && (source == 1 || source == 2);
    if (haveExpected)
    {
        const double d = pos - expectedPpq;
        if (d < -0.5 * qps || d > 0.01 + 0.5 * qps)
        {
            fadeAll ((int) (sr * 0.01));
            ++jumpsSeen;
            restart = true;
        }
        else windowFrom = expectedPpq;   // continuous: nothing missed or doubled
    }
    if (source == 2 && pos >= le) { pos = ls; windowFrom = pos; restart = true; }
    if (restart && anchorValid) catchUp (pos - anchorPpq);

    // positions are worked out from the start of each continuous run (no drift from adding up block lengths)
    double segBase = pos;
    int segStart = 0;
    int done = 0, ni = 0;
    while (done < n)
    {
        while (ni < numNotes && notes[ni] < done) ++ni;
        if (ni < numNotes && notes[ni] == done)
        {
            while (ni < numNotes && notes[ni] == done) ++ni;
            if (settings.trigger == midiNote && (source == 1 || source == 3))
            {
                double a = pos;
                if (source == 1) { const double g = std::round (pos * 4.0) / 4.0; if (std::abs (g - pos) < 0.06) a = g; }   // a sloppy note snaps to the 1/16
                anchorPpq = a; anchorValid = true; anchorBase = source;
                windowFrom = juce::jmin (windowFrom, a);
            }
        }
        int m = juce::jmin (subBlock, n - done);
        if (ni < numNotes) m = juce::jmin (m, notes[ni] - done);
        if (looping && pos + m * qps > le + 1.0e-9)
        {
            const int k = (int) std::ceil ((le - pos) / qps - 1.0e-4);
            if (k <= 0)
            {
                // the loop wraps here: same as a jump back (fade what's playing, pick up what rings at the loop start)
                pos = ls + juce::jmax (0.0, pos - le);
                segBase = pos; segStart = done;
                windowFrom = pos;
                fadeAll ((int) (sr * 0.01));
                if (anchorValid) catchUp (pos - anchorPpq);
                continue;
            }
            m = juce::jmin (m, k);
        }
        renderPiece (L, R, done, m, pos, windowFrom, true);
        done += m;
        pos = segBase + (done - segStart) * qps;
        windowFrom = pos;
    }
    expectedPpq = pos;
    haveExpected = source == 1 || source == 2;
    if (source == 2) auditionPpq = pos;
    if (source == 3) freePpq = pos;
    lastSource = source;
    const bool known = anchorValid && (source != 3 || anchorBase == 3);
    uiActive = known;
    uiSource = known ? (source == 3 ? 3 : source) : 0;
    uiRel = known ? pos - anchorPpq : -1.0e9;
}

void RollEngine::renderPiece (float* L, float* R, int start, int m, double ppq, double windowFrom, bool)
{
    const double qps = curBpm / 60.0 / sr;
    float tHp = 20.0f, tLp = 20000.0f, tSend = 0.0f, tRiser = 0.0f, tRiserF = 350.0f, tGate = 1.0f;
    if (anchorValid)
    {
        const double relFrom = windowFrom - anchorPpq, relTo = ppq + m * qps - anchorPpq;
        for (int i = firstAtOrAfter (plan, relFrom); i < (int) plan.events.size(); ++i)
        {
            const auto& e = plan.events[(size_t) i];
            if (e.ppq >= relTo - 1.0e-9) break;
            const int off = juce::jlimit (0, m - 1, (int) std::ceil ((anchorPpq + e.ppq - ppq) / qps - 1.0e-4));
            startVoice (e, off, 0.0);
        }
        const double mid = ppq + 0.5 * m * qps - anchorPpq;
        tHp = plan.filterHz (mid); tLp = plan.lowPassHz (mid); tSend = plan.send (mid); tRiser = plan.riserLevel (mid); tRiserF = plan.riserHz (mid);
        if (plan.markFrom > 1.0e-9 && ppq - anchorPpq < plan.markFrom) tRiser = 0.0f;   // 1.3: not a sample before the START marker
        tGate = plan.gate (mid);
    }

    // per-piece smoothing (~15 ms) of the sweeps
    const float c = 1.0f - std::exp (-(float) m / (float) (0.015 * sr));
    hpHz += (tHp - hpHz) * c;
    lpHz = std::exp (std::log (lpHz) + (std::log (tLp) - std::log (lpHz)) * c);   // smoothed in octaves
    const bool lowPass = plan.s.filterMode == filterLowPass;
    if (lowPass) for (auto& f : lp) f.set (lpHz, 0.707f, sr);
    sendG += (tSend - sendG) * c;
    riserG += (tRiser - riserG) * c;
    riserF += (tRiserF - riserF) * c;
    outG += (settings.output - outG) * c;
    for (auto& f : hp) f.set (hpHz, 0.707f, sr);
    for (auto& f : sendHp) f.set (220.0f, 0.707f, sr);
    for (auto& f : riserBp) f.set (riserF, 1.8f, sr);

    bus.clear (0, m);
    float* rl = bus.getWritePointer (0); float* rr = bus.getWritePointer (1);
    float* dl = bus.getWritePointer (2); float* dr = bus.getWritePointer (3);
    float* sl = bus.getWritePointer (4); float* srr = bus.getWritePointer (5);

    for (auto& v : voices)
    {
        if (! v.active) continue;
        if (v.delay >= m) { v.delay -= m; continue; }
        int i = v.delay; v.delay = 0;
        float* ol = v.rollBus ? rl : dl; float* orr = v.rollBus ? rr : dr;
        for (; i < m; ++i)
        {
            const int idx = (int) v.pos;
            if (idx >= v.len - 1) { v.active = false; break; }
            const float fr = (float) (v.pos - idx);
            float env = 1.0f;
            if (v.fadeIn > 0) { env *= 1.0f - (float) v.fadeIn / (float) v.fadeInLen; --v.fadeIn; }
            if (v.fadeOut >= 0)
            {
                env *= (float) v.fadeOut / (float) v.fadeOutLen;
                if (--v.fadeOut <= 0) { v.active = false; break; }
            }
            for (int ch = 0; ch < 2; ++ch)
            {
                const float* d = v.d[ch];
                const float x0 = d[idx], x1 = d[idx + 1];
                const float xm = idx > 0 ? d[idx - 1] : x0, x2 = idx + 2 < v.len ? d[idx + 2] : x1;
                // 4-point Hermite
                const float c1 = 0.5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm) + 1.5f * (x0 - x1);
                const float y = ((c3 * fr + c2) * fr + c1) * fr + x0;
                (ch == 0 ? ol : orr)[i] += y * env * (ch == 0 ? v.gl : v.gr);
            }
            v.pos += v.inc;
        }
        if (! v.active) v.smp.reset();
    }

    // roll bus: high-pass sweep, reverb send
    for (int i = 0; i < m; ++i)
    {
        float lp, bp, h;
        hp[0].tick (rl[i], lp, bp, h); rl[i] = h;
        hp[1].tick (rr[i], lp, bp, h); rr[i] = h;
        if (lowPass)
        {
            this->lp[0].tick (rl[i], lp, bp, h); rl[i] = lp;
            this->lp[1].tick (rr[i], lp, bp, h); rr[i] = lp;
        }
        sendHp[0].tick (rl[i] * sendG, lp, bp, h); sl[i] = h * 0.8f;
        sendHp[1].tick (rr[i] * sendG, lp, bp, h); srr[i] = h * 0.8f;
    }
    reverb.processStereo (sl, srr, m);

    const float gc = 1.0f - std::exp (-1.0f / (float) (0.002 * sr));
    for (int i = 0; i < m; ++i)
    {
        gateG += (tGate - gateG) * gc;
        float rsL = 0.0f, rsR = 0.0f;
        if (riserG > 1.0e-5f)
        {
            float lp, bp, h;
            riserBp[0].tick (noise.nextFloat() * 2.0f - 1.0f, lp, bp, h); rsL = bp;
            riserBp[1].tick (noise.nextFloat() * 2.0f - 1.0f, lp, bp, h); rsR = bp;
        }
        const float rg = riserG * 0.5f;
        L[start + i] = ((rl[i] + sl[i] + rsL * rg) * gateG + dl[i]) * outG;
        R[start + i] = ((rr[i] + srr[i] + rsR * rg) * gateG + dr[i]) * outG;
    }

    // In the GAP: once it's fully closed, the roll and its reverb are gone (they don't come back after the drop).
    if (tGate < 0.5f)
    {
        if (! gapCleared && gateG < 1.0e-4f)
        {
            for (auto& v : voices) if (v.active && v.rollBus) { v.active = false; v.smp.reset(); }
            reverb.reset();
            for (auto& f : hp) f.clear();
            for (auto& f : this->lp) f.clear();
            for (auto& f : sendHp) f.clear();
            gapCleared = true;
        }
    }
    else gapCleared = false;
}
} // namespace roll
