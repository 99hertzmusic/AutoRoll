#pragma once
// AutoRoll engine: plays the roll plan (RollPlan.h) against a timeline, sample-accurately.
//
// Time sources: the host transport (playing), AUDITION (an internal loop around the roll while the host is stopped),
// or a free-running clock for live MIDI notes with the host stopped. Each block is cut into <= 32-sample pieces (and
// at cycle-loop wraps and MIDI notes); a hit lands on the first sample whose position is at or after its time.
// Jumps (cycle loops, locating) are detected against where this block should have started: playing voices fade out
// in 10 ms, and anything still ringing at the new position (a crash, the reverse snare...) starts part-way in with a
// short fade, so nothing clicks and nothing is missed or doubled.
//
// Buses: ROLL (snare, clap, fill, reverse) -> high-pass sweep -> gate (the GAP) + reverb send; DROP (crash, kick) dry.
// No allocation on the audio thread: voices, plan and buffers are sized in prepare().
#include <juce_audio_basics/juce_audio_basics.h>
#include "RollPlan.h"
#include "RollEdit.h"
#include "Finder/DrumAnalysis.h"
#include <array>
#include <atomic>
#include <memory>

namespace roll
{
struct Sample
{
    juce::AudioBuffer<float> data;      // 2 channels, trimmed, faded at the end
    juce::AudioBuffer<float> reverse;   // snare slot: reversed (with a reverb tail), else empty
    double rate = 44100.0;
    juce::String name, path;            // path empty = built-in
    int builtin = -1;
    df::Features feat;
};
using SamplePtr = std::shared_ptr<const Sample>;

// Decoded audio in (any channels / rate) -> a ready Sample. makeReverse for the snare slot.
SamplePtr makeSample (const juce::AudioBuffer<float>& audio, double rate, const juce::String& name, const juce::String& path,
                      int builtin, bool makeReverse);

struct Transport
{
    bool playing = false;
    double ppq = 0.0, bpm = 120.0, beatsPerBar = 4.0;
    bool looping = false;
    double loopStart = 0.0, loopEnd = 0.0;
};

enum Trigger : int { atBar = 0, midiNote };

// 1.4 PER-SOUND controls (one set per slot). Defaults = exactly the 1.3 sound (Test: golden hashes).
//   PAN: added to each hit's pan (the roll's own left / right spread stays). TUNE: semitones on every hit, or (BUILD)
//   rising to it with the build (x squared, like PITCH). FILTER: an SVF on the slot (LP / HP), static at CUTOFF, or
//   (BUILD) moving with the build like the global sweep: LP opens from CUTOFF to 20 kHz at the drop, HP rises from
//   20 Hz to CUTOFF. It runs BEFORE the global FILTER sweep (in series). DRIVE: tanh saturation after the filter.
//   SPACE (-100..+100 %): roll sounds send (1 + SPACE) x the global SPACE build to the reverb; the dry drop sounds
//   (crash, the drop kick) send SPACE x 0.6, so 0 = as before. MUTE / SOLO: DAW rules (Features.h: free), 10 ms ramps.
struct SlotFx
{
    float pan = 0.0f;              // 1.5.1: AUTO-PAN amount 0..1 (was a fixed -1..1 position)
    int filterType = 0;            // 0 off, 1 low-pass, 2 high-pass
    float cutoff = 1000.0f;        // Hz
    bool filterBuild = false;
    float space = 0.0f;            // -1..1
    float tune = 0.0f;             // semitones
    bool tuneBuild = false;
    float drive = 0.0f;            // 0..1
    bool audible = true;           // after MUTE / SOLO
    bool chain() const { return filterType != 0 || drive > 0.0f || space != 0.0f; }
};

struct EngineSettings
{
    Settings plan;
    std::array<SlotFx, numSlots> fx {};
    int trigger = atBar;
    int dropBar = 33;                      // 1-based bar of the drop
    std::array<float, numSlots> slotGain { 1, 1, 1, 1, 1 };
    bool riserAudible = true;              // 1.5: the RISER lane's MUTE / SOLO
    float output = 1.0f;
};

class RollEngine
{
public:
    RollEngine();
    void prepare (double sampleRate, int maxBlock);
    void reset();

    // Audio thread (or the offline renderer), before process().
    void setSettings (const EngineSettings& s) { settings = s; }
    // 1.3 NOTE EDITOR: the edit layer (nullptr = the roll as generated). The caller keeps every pointer it ever passed
    // alive until the engine has moved on (the processor's retire list), so nothing is freed on the audio thread.
    void setEdits (const EditsPtr& e) { edits = e; }
    void setSample (int slot, SamplePtr s) { if (slot >= 0 && slot < numSlots) samples[(size_t) slot] = std::move (s); }
    void setAudition (bool on) { audition = on; }
    void preview (int slot);   // one hit of a slot's sound right now (auditioning a new sound while stopped)
    void previewSample (SamplePtr s);   // DRUM FINDER: one hit of a sound that isn't in a slot (yet)

    // noteOffsets: sample offsets of MIDI note-ons in this block (ascending). L / R are overwritten.
    void process (float* L, float* R, int n, const Transport& t, const int* noteOffsets = nullptr, int numNotes = 0);

    const Plan& getPlan() const { return plan; }
    double anchor() const { return anchorPpq; }       // absolute ppq of the roll start (host time) if known

