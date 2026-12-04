#pragma once
#include <JuceHeader.h>
#include "Features.h"
#include "Styles.h"
#include "Presets.h"
#include "Random.h"
#include "RollEngine.h"
#include "Licence/Licence.h"
#include "Finder/DrumLibrary.h"
#include "Finder/FinderHost.h"

// AutoRoll: host-synced snare roll / build-up instrument. Set the drop (a bar, or a MIDI note that starts the roll),
// pick a style, and it plays the roll, the fill, the kick and the crash. Free / upgrade split: Features.h. Locked
// settings stay in the session but don't play (effectiveSettings()).
class AutoRollAudioProcessor final : public juce::AudioProcessor, public FinderHost, private juce::Timer
{
public:
    AutoRollAudioProcessor();
    ~AutoRollAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AutoRoll"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    // ── Licence ─────────────────────────────────────────────────────────────
    hz::Licence licence { ar::licenceId };
    hz::LicenceInfo licenceInfo;                 // message thread
    std::atomic<bool> unlocked { false };        // the audio thread reads this
    std::atomic<int> licenceVersion { 0 };
    void setLicenceInfo (const hz::LicenceInfo& i);
    std::unique_ptr<hz::LicenceWatcher> licenceWatcher;
    // A session saved with upgrade settings (other style, rises, extras, sounds) that differ from the defaults.
    bool usesUpgradeSettings() const;

    // ── DRUM FINDER (FinderHost::library: one index per process, the same index + folders as AutoDrums) ──
    // FinderHost: the browser (Finder/FinderPanel, from AutoDrums) loads into a slot through these.
    bool finderUnlocked() const override { return unlocked.load(); }
    int finderCategory (int slot) const override { return slotCategory (slot); }
    juce::String finderPath (int slot) const override;
    juce::String finderName (int slot) const override;
    df::Features finderFeatures (int slot) const override;
    bool finderLoad (int slot, const juce::File& f) override;
    void finderPreview (const juce::File& f) override;
    bool finderPlaying() const override { return playing.load(); }
    bool finderLocked (int) const override { return ! ar::gate::sounds (unlocked.load()); }

    // ── Settings ────────────────────────────────────────────────────────────
    roll::EngineSettings rawSettings() const;                        // what the dials say
    roll::EngineSettings effectiveSettings (bool isUnlocked) const;  // what plays (locked parts off)
    void applyStyle (int style, bool undoable = true);               // sets every dial the style owns (1.5: + resets the 1.5 dials)
    float param (const char* id) const;   // plain value; no allocation (safe on the audio thread)
    void setParam (const char* id, float plainValue);
    const roll::Plan& uiPlan();                                      // the plan as it plays, edits in, markers not trimmed (message thread)
    const roll::Plan& genPlan();                                     // the plan as the style + dials make it (no edits)
    const roll::Plan& playPlan();                                    // 1.3.1: what plays (the crop moved onto the drop)

