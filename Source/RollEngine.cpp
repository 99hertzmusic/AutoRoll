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
    limLen = juce::jlimit (8, limMax - 1, (int) std::lround (0.001 * sr));
    limG = 1.0f; limRel = (float) std::exp (-1.0 / (0.060 * sr));
    limPos = 0; limDL.fill (0.0f); limDR.fill (0.0f); limNeed.fill (1.0f); limHold.fill (1.0f); limSum = (double) limLen + 1.0;
    bus.setSize (10, subBlock, false, true, false);
    slotBus.setSize (numSlots * 4, subBlock, false, true, false);
    reverb.setSampleRate (sr);
    juce::Reverb::Parameters rp; rp.roomSize = 0.82f; rp.damping = 0.42f; rp.wetLevel = 1.0f; rp.dryLevel = 0.0f; rp.width = 1.0f;
    reverb.setParameters (rp);
    reset();
}

void RollEngine::reset()
{
    for (auto& v : voices) { v.active = false; v.smp.reset(); }
    reverb.reset();
    for (auto* f : { &hp[0], &hp[1], &sendHp[0], &sendHp[1], &riserBp[0], &riserBp[1], &lp[0], &lp[1], &hpX[0], &hpX[1], &lpX[0], &lpX[1] }) f->clear();
    for (auto& a : slotF) for (auto& b : a) for (auto& f : b) f.clear();
    for (int s = 0; s < numSlots; ++s) { cutSm[(size_t) s] = settings.fx[(size_t) s].cutoff; muteG[(size_t) s] = settings.fx[(size_t) s].audible ? 1.0f : 0.0f; chainOn[(size_t) s] = false; }
    xsOn = false; freshMute = true; riserMuteG = settings.riserAudible ? 1.0f : 0.0f;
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
    const auto& fx = settings.fx[(size_t) juce::jlimit (0, numSlots - 1, e.slot)];
    float semis = e.semis;
    if (override == nullptr && fx.tune != 0.0f)
    {
        const double x = juce::jlimit (0.0, 1.0, plan.src (e.ppq) / juce::jmax (1.0e-9, plan.len));
        semis += fx.tuneBuild ? (float) (fx.tune * x * x) : fx.tune;   // 1.4 TUNE (BUILD: rises to it)
    }
    const double inc = sp->rate / sr * std::pow (2.0, (double) semis / 12.0);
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
    // 1.5.1 AUTO-PAN (per sound): the hits bounce left / right, from a quarter of the amount to all of it at the drop,
    // on top of the roll's own spread (RISE PAN)
    float autoPan = 0.0f;
    if (override == nullptr && fx.pan > 0.0f)
    {
        auto& flip = panFlip[(size_t) juce::jlimit (0, 15, e.slot)];
        flip ^= 1;
        const double x = plan.len > 0.0 ? juce::jlimit (0.0, 1.0, e.ppq / plan.len) : 1.0;
        autoPan = (flip ? 1.0f : -1.0f) * fx.pan * (float) (0.25 + 0.75 * x);
    }
    const float pan = juce::jlimit (-0.85f, 0.85f, override == nullptr ? e.pan + autoPan : e.pan);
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
        if (source == 2) auditionPpq = plan.cropStart() - curBpb;     // one bar before the roll (1.3.1: the crop's bar 1)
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
    const double ls = source == 1 ? t.loopStart : plan.cropStart() - curBpb;
    const double le = source == 1 ? t.loopEnd : plan.len + 2.0 * curBpb;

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
                anchorPpq = a - plan.cropStart(); anchorValid = true; anchorBase = source;   // the note = the (cropped) roll's bar 1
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
    if (safetyLimiter) limit (L, R, n);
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

// SAFETY LIMITER (see RollEngine.h). W = limLen + 1 samples: hold[n] = the lowest gain any sample in the last W needs;
// the gain is the average of hold over the last W (it glides down and reaches what the peak needs exactly when the
// peak leaves the 1 ms delay), then a 60 ms release. Stereo-linked. O(W) min per sample, W ~ 48: cheap.
void RollEngine::limit (float* L, float* R, int n)
{
    const int W = limLen + 1;
    for (int i = 0; i < n; ++i)
    {
        const float pk = juce::jmax (std::abs (L[i]), std::abs (R[i]));
        const int w = limPos;
        const float outL = limDL[(size_t) w], outR = limDR[(size_t) w];   // the sample from limLen ago (W-slot ring)
        limDL[(size_t) w] = L[i]; limDR[(size_t) w] = R[i];
        const float need = pk > limCeiling ? limCeiling / pk : 1.0f;
        float h = need;   // min over need[n-W .. n]: the ring still holds the outgoing sample's need in slot w
        for (int k = 0; k < W; ++k) h = juce::jmin (h, limNeed[(size_t) k]);
        limNeed[(size_t) w] = need;
        limSum += (double) h - (double) limHold[(size_t) w];
        limHold[(size_t) w] = h;
        const float a = (float) (limSum / (double) W);
        limG = juce::jmin (a, 1.0f - (1.0f - limG) * limRel);
        L[i] = outL * limG; R[i] = outR * limG;
        if (limG < limMinGain) limMinGain = limG;
        limPos = limPos + 1 >= W ? 0 : limPos + 1;
    }
}

float RollEngine::slotCutoff (int slot, double rel) const
{
    const auto& fx = settings.fx[(size_t) slot];
    const double c = juce::jlimit (20.0, 20000.0, (double) fx.cutoff);
    if (! fx.filterBuild) return (float) c;
    const double r = plan.src (rel);
    const bool lowPass = fx.filterType == 1;
    if (r >= plan.len) return lowPass ? 20000.0f : 20.0f;                       // after the drop: open / at rest
    const double x = r <= 0.0 ? 0.0 : r / plan.len;
    return lowPass ? (float) (c * std::pow (20000.0 / c, std::pow (x, 1.15)))   // opens up to the drop
                   : (float) (20.0 * std::pow (c / 20.0, std::pow (x, 1.6)));   // rises to CUTOFF at the drop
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
        if (plan.trimmed() && ppq - anchorPpq < plan.cropStart()) tRiser = 0.0f;   // 1.3: not a sample before the crop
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

    // 1.4: per-sound chains + MUTE / SOLO ramps (untouched slots take the 1.3 path, bit for bit)
    float mg0[numSlots], mg1[numSlots];
    bool anyXs = false;
    const double midRel = ppq + 0.5 * m * qps - anchorPpq;
    for (int s = 0; s < numSlots; ++s)
    {
        const auto& fx = settings.fx[(size_t) s];
        const float target = fx.audible ? 1.0f : 0.0f, step = (float) m / (float) (0.01 * sr);   // 10 ms
        if (freshMute) muteG[(size_t) s] = target;   // a new start (or render) begins in the right state
        mg0[s] = muteG[(size_t) s];
        mg1[s] = muteG[(size_t) s] = target > mg0[s] ? juce::jmin (target, mg0[s] + step) : juce::jmax (target, mg0[s] - step);
        const bool on = fx.chain();
        if (on && ! chainOn[(size_t) s]) { for (auto& b : slotF[s]) for (auto& f : b) f.clear(); cutSm[(size_t) s] = slotCutoff (s, anchorValid ? midRel : 0.0); }
        chainOn[(size_t) s] = on;
        if (! on) continue;
        if (fx.filterType != 0)
        {
            const float tc = slotCutoff (s, anchorValid ? midRel : 0.0);
            cutSm[(size_t) s] = std::exp (std::log (cutSm[(size_t) s]) + (std::log (tc) - std::log (cutSm[(size_t) s])) * c);
            for (auto& b : slotF[s]) for (auto& f : b) f.set (cutSm[(size_t) s], 0.707f, sr);
        }
        anyXs |= fx.space != 0.0f;
        for (int k = 0; k < 4; ++k) slotBus.clear (s * 4 + k, 0, m);
    }
    float rm0 = riserMuteG, rm1;
    {
        const float target = settings.riserAudible ? 1.0f : 0.0f, step = (float) m / (float) (0.01 * sr);
        if (freshMute) rm0 = target;
        rm1 = riserMuteG = target > rm0 ? juce::jmin (target, rm0 + step) : juce::jmax (target, rm0 - step);
    }
    const bool riserRamp = ! (rm0 == 1.0f && rm1 == 1.0f);
    freshMute = false;
    float* xl = bus.getWritePointer (6); float* xr = bus.getWritePointer (7);
    float* yl = bus.getWritePointer (8); float* yr = bus.getWritePointer (9);
    if (anyXs) { bus.clear (6, 0, m); bus.clear (7, 0, m); bus.clear (8, 0, m); bus.clear (9, 0, m); }

    for (auto& v : voices)
    {
        if (! v.active) continue;
        if (v.delay >= m) { v.delay -= m; continue; }
        int i = v.delay; v.delay = 0;
        const int vs = juce::jlimit (0, numSlots - 1, v.slot);
        float* ol = v.rollBus ? rl : dl; float* orr = v.rollBus ? rr : dr;
        if (chainOn[(size_t) vs]) { ol = slotBus.getWritePointer ((vs * 2 + (v.rollBus ? 0 : 1)) * 2); orr = slotBus.getWritePointer ((vs * 2 + (v.rollBus ? 0 : 1)) * 2 + 1); }
        const float ga = mg0[vs], gb = mg1[vs];
        const bool ramp = ! (ga == 1.0f && gb == 1.0f);
        for (; i < m; ++i)
        {
            const int idx = (int) v.pos;
            if (idx >= v.len - 1) { v.active = false; break; }
            const float fr = (float) (v.pos - idx);
            float env = ramp ? ga + (gb - ga) * ((float) i / (float) m) : 1.0f;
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

    // 1.4: the per-sound chains (filter, drive) into the roll / drop buses (+ their SPACE sends)
    for (int s = 0; s < numSlots; ++s)
    {
        if (! chainOn[(size_t) s]) continue;
        const auto& fx = settings.fx[(size_t) s];
        const float k = 1.0f + fx.drive * 5.0f;
        for (int b = 0; b < 2; ++b)
        {
            float* cl = slotBus.getWritePointer ((s * 2 + b) * 2); float* cr = slotBus.getWritePointer ((s * 2 + b) * 2 + 1);
            for (int i = 0; i < m; ++i)
            {
                float x[2] = { cl[i], cr[i] };
                for (int ch = 0; ch < 2; ++ch)
                {
                    if (fx.filterType != 0)
                    {
                        float flp, fbp, fhp;
                        slotF[s][b][ch].tick (x[ch], flp, fbp, fhp);
                        x[ch] = fx.filterType == 1 ? flp : fhp;
                    }
                    if (fx.drive > 0.0f) x[ch] = std::tanh (k * x[ch]) / k * (1.0f + 0.5f * fx.drive);   // light: unity at low level
                }
                if (b == 0)
                {
                    rl[i] += x[0]; rr[i] += x[1];
                    if (fx.space != 0.0f) { xl[i] += fx.space * x[0]; xr[i] += fx.space * x[1]; }
                }
                else
                {
                    dl[i] += x[0]; dr[i] += x[1];
                    if (fx.space > 0.0f) { yl[i] += fx.space * 0.6f * x[0]; yr[i] += fx.space * 0.6f * x[1]; }
                }
            }
        }
    }
    if (anyXs && ! xsOn) for (auto* f : { &hpX[0], &hpX[1], &lpX[0], &lpX[1] }) f->clear();
    xsOn = anyXs;
    if (anyXs) { for (int ch = 0; ch < 2; ++ch) { hpX[ch].set (hpHz, 0.707f, sr); if (lowPass) lpX[ch].set (lpHz, 0.707f, sr); } }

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
        if (! anyXs)
        {
            sendHp[0].tick (rl[i] * sendG, lp, bp, h); sl[i] = h * 0.8f;
            sendHp[1].tick (rr[i] * sendG, lp, bp, h); srr[i] = h * 0.8f;
        }
        else
        {
            // SPACE per sound: the extra send goes through the same sweep (linear), so (1 + SPACE) x what it sent before
            float xsw[2] = { xl[i], xr[i] };
            for (int ch = 0; ch < 2; ++ch)
            {
                hpX[ch].tick (xsw[ch], lp, bp, h); xsw[ch] = h;
                if (lowPass) { lpX[ch].tick (xsw[ch], lp, bp, h); xsw[ch] = lp; }
            }
            sendHp[0].tick ((rl[i] + xsw[0]) * sendG + yl[i], lp, bp, h); sl[i] = h * 0.8f;
            sendHp[1].tick ((rr[i] + xsw[1]) * sendG + yr[i], lp, bp, h); srr[i] = h * 0.8f;
        }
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
        const float rg = riserRamp ? riserG * 0.5f * (rm0 + (rm1 - rm0) * ((float) i / (float) m)) : riserG * 0.5f;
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