    // For the editor (written every block)
    std::atomic<double> uiRel { -1.0e9 };              // where the playhead is, relative to the roll start
    std::atomic<bool> uiActive { false };              // a time source is running and the roll position is known
    std::atomic<int> uiSource { 0 };                   // 0 none, 1 host, 2 audition, 3 live note

    // Tests
    int activeVoices() const;
    int jumpsSeen = 0;

    static constexpr int maxVoices = 64, perSlotVoices = 12, subBlock = 32;

private:
    struct Voice
    {
        SamplePtr smp;
        const float* d[2] { nullptr, nullptr };
        int len = 0;
        double pos = 0.0, inc = 1.0;
        float gl = 1.0f, gr = 1.0f;
        int slot = 0, delay = 0;
        bool rollBus = true, active = false;
        int fadeIn = 0, fadeInLen = 1;
        int fadeOut = -1, fadeOutLen = 1;
        juce::uint32 age = 0;
    };
    struct SVF
    {
        float g = 0.0f, k = 1.41f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, ic1 = 0.0f, ic2 = 0.0f;
        void set (float hz, float q, double sr)
        {
            g = (float) std::tan (juce::MathConstants<double>::pi * juce::jlimit (10.0, sr * 0.45, (double) hz) / sr);
            k = 1.0f / q; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void clear() { ic1 = ic2 = 0.0f; }
        // returns { low, band, high }
        inline void tick (float x, float& lp, float& bp, float& hp)
        {
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
    };

    void rebuildIfNeeded (double bpm, double beatsPerBar);
    void renderPiece (float* L, float* R, int start, int m, double ppq, double windowFrom, bool timeRunning);
    float slotCutoff (int slot, double rel) const;   // 1.4: the slot filter's cutoff at a (play) time
    void startVoice (const Event& e, int delay, double elapsedSamples, const SamplePtr* override = nullptr);
    void fadeAll (int samples, bool rollOnly = false);
    void catchUp (double rel);
    double samplesPerQuarter() const { return sr * 60.0 / juce::jmax (1.0, curBpm); }

    EngineSettings settings, planned;
    EditsPtr edits, plannedEdits;
    bool havePlan = false;
    Plan plan;
    std::array<SamplePtr, numSlots> samples;
    std::array<Voice, maxVoices> voices;
    std::array<uint8_t, 16> panFlip {};   // 1.5.1 AUTO-PAN: each sound's hits take turns left / right
    juce::uint32 ageCounter = 0;

    double sr = 44100.0, curBpm = 120.0, curBpb = 4.0;
    int maxBlockSize = 512;
    juce::AudioBuffer<float> bus;              // 0/1 roll, 2/3 drop, 4/5 reverb send, 6/7 extra send (pre-sweep), 8/9 dry send
    // 1.4 per-sound chains: a stereo buffer per (slot, roll / drop bus), its filter, the smoothed cutoff and MUTE gain
    juce::AudioBuffer<float> slotBus;          // channel (slot * 2 + dropBus) * 2 + ch
    SVF slotF[numSlots][2][2], hpX[2], lpX[2];
    std::array<float, numSlots> cutSm {}, muteG {};
    std::array<bool, numSlots> chainOn {};
    bool xsOn = false, freshMute = true;
    float riserMuteG = 1.0f;                   // 1.5 RISER MUTE / SOLO (10 ms ramp)
    juce::Reverb reverb;
    SVF hp[2], sendHp[2], riserBp[2], lp[2];   // lp: 1.2 LOW-PASS OPEN
    juce::Random noise { 99 };
    float hpHz = 20.0f, lpHz = 20000.0f, sendG = 0.0f, riserG = 0.0f, riserF = 350.0f, gateG = 1.0f, outG = 1.0f;
public:
    // 1.5.1 SAFETY LIMITER (Sam, 3 Dec: kick roll + snare + crash at the drop went up to +4 dBFS): the last thing on the
    // output. 1 ms lookahead (reported as latency; the DAW lines it up), the gain glides down over that 1 ms so the peak
    // lands at the ceiling (-1 dBFS) with no click, 60 ms release. Below the ceiling it only delays by 1 ms.
    static constexpr float limCeiling = 0.891f;   // -1 dBFS
    static inline bool safetyLimiter = true;       // tests that check the mix adds up exactly turn it off
    int latencySamples() const { return safetyLimiter ? limLen + 1 : 0; }   // the delay is W = limLen + 1 samples
    float limMinGain = 1.0f;                       // the deepest it went (tests)
private:
    void limit (float* L, float* R, int n);
    static constexpr int limMax = 256;
    int limLen = 48, limPos = 0;
    std::array<float, limMax> limDL {}, limDR {}, limNeed {}, limHold {};
    double limSum = 0.0;
    float limG = 1.0f, limRel = 0.9997f;
    bool gapCleared = false;

    // timeline state
    int lastSource = 0;                         // 0 none, 1 host, 2 audition, 3 free
    double expectedPpq = 0.0;
    bool haveExpected = false;
    double anchorPpq = 0.0;
    bool anchorValid = false;
    int anchorBase = 0;                         // which clock a MIDI anchor belongs to (1 host, 3 free)
    double auditionPpq = 0.0, freePpq = 0.0;
    bool audition = false;
};
} // namespace roll