    // ── 1.3 NOTE EDITOR (message thread). Edits are a layer on the generated roll (Source/RollEdit.h). Upgrade only
    // (ar::gate::edit): free shows the lanes, and edits saved in a session don't play until the upgrade. ──
    bool canEdit() const { return ar::gate::edit (unlocked.load()); }
    const roll::Edits* currentEdits() const { return edits.get(); }
    roll::EditsPtr editsPtr() const { return edits; }
    bool isEdited() const { return edits != nullptr && edits->any(); }
    // Runs op on a copy of the edit layer; if it returns true the copy becomes the layer (and plays). A drag calls with
    // undoable = true once at the start, then false while it moves (one UNDO step per gesture, as in AutoChop).
    bool edit (const std::function<bool (roll::Edits&, const roll::Plan& gen)>& op, bool undoable = true);
    bool resetEdits();                                               // RESET: back to the style (undoable)
    bool undoEdit();
    bool redoEdit();
    bool canUndoEdit() const { return ! undoStack.empty(); }
    bool canRedoEdit() const { return ! redoStack.empty(); }
    // ── 1.4 per-sound controls (params <slot><Pan|Filter|Cutoff|FilterBuild|Space|Tune|TuneBuild|Drive|Mute|Solo>) ──
    static juce::String fxId (int slot, int k);   // k: 0 Pan ... 8 Mute, 9 Solo
    static const char* slotParamPrefix (int slot);
    enum MuteSoloMode { msToggle = 0, msExclusive, msClearAll };
    // lane: a slot, or riserLane (1.5: the RISER has its own lane with M / S)
    static constexpr int riserLane = roll::numSlots, numLanes = roll::numSlots + 1;
    static juce::String msId (int lane, bool solo);
    bool muteSolo (int slot, bool solo, MuteSoloMode mode = msToggle);   // one UNDO step per click
    bool isMuted (int slot) const;
    bool isSoloed (int slot) const;
    bool isAudible (int slot) const;
    void pushParamUndo (const std::vector<int>& paramIndices);           // an UNDO step for these parameters
    // ── 1.5 PRESETS, RANDOM, NEW ROLL, locks (upgrade; Features.h). Each press is one UNDO step (dials, edits and
    // sounds), seeded (seed + press count saved with the session), and keeps locks, the crop, MUTE / SOLO and your
    // edits (RollEdit.h regenLane). Never a kick after the drop, never a 4/4 kick (RollPlan.h), never clipping (a
    // peak check lowers OUTPUT if the new roll would go over -1 dBFS). ──
    bool canRandom() const { return ar::gate::random (unlocked.load()); }
    bool presetAllowed (int i) const;
    bool loadPreset (int i);
    int currentPreset() const { return presetIndex; }
    // 1.5.1 MY PRESETS (Sam, 3 Dec): the whole roll (dials, sounds, edited hits, markers) saved as a file in
    // ~/Music/99Hertz/AutoRoll/Presets/<name>.autoroll. Loading one is one UNDO step, like a built-in preset.
    static juce::File userPresetFolder()   // AUTOROLL_PRESET_DIR: tests never touch the real folder
    {
        if (auto* d = std::getenv ("AUTOROLL_PRESET_DIR")) return juce::File (juce::String (d));
        return exportFolder().getChildFile ("Presets");
    }
    static juce::Array<juce::File> userPresets();
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File& file);
    juce::String currentUserPreset() const { return presetIndex < 0 ? userPresetName : juce::String(); }
    bool isPartLocked (int part) const;
    void setPartLocked (int part, bool locked);      // SOUNDS = all 5 sound locks
    bool isSoundLocked (int slot) const { return (soundLocks >> slot) & 1; }
    void setSoundLocked (int slot, bool locked);
    bool randomPart (int part, bool gentle);         // false = locked / not allowed
    bool newRoll (bool gentle);
    bool randomSound (int slot, bool similar);       // the small per-slot dice (SHIFT = SIMILAR)
    bool randomKnob (const juce::String& paramId);   // OPTION-click / the hover dice
    juce::String describePart (int part) const;      // what it is now, in a few words (the flash after a press)
    void setRandomSeed (juce::uint64 s) { randSeed = s; randCount = 0; }
    juce::uint64 randomSeed() const { return randSeed; }
    juce::uint32 randomCount() const { return randCount; }
    float slotLoudnessDb (int slot) const;           // RANDOM SOUNDS level matching (RMS of the first 150 ms + level)
    // 1.5.1 HISTORY: the last rolls (saved on every RANDOM / NEW ROLL / dice / preset, plus the roll before it).
    // One click on its picture = back to that roll (one UNDO step, so the jump itself can be undone).
    struct ThumbHit { uint8_t slot; float x, gain; };
    static constexpr int historyMax = 8;
    int historySize() const { return (int) history.size(); }
    const std::vector<ThumbHit>& historyThumb (int i) const { return history[(size_t) i].hits; }
    bool jumpToHistory (int i);
    int historyCurrent() const;                       // the picture that matches what you hear now (-1: none)
    std::atomic<double> lastGuardMs { 0.0 };          // 1.5.1: when peakGuard last ran (the editor skips a repeat)
    float peakGuard();                               // renders the roll; lowers OUTPUT if it would clip. Returns the peak
    static bool freeBarFills (const roll::Settings& s);   // the BAR FILLS the free presets use
    int lockedPartMask() const { return partLocks; }
    int uiGrid = 16;                                                 // the editor's grid (hits per whole note), not saved
    double uiZoom = 1.0, uiViewStart = 0.0;                          // 1.3.1 the editor's zoom (a view setting, saved with the session)

    // ── Sounds ──────────────────────────────────────────────────────────────
    struct SlotSource { int builtin = 0; juce::String path; };
    static int numBuiltins (int slot);
    static juce::String builtinName (int slot, int i);
    static int slotCategory (int slot);                  // the DRUM FINDER category a slot browses
    SlotSource source (int slot) const { return sources[(size_t) slot]; }
    roll::SamplePtr current (int slot) const { return chosen[(size_t) slot]; }
    bool loadBuiltin (int slot, int i);
    bool loadFile (int slot, const juce::File& f);
    bool soundAllowed (int slot, const SlotSource& s) const;   // free: only the first built-in snare
    // NEXT / PREV / SIMILAR (upgrade): built-ins first, then your DRUM FINDER sounds of the slot's kind.
    struct BrowseInfo { int pos = -1, total = 0; bool similar = false; juce::String label; };
    BrowseInfo browseInfo (int slot) const;
    bool step (int slot, int dir);                       // false = needs the upgrade
    bool similar (int slot);                             // toggles the SIMILAR list for the slot
    void previewSlot (int slot) { previewRequest = slot; }
    std::atomic<int> selectedSlot { 0 };

    // ── Audition (plays the roll in a loop while the host is stopped) ──
    std::atomic<bool> audition { false };
    roll::RollEngine& getEngine() { return engine; }
    double hostBpm() const { return lastBpm.load(); }
    void setUiTempo (double bpm) { lastBpm = bpm; }   // 1.5: tests / review renders (the host sets it while playing)
    double hostBeatsPerBar() const { return lastBpb.load(); }

    // ── Drag-out (upgrade): the roll from its first hit to the end of the drop bars ──
    juce::File renderAudio (const juce::File& dir);
    juce::File renderMidi (const juce::File& dir);
    static juce::File exportFolder();
    juce::String exportName() const;
    // offline render (tests / demos / drag): from rel ppq `from` to `to` at bpm
    juce::AudioBuffer<float> renderOffline (double sampleRate, double bpm, double from, double to, bool isUnlocked);

private:
    void timerCallback() override;
    void setEdits (roll::EditsPtr e);   // publish to the audio thread
    struct UndoEntry { roll::EditsPtr edits; std::vector<std::pair<int, float>> params; bool hasSounds = false; std::array<SlotSource, roll::numSlots> sounds {}; };   // params it covers (a STYLE pick: all; MUTE / SOLO: those); 1.5: + the sounds (RANDOM SOUNDS, presets)
    UndoEntry captureAll() const;
    void pushUndo (UndoEntry u);
    void applyPartDials (int part, bool gentle, roll::rnd::Rng& rng);
    void randomSounds (unsigned slotMask, bool similar, roll::rnd::Rng& rng);
    void regenLanes (unsigned slotMask);
    roll::rnd::Ctx randomCtx() const;
    bool laneMuted (int lane) const;
    juce::uint64 randSeed = 1;
    juce::uint32 randCount = 0;
    int partLocks = 0, soundLocks = 0, presetIndex = -1;
    juce::String userPresetName;   // the MY PRESETS file last loaded or saved (shown lit)
    UndoEntry captureEdits (bool withParams) const;
    UndoEntry captureParams (const std::vector<int>& which) const;
    UndoEntry captureLike (const UndoEntry& like) const;
    std::vector<int> muteSoloParamIndices() const;
    std::array<std::array<std::atomic<float>*, 10>, roll::numSlots> fxParams {};
    void restore (const UndoEntry& u);
    std::vector<UndoEntry> undoStack, redoStack;
    struct HistoryItem { UndoEntry state; std::vector<ThumbHit> hits; };
    std::vector<HistoryItem> history;
    std::vector<ThumbHit> thumbNow();
    bool sameState (const UndoEntry& a, const UndoEntry& b) const;
    void historyBefore (const UndoEntry& before);   // keeps the roll you had (hand edits included) before a press
    void historyAfter();
    roll::EditsPtr edits;                           // message thread
    roll::EditsPtr pendingEdits, audioEdits;        // sampleLock / audio thread
    bool editsDirty = false;
    std::vector<roll::EditsPtr> retiredEdits;       // freed on the timer once nothing else holds them
    roll::Plan genPlanCache, playPlanCache;
    roll::EditsPtr uiPlanEdits;
    bool uiPlanUnlocked = false;
    void publishSlots();
    roll::SamplePtr builtinSample (int slot, int i);
    std::vector<juce::String> finderList (int slot) const;

    roll::RollEngine engine;
    juce::AudioFormatManager formats;

    std::array<SlotSource, roll::numSlots> sources;
    std::array<roll::SamplePtr, roll::numSlots> chosen;
    std::array<std::vector<roll::SamplePtr>, roll::numSlots> builtins;
    struct Browse { bool similar = false; std::vector<juce::String> paths; juce::String to; };
    std::array<Browse, roll::numSlots> browse;

    juce::SpinLock sampleLock;
    std::array<roll::SamplePtr, roll::numSlots> pending;
    bool pendingDirty = false;
    std::vector<roll::SamplePtr> retired;
    bool lastUnlocked = false;

    std::atomic<int> previewRequest { -1 };
    roll::SamplePtr pendingPreview;                 // DRUM FINDER audition (sampleLock)
    std::vector<roll::SamplePtr> previewKeep;       // the last few auditions stay alive here, so the audio thread never frees one
    std::atomic<bool> playing { false };
    std::atomic<double> lastBpm { 126.0 }, lastBpb { 4.0 };
    std::vector<int> noteOffsets;
    std::vector<std::pair<const char*, std::atomic<float>*>> rawParams;   // id -> value, filled once
    std::vector<std::unique_ptr<juce::String>> idStore;
    roll::Plan uiPlanCache;
    double sr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoRollAudioProcessor)
};
