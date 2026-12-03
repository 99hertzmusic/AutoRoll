#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace roll;

namespace
{
struct Builtin { const char* res; const char* name; };
// Built-in sounds: Sam's own kits only (UK Deep Minimal Tech House Sample Pack, House Drums Vol 1, Tech House Pack,
// 1.1: Video Game Jungle Drum Kit, Hard Groove & Rave Drums draft = Sam's own claps layered). APPEND ONLY: sessions
// save the index.
const std::vector<std::vector<Builtin>>& builtinTable()
{
    static const std::vector<std::vector<Builtin>> t {
        { { "snare_1_garagey_wav", "Garagey" }, { "snare_2_bright_wav", "Bright" }, { "snare_3_house_wav", "House" },
          { "snare_4_propa_wav", "Propa" }, { "snare_5_tight_wav", "Tight" },
          { "snare_6_break_wav", "Break" }, { "snare_7_rim_wav", "Rim" }, { "snare_8_crunch_wav", "Crunch" } },
        { { "clap_1_classic_wav", "Classic" }, { "clap_2_snappy_wav", "Snappy" }, { "clap_3_wide_wav", "Wide" },
          { "clap_4_hard_wav", "Hard" } },
        { { "crash_1_long_wav", "Long" }, { "crash_2_warehouse_wav", "Warehouse" }, { "crash_3_wide_wav", "Wide" } },
        { { "kick_1_deep_wav", "Deep" }, { "kick_2_909_wav", "Punch" }, { "kick_3_house_wav", "House" } },
        { { "tom_1_low_wav", "Low Tom" }, { "tom_2_mid_wav", "Mid Tom" }, { "tom_3_hollow_wav", "Hollow Tom" },
          { "tom_4_conga_wav", "Conga" } },
    };
    return t;
}

const char* const upgradeParamIds[] = { "style", "swing", "pitch", "filter", "space", "width", "riser", "clap", "crash", "kick",
                                        "fill", "fillLength", "clapLevel", "crashLevel", "kickLevel", "fillLevel",
                                        "triplet", "voice", "kickRoll", "filterMode", "crashBuild", "kickRollBars" };

// 1.4 per-sound parameter ids: <prefix><Pan|Filter|Cutoff|FilterBuild|Space|Tune|TuneBuild|Drive|Mute|Solo>
const char* const fxSuffix[] = { "Pan", "Filter", "Cutoff", "FilterBuild", "Space", "Tune", "TuneBuild", "Drive", "Mute", "Solo" };
enum FxIndex { fxPan = 0, fxFilter, fxCutoff, fxFilterBuild, fxSpace, fxTune, fxTuneBuild, fxDrive, fxMute, fxSolo, numFx };

// KICK ROLL length choice <-> bars
int kickRollChoice (int bars) { return bars <= 1 ? 0 : bars >= 4 ? 2 : 1; }

// The VOICE parameter's choices (index) <-> the slot that plays the roll
int voiceSlot (int choice) { return choice == 1 ? clap : choice == 2 ? fill : snare; }
int voiceChoice (int slot) { return slot == clap ? 1 : slot == fill ? 2 : 0; }
}

// ── Parameters ───────────────────────────────────────────────────────────────
juce::AudioProcessorValueTreeState::ParameterLayout AutoRollAudioProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto& d = styles[0];
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto flt = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit, float step = 0.0f)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def,
                                                      AudioParameterFloatAttributes().withLabel (unit)));
    };
    StringArray styleNames; for (auto& s : styles) styleNames.add (String (s.name).toLowerCase().replace ("uk", "UK"));
    choice ("trigger", "Trigger", { "Drop at bar", "MIDI note" }, 0);
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "dropBar", 1 }, "Drop bar", 2, 999, 33));
    choice ("length", "Length", { "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }, d.lengthIdx);
    choice ("style", "Style", styleNames, 0);
    choice ("curveType", "Curve type", { "Steps", "Smooth" }, d.curveType);
    choice ("startRate", "Start rate", { "1/2", "1/4", "1/8", "1/16" }, d.startIdx);
    choice ("endRate", "End rate", { "1/8", "1/16", "1/32", "1/64" }, d.endIdx);
    flt ("curve", "Curve", 0.0f, 100.0f, d.curve * 100.0f, "%", 1.0f);
    flt ("velocity", "Start velocity", -30.0f, 0.0f, d.velDb, "dB", 0.5f);
    flt ("swing", "Swing", 50.0f, 75.0f, d.swing * 100.0f, "%", 1.0f);
    flt ("pitch", "Pitch rise", 0.0f, 24.0f, d.pitch, "st", 0.5f);
    flt ("filter", "Filter sweep", 0.0f, 100.0f, d.filter * 100.0f, "%", 1.0f);
    flt ("space", "Space", 0.0f, 100.0f, d.space * 100.0f, "%", 1.0f);
    flt ("width", "Width", 0.0f, 100.0f, d.width * 100.0f, "%", 1.0f);
    flt ("riser", "Riser", 0.0f, 100.0f, d.riser * 100.0f, "%", 1.0f);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "clap", 1 }, "Clap layer", d.clap));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "crash", 1 }, "Crash", d.crash));
    choice ("kick", "Kick", { "Off", "Drop hit", "Build", "Roll", "Roll + hit" }, d.kick);   // 1.2: no 4/4 kick (RollPlan.h)
    choice ("fill", "End fill", { "None", "Flam", "Tom run", "Reverse", "Gap" }, d.fill);
    choice ("fillLength", "Fill length", { "1/2 beat", "1 beat", "2 beats", "1 bar" }, d.fillLen);
    flt ("snareLevel", "Snare level", -24.0f, 6.0f, 0.0f, "dB", 0.1f);
    flt ("clapLevel", "Clap level", -24.0f, 6.0f, -4.0f, "dB", 0.1f);
    flt ("crashLevel", "Crash level", -24.0f, 6.0f, -3.0f, "dB", 0.1f);
    flt ("kickLevel", "Kick level", -24.0f, 6.0f, 0.0f, "dB", 0.1f);
    flt ("fillLevel", "Fill level", -24.0f, 6.0f, -2.0f, "dB", 0.1f);
    flt ("output", "Output", -24.0f, 6.0f, -3.0f, "dB", 0.1f);
    // 1.1 (added at the end: old sessions load with these at their defaults = the 1.0 sound)
    choice ("triplet", "Triplets", { "Off", "End", "All" }, d.triplet);
    choice ("voice", "Roll voice", { "Snare", "Clap", "Percussion" }, voiceChoice (d.voice));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "kickRoll", 1 }, "Kick roll", d.kickRoll));
    // 1.2 (appended; a 1.1 session gets the 1.1-equivalent values on load: setStateInformation)
    choice ("velShape", "Feel", { "Ramp", "Accents", "Wave" }, d.velShape);
    choice ("filterMode", "Filter type", { "High-pass up", "Low-pass opens" }, d.filterMode);
    choice ("crashBuild", "Crash on every beat", { "Off", "Last bar", "Last 2 bars" }, d.crashBuild);
    choice ("kickRollBars", "Kick roll length", { "1 bar", "2 bars", "4 bars" }, kickRollChoice (d.kickRollBars));
    // 1.4 (appended): per-sound controls + MUTE / SOLO, one set per slot. Defaults = the 1.3 sound exactly.
    for (int s = 0; s < numSlots; ++s)
    {
        const String px (slotParamPrefix (s)), nm (String (slotNames[s]).substring (0, 1) + String (slotNames[s]).substring (1).toLowerCase());
        const String name = s == fill ? String ("Fill") : nm.upToFirstOccurrenceOf (" ", false, false);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { px + "Pan", 1 }, name + " pan", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withLabel ("%")));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { px + "Filter", 1 }, name + " filter", StringArray { "Off", "Low-pass", "High-pass" }, 0));
        NormalisableRange<float> hz (20.0f, 20000.0f); hz.setSkewForCentre (632.0f);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { px + "Cutoff", 1 }, name + " cutoff", hz, 1000.0f, AudioParameterFloatAttributes().withLabel ("Hz")));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { px + "FilterBuild", 1 }, name + " filter build", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { px + "Space", 1 }, name + " space", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withLabel ("%")));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { px + "Tune", 1 }, name + " tune", NormalisableRange<float> (-12.0f, 12.0f, 0.5f), 0.0f, AudioParameterFloatAttributes().withLabel ("st")));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { px + "TuneBuild", 1 }, name + " tune build", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { px + "Drive", 1 }, name + " drive", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withLabel ("%")));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { px + "Mute", 1 }, name + " mute", false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { px + "Solo", 1 }, name + " solo", false));
    }
    return l;
}

AutoRollAudioProcessor::AutoRollAudioProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AutoRoll", createParameterLayout())
{
    formats.registerBasicFormats();
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            auto* id = new juce::String (r->getParameterID());   // kept for the processor's life (tiny)
            idStore.emplace_back (id);
            rawParams.push_back ({ id->toRawUTF8(), apvts.getRawParameterValue (*id) });
        }
    for (int s = 0; s < numSlots; ++s) { chosen[(size_t) s] = builtinSample (s, 0); sources[(size_t) s] = { 0, {} }; }
    for (int s = 0; s < numSlots; ++s)
        for (int k = 0; k < numFx; ++k)
            fxParams[(size_t) s][(size_t) k] = apvts.getRawParameterValue (fxId (s, k));
    noteOffsets.reserve (512);
    setLicenceInfo (licence.check());
    licenceWatcher = std::make_unique<hz::LicenceWatcher> (licence, licenceInfo, [this] (const hz::LicenceInfo& i) { setLicenceInfo (i); });
    publishSlots();
    startTimer (500);
}

AutoRollAudioProcessor::~AutoRollAudioProcessor() { stopTimer(); }

float AutoRollAudioProcessor::param (const char* id) const
{
    for (auto& [k, v] : rawParams) if (std::strcmp (k, id) == 0) return v->load();
    jassertfalse;
    return 0.0f;
}

void AutoRollAudioProcessor::setLicenceInfo (const hz::LicenceInfo& i)
{
    licenceInfo = i;
    unlocked.store (i.unlocked());
    ++licenceVersion;
    if (i.unlocked() != lastUnlocked) { lastUnlocked = i.unlocked(); publishSlots(); }
}

bool AutoRollAudioProcessor::usesUpgradeSettings() const
{
    for (auto* id : upgradeParamIds)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
            if (std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-4f) return true;
    for (int s = 0; s < numSlots; ++s)
        if (sources[(size_t) s].builtin != 0 || sources[(size_t) s].path.isNotEmpty()) return true;
    for (int s = 0; s < numSlots; ++s)   // 1.4: per-sound controls (MUTE / SOLO are free)
        for (int k = 0; k < fxMute; ++k)
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (fxId (s, k))))
                if (std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-4f) return true;
    return isEdited();   // 1.3: edited hits / markers
}

void AutoRollAudioProcessor::setParam (const char* id, float plain)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

void AutoRollAudioProcessor::applyStyle (int i)
{
    i = juce::jlimit (0, numStyles - 1, i);
    const auto& s = styles[i];
    // 1.3: a style is a new roll, so it starts without your edits. UNDO brings the old style AND the edits back.
    if (isEdited())
    {
        undoStack.push_back (captureEdits (true));
        if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
        redoStack.clear();
        setEdits (nullptr);
    }
    setParam ("style", (float) i);
    setParam ("length", (float) s.lengthIdx);
    setParam ("curveType", (float) s.curveType);
    setParam ("startRate", (float) s.startIdx);
    setParam ("endRate", (float) s.endIdx);
    setParam ("curve", s.curve * 100.0f);
    setParam ("velocity", s.velDb);
    setParam ("swing", s.swing * 100.0f);
    setParam ("pitch", s.pitch);
    setParam ("filter", s.filter * 100.0f);
    setParam ("space", s.space * 100.0f);
    setParam ("width", s.width * 100.0f);
    setParam ("riser", s.riser * 100.0f);
    setParam ("clap", s.clap ? 1.0f : 0.0f);
    setParam ("crash", s.crash ? 1.0f : 0.0f);
    setParam ("kick", (float) s.kick);
    setParam ("fill", (float) s.fill);
    setParam ("fillLength", (float) s.fillLen);
    setParam ("triplet", (float) s.triplet);
    setParam ("voice", (float) voiceChoice (s.voice));
    setParam ("kickRoll", s.kickRoll ? 1.0f : 0.0f);
    setParam ("velShape", (float) s.velShape);
    setParam ("filterMode", (float) s.filterMode);
    setParam ("crashBuild", (float) s.crashBuild);
    setParam ("kickRollBars", (float) kickRollChoice (s.kickRollBars));
    // the style's built-in sounds, but only over a built-in: a sound of your own stays put
    const int snd[] = { s.snareSnd, s.clapSnd, -1, -1, s.fillSnd };
    for (int slot = 0; slot < numSlots; ++slot)
        if (snd[slot] >= 0 && sources[(size_t) slot].path.isEmpty() && sources[(size_t) slot].builtin != snd[slot])
            loadBuiltin (slot, snd[slot]);
}

EngineSettings AutoRollAudioProcessor::rawSettings() const
{
    EngineSettings e;
    auto& p = e.plan;
    auto ci = [this] (const char* id) { return (int) std::lround (param (id)); };
    e.trigger = ci ("trigger");
    e.dropBar = ci ("dropBar");
    p.lengthBars = lengthChoices[juce::jlimit (0, 4, ci ("length"))];
    p.curveType = ci ("curveType");
    p.startDiv = startChoices[juce::jlimit (0, 3, ci ("startRate"))];
    p.endDiv = endChoices[juce::jlimit (0, 3, ci ("endRate"))];
    // snapped to each dial's own steps, so a session that went through the host (or a file) renders bit-identically
    auto pct = [this] (const char* id) { return (float) std::round (param (id)) / 100.0f; };
    auto half = [this] (const char* id) { return (float) std::round (param (id) * 2.0f) * 0.5f; };
    p.curve = pct ("curve");
    p.velStartDb = half ("velocity");
    p.swing = pct ("swing");
    p.pitch = half ("pitch");
    p.filter = pct ("filter");
    p.space = pct ("space");
    p.width = pct ("width");
    p.riser = pct ("riser");
    p.clap = param ("clap") > 0.5f;
    p.crash = param ("crash") > 0.5f;
    p.kick = ci ("kick");
    p.fill = ci ("fill");
    p.fillLen = ci ("fillLength");
    p.triplet = juce::jlimit (0, 2, ci ("triplet"));
    p.voice = voiceSlot (ci ("voice"));
    p.kickRoll = param ("kickRoll") > 0.5f;
    p.velShape = juce::jlimit (0, 2, ci ("velShape"));
    p.filterMode = juce::jlimit (0, 1, ci ("filterMode"));
    p.crashBuild = crashBuildChoices[juce::jlimit (0, 2, ci ("crashBuild"))];
    p.kickRollBars = kickRollChoices[juce::jlimit (0, 2, ci ("kickRollBars"))];
    p.bpm = lastBpm.load();
    p.beatsPerBar = lastBpb.load();
    const char* lv[] = { "snareLevel", "clapLevel", "crashLevel", "kickLevel", "fillLevel" };
    for (int s = 0; s < numSlots; ++s) e.slotGain[(size_t) s] = juce::Decibels::decibelsToGain (param (lv[s]));
    e.output = juce::Decibels::decibelsToGain (param ("output"));
    // 1.4 per-sound controls + MUTE / SOLO (solo is additive; any solo mutes the rest; mute beats solo)
    bool anySolo = false;
    for (int s = 0; s < numSlots; ++s) anySolo |= fxParams[(size_t) s][fxSolo]->load() > 0.5f;
    for (int s = 0; s < numSlots; ++s)
    {
        const auto& v = fxParams[(size_t) s];
        auto& fx = e.fx[(size_t) s];
        fx.pan = std::round (v[fxPan]->load()) / 100.0f;
        fx.filterType = juce::jlimit (0, 2, (int) std::lround (v[fxFilter]->load()));
        fx.cutoff = juce::jlimit (20.0f, 20000.0f, v[fxCutoff]->load());
        fx.filterBuild = v[fxFilterBuild]->load() > 0.5f;
        fx.space = std::round (v[fxSpace]->load()) / 100.0f;
        fx.tune = std::round (v[fxTune]->load() * 2.0f) * 0.5f;
        fx.tuneBuild = v[fxTuneBuild]->load() > 0.5f;
        fx.drive = std::round (v[fxDrive]->load()) / 100.0f;
        const bool mute = v[fxMute]->load() > 0.5f, solo = v[fxSolo]->load() > 0.5f;
        fx.audible = ! mute && (! anySolo || solo);
    }
    return e;
}

juce::String AutoRollAudioProcessor::fxId (int slot, int k)
{
    return juce::String (slotParamPrefix (slot)) + fxSuffix[juce::jlimit (0, (int) numFx - 1, k)];
}

const char* AutoRollAudioProcessor::slotParamPrefix (int slot)
{
    static const char* const px[] = { "snare", "clap", "crash", "kick", "fill" };
    return px[juce::jlimit (0, numSlots - 1, slot)];
}

bool AutoRollAudioProcessor::muteSolo (int slot, bool solo, MuteSoloMode mode)
{
    if (slot < 0 || slot >= numSlots) return false;
    // one UNDO step per click, through the normal parameter path (the host sees it)
    pushParamUndo (muteSoloParamIndices());
    auto set = [this] (int s, int k, bool on) { setParam (fxId (s, k).toRawUTF8(), on ? 1.0f : 0.0f); };
    const int k = solo ? fxSolo : fxMute;
    const bool cur = fxParams[(size_t) slot][(size_t) k]->load() > 0.5f;
    if (mode == msClearAll) for (int s = 0; s < numSlots; ++s) set (s, k, false);
    else if (mode == msExclusive) for (int s = 0; s < numSlots; ++s) set (s, k, s == slot ? ! (cur && [&] { for (int o = 0; o < numSlots; ++o) if (o != slot && fxParams[(size_t) o][(size_t) k]->load() > 0.5f) return false; return true; }()) : false);
    else set (slot, k, ! cur);
    return true;
}

bool AutoRollAudioProcessor::isMuted (int slot) const { return fxParams[(size_t) slot][fxMute]->load() > 0.5f; }
bool AutoRollAudioProcessor::isSoloed (int slot) const { return fxParams[(size_t) slot][fxSolo]->load() > 0.5f; }
bool AutoRollAudioProcessor::isAudible (int slot) const { return rawSettings().fx[(size_t) slot].audible; }

std::vector<int> AutoRollAudioProcessor::muteSoloParamIndices() const
{
    std::vector<int> v;
    auto prms = getParameters();
    for (int i = 0; i < prms.size(); ++i)
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prms[i]))
            if (r->getParameterID().endsWith ("Mute") || r->getParameterID().endsWith ("Solo")) v.push_back (i);
    return v;
}

EngineSettings AutoRollAudioProcessor::effectiveSettings (bool u) const
{
    auto e = rawSettings();
    auto& p = e.plan;
    if (! ar::gate::swing (u)) { p.swing = 0.5f; p.triplet = tripletOff; }
    if (! ar::gate::rise (u)) { p.pitch = 0.0f; p.filter = 0.0f; p.space = 0.0f; p.width = 0.0f; p.filterMode = filterHighPass; }
    if (! ar::gate::extras (u))
    {
        p.clap = false; p.crash = false; p.kick = kickOff; p.fill = fillNone; p.riser = 0.0f;
        p.voice = snare; p.kickRoll = false; p.crashBuild = 0;
    }
    if (! ar::gate::soundFx (u))   // 1.4: per-sound controls are the upgrade; MUTE / SOLO stay (free)
        for (auto& fx : e.fx) { const bool a = fx.audible; fx = SlotFx(); fx.audible = a; }
    return e;
}

const Plan& AutoRollAudioProcessor::uiPlan()
{
    const bool u = unlocked.load();
    auto s = effectiveSettings (u);
    s.plan.bpm = lastBpm.load(); s.plan.beatsPerBar = lastBpb.load();
    const auto e = ar::gate::edit (u) ? edits : nullptr;
    if (uiPlanCache.events.empty() || uiPlanCache.s != s.plan || uiPlanEdits != e || uiPlanUnlocked != u)
    {
        build (s.plan, uiPlanCache);
        applyEdits (uiPlanCache, e.get(), false);
        uiPlanEdits = e; uiPlanUnlocked = u;
    }
    return uiPlanCache;
}

const Plan& AutoRollAudioProcessor::genPlan()
{
    auto s = effectiveSettings (unlocked.load());
    s.plan.bpm = lastBpm.load(); s.plan.beatsPerBar = lastBpb.load();
    if (genPlanCache.events.empty() || genPlanCache.s != s.plan) build (s.plan, genPlanCache);
    return genPlanCache;
}

const Plan& AutoRollAudioProcessor::playPlan()
{
    const bool u = unlocked.load();
    auto s = effectiveSettings (u);
    s.plan.bpm = lastBpm.load(); s.plan.beatsPerBar = lastBpb.load();
    build (s.plan, playPlanCache);
    applyEdits (playPlanCache, ar::gate::edit (u) ? edits.get() : nullptr, true);
    return playPlanCache;
}

// ── 1.3 NOTE EDITOR ──────────────────────────────────────────────────────────
void AutoRollAudioProcessor::setEdits (EditsPtr e)
{
    if (e != nullptr && ! e->any()) e = nullptr;   // nothing left to edit: back to the plain roll
    edits = e;
    const juce::SpinLock::ScopedLockType l (sampleLock);
    if (pendingEdits != nullptr) retiredEdits.push_back (pendingEdits);
    pendingEdits = e;
    editsDirty = true;
}

AutoRollAudioProcessor::UndoEntry AutoRollAudioProcessor::captureEdits (bool withParams) const
{
    UndoEntry u; u.edits = edits;
    if (withParams)
    {
        auto prms = getParameters();
        for (int i = 0; i < prms.size(); ++i) u.params.push_back ({ i, prms[i]->getValue() });
    }
    return u;
}

AutoRollAudioProcessor::UndoEntry AutoRollAudioProcessor::captureParams (const std::vector<int>& which) const
{
    UndoEntry u; u.edits = edits;
    auto prms = getParameters();
    for (int i : which) if (i >= 0 && i < prms.size()) u.params.push_back ({ i, prms[i]->getValue() });
    return u;
}

void AutoRollAudioProcessor::pushParamUndo (const std::vector<int>& which)
{
    undoStack.push_back (captureParams (which));
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void AutoRollAudioProcessor::restore (const UndoEntry& u)
{
    auto prms = getParameters();
    for (auto& [i, v] : u.params)
        if (i >= 0 && i < prms.size() && std::abs (prms[i]->getValue() - v) > 1.0e-7f)
        {
            prms[i]->beginChangeGesture(); prms[i]->setValueNotifyingHost (v); prms[i]->endChangeGesture();   // the host sees it
        }
    setEdits (u.edits);
}

AutoRollAudioProcessor::UndoEntry AutoRollAudioProcessor::captureLike (const UndoEntry& like) const
{
    std::vector<int> which;
    for (auto& pv : like.params) which.push_back (pv.first);
    return captureParams (which);
}

bool AutoRollAudioProcessor::edit (const std::function<bool (Edits&, const Plan&)>& op, bool undoable)
{
    if (! canEdit()) return false;
    const auto& gen = genPlan();
    auto next = edits != nullptr ? std::make_shared<Edits> (*edits) : std::make_shared<Edits>();
    if (! op (*next, gen)) return false;
    if (undoable)
    {
        undoStack.push_back (captureEdits (false));
        if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
        redoStack.clear();
    }
    setEdits (next);
    return true;
}

bool AutoRollAudioProcessor::resetEdits()
{
    if (! canEdit() || ! isEdited()) return false;
    undoStack.push_back (captureEdits (false));
    redoStack.clear();
    setEdits (nullptr);
    return true;
}

bool AutoRollAudioProcessor::undoEdit()
{
    if (undoStack.empty() || (! canEdit() && undoStack.back().edits != edits)) return false;   // free: MUTE / SOLO undo
    auto u = undoStack.back(); undoStack.pop_back();
    redoStack.push_back (captureLike (u));
    restore (u);
    return true;
}

bool AutoRollAudioProcessor::redoEdit()
{
    if (redoStack.empty() || (! canEdit() && redoStack.back().edits != edits)) return false;
    auto r = redoStack.back(); redoStack.pop_back();
    undoStack.push_back (captureLike (r));
    restore (r);
    return true;
}

// ── Sounds ───────────────────────────────────────────────────────────────────
int AutoRollAudioProcessor::numBuiltins (int slot) { return (int) builtinTable()[(size_t) juce::jlimit (0, numSlots - 1, slot)].size(); }
juce::String AutoRollAudioProcessor::builtinName (int slot, int i)
{
    const auto& t = builtinTable()[(size_t) juce::jlimit (0, numSlots - 1, slot)];
    return i >= 0 && i < (int) t.size() ? juce::String (t[(size_t) i].name) : juce::String();
}

int AutoRollAudioProcessor::slotCategory (int slot)
{
    switch (slot)
    {
        case snare: return df::snare;
        case clap:  return df::clap;
        case crash: return df::cymbal;
        case kick:  return df::kick;
        default:    return df::tom;
    }
}

SamplePtr AutoRollAudioProcessor::builtinSample (int slot, int i)
{
    auto& cache = builtins[(size_t) slot];
    const auto& t = builtinTable()[(size_t) slot];
    if (cache.size() != t.size()) cache.resize (t.size());
    i = juce::jlimit (0, (int) t.size() - 1, i);
    if (cache[(size_t) i] == nullptr)
    {
        int size = 0;
        if (auto* data = BinaryData::getNamedResource (t[(size_t) i].res, size))
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (new juce::MemoryInputStream (data, (size_t) size, false), true));
            if (r != nullptr)
            {
                juce::AudioBuffer<float> b ((int) r->numChannels, (int) r->lengthInSamples);
                r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
                cache[(size_t) i] = makeSample (b, r->sampleRate, t[(size_t) i].name, {}, i, slot == snare);
            }
        }
    }
    return cache[(size_t) i];
}

bool AutoRollAudioProcessor::soundAllowed (int slot, const SlotSource& s) const
{
    if (ar::gate::sounds (unlocked.load())) return true;
    return s.path.isEmpty() && s.builtin == 0 && slot >= 0;
}

bool AutoRollAudioProcessor::loadBuiltin (int slot, int i)
{
    if (slot < 0 || slot >= numSlots) return false;
    auto smp = builtinSample (slot, i);
    if (smp == nullptr) return false;
    chosen[(size_t) slot] = smp;
    sources[(size_t) slot] = { juce::jlimit (0, numBuiltins (slot) - 1, i), {} };
    publishSlots();
    return true;
}

bool AutoRollAudioProcessor::loadFile (int slot, const juce::File& f)
{
    if (slot < 0 || slot >= numSlots) return false;
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
    if (r == nullptr || r->lengthInSamples <= 0 || r->sampleRate <= 0) return false;
    const int n = (int) juce::jmin<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 6.0));
    juce::AudioBuffer<float> b ((int) juce::jlimit (1u, 2u, r->numChannels), n);
    r->read (&b, 0, n, 0, true, b.getNumChannels() > 1);
    auto smp = makeSample (b, r->sampleRate, f.getFileNameWithoutExtension(), f.getFullPathName(), -1, slot == snare);
    if (smp->data.getNumSamples() < 4) return false;
    chosen[(size_t) slot] = smp;
    sources[(size_t) slot] = { -1, f.getFullPathName() };
    publishSlots();
    return true;
}

void AutoRollAudioProcessor::publishSlots()
{
    const bool u = unlocked.load();
    std::array<SamplePtr, numSlots> next;
    for (int s = 0; s < numSlots; ++s)
        next[(size_t) s] = (u || soundAllowed (s, sources[(size_t) s])) ? chosen[(size_t) s] : builtinSample (s, 0);
    const juce::SpinLock::ScopedLockType l (sampleLock);
    for (int s = 0; s < numSlots; ++s)
    {
        auto& p = pending[(size_t) s];
        if (p == next[(size_t) s]) continue;
        if (p != nullptr && p->path.isNotEmpty()) retired.push_back (p);   // built-ins stay cached anyway
        p = next[(size_t) s];
    }
    pendingDirty = true;
}

void AutoRollAudioProcessor::timerCallback()
{
    {   // 1.3: edit layers the audio thread has let go of
        const juce::SpinLock::ScopedLockType l (sampleLock);
        retiredEdits.erase (std::remove_if (retiredEdits.begin(), retiredEdits.end(), [] (const EditsPtr& e) { return e.use_count() <= 1; }), retiredEdits.end());
    }
    // Free swapped-out sounds once neither the engine nor a voice uses them (never on the audio thread).
    for (auto it = retired.begin(); it != retired.end();)
    {
        bool inUse = false;
        { const juce::SpinLock::ScopedLockType l (sampleLock); inUse = it->use_count() > 1; }
        bool isChosen = false;
        for (auto& c : chosen) if (c == *it) isChosen = true;
        if (! inUse && ! isChosen) it = retired.erase (it); else ++it;
    }
}

std::vector<juce::String> AutoRollAudioProcessor::finderList (int slot) const
{
    std::vector<juce::String> out;
    const bool u = unlocked.load();
    if (! ar::gate::drumFinder (u)) return out;
    library->start();
    auto snap = library->snapshot();
    auto add = [&] (int cat) { for (int i : library->list (*snap, cat, u, {}, df::DrumLibrary::all)) out.push_back (snap->entries[(size_t) i].path); };
    add (slotCategory (slot));
    if (slot == fill) add (df::perc);
    return out;
}

AutoRollAudioProcessor::BrowseInfo AutoRollAudioProcessor::browseInfo (int slot) const
{
    BrowseInfo bi;
    const auto& b = browse[(size_t) slot];
    const auto& src = sources[(size_t) slot];
    if (b.similar)
    {
        bi.similar = true; bi.total = (int) b.paths.size();
        for (int i = 0; i < bi.total; ++i) if (b.paths[(size_t) i] == src.path) bi.pos = i;
        bi.label = "SIMILAR TO " + b.to.toUpperCase();
        return bi;
    }
    const int nb = numBuiltins (slot);
    const auto list = finderList (slot);
    bi.total = nb + (int) list.size();
    if (src.path.isEmpty()) { bi.pos = src.builtin; bi.label = "BUILT-IN"; }
    else
    {
        for (int i = 0; i < (int) list.size(); ++i) if (list[(size_t) i] == src.path) { bi.pos = nb + i; break; }
        bi.label = "DRUM FINDER";
    }
    return bi;
}

bool AutoRollAudioProcessor::step (int slot, int dir)
{
    if (slot < 0 || slot >= numSlots || ! ar::gate::sounds (unlocked.load())) return false;
    auto& b = browse[(size_t) slot];
    const auto& src = sources[(size_t) slot];
    bool ok = false;
    if (b.similar && ! b.paths.empty())
    {
        int pos = -1;
        for (int i = 0; i < (int) b.paths.size(); ++i) if (b.paths[(size_t) i] == src.path) pos = i;
        const int n = (int) b.paths.size();
        for (int tries = 0; tries < n && ! ok; ++tries)
        {
            pos = pos < 0 ? (dir > 0 ? 0 : n - 1) : (pos + dir + n) % n;
            ok = loadFile (slot, juce::File (b.paths[(size_t) pos]));
        }
    }
    else
    {
        const int nb = numBuiltins (slot);
        const auto list = finderList (slot);
        const int n = nb + (int) list.size();
        int pos = src.path.isEmpty() ? src.builtin : -1;
        if (pos < 0) for (int i = 0; i < (int) list.size(); ++i) if (list[(size_t) i] == src.path) { pos = nb + i; break; }
        for (int tries = 0; tries < n && ! ok; ++tries)
        {
            pos = pos < 0 ? (dir > 0 ? 0 : n - 1) : (pos + dir + n) % n;
            ok = pos < nb ? loadBuiltin (slot, pos) : loadFile (slot, juce::File (list[(size_t) (pos - nb)]));
        }
    }
    if (ok && ! engine.uiActive.load()) previewSlot (slot);
    return true;
}

bool AutoRollAudioProcessor::similar (int slot)
{
    if (slot < 0 || slot >= numSlots || ! ar::gate::drumFinder (unlocked.load())) return false;
    auto& b = browse[(size_t) slot];
    if (b.similar) { b.similar = false; b.paths.clear(); return true; }
    auto cur = chosen[(size_t) slot];
    if (cur == nullptr || ! cur->feat.valid) return true;
    library->start();
    auto snap = library->snapshot();
    // DRUM FINDER's own SIMILAR search (works for built-in sounds too), excluding the sound itself
    const int self = cur->path.isNotEmpty() ? snap->find (cur->path) : -1;
    const auto near = library->similarTo (*snap, cur->feat, slotCategory (slot), 20, true, self,
                                          self >= 0 ? snap->entries[(size_t) self].size : -1, self >= 0 ? snap->entries[(size_t) self].name : juce::String());
    b.paths.clear();
    for (auto& [i, d] : near) b.paths.push_back (snap->entries[(size_t) i].path);
    b.to = cur->name;
    b.similar = ! b.paths.empty();
    if (b.similar) step (slot, 1);
    return true;
}

// ── DRUM FINDER host (the browser panel loads / auditions through these) ─────
juce::String AutoRollAudioProcessor::finderPath (int slot) const
{
    return slot >= 0 && slot < numSlots ? sources[(size_t) slot].path : juce::String();
}

juce::String AutoRollAudioProcessor::finderName (int slot) const
{
    const auto c = slot >= 0 && slot < numSlots ? chosen[(size_t) slot] : nullptr;
    return c != nullptr ? c->name : juce::String();
}

df::Features AutoRollAudioProcessor::finderFeatures (int slot) const
{
    const auto c = slot >= 0 && slot < numSlots ? chosen[(size_t) slot] : nullptr;
    return c != nullptr ? c->feat : df::Features();
}

bool AutoRollAudioProcessor::finderLoad (int slot, const juce::File& f)
{
    if (! ar::gate::sounds (unlocked.load()) || slot < 0 || slot >= numSlots) return false;
    browse[(size_t) slot].similar = false;   // a pick from the browser ends a SIMILAR run on the slot's keys
    return loadFile (slot, f);
}

void AutoRollAudioProcessor::finderPreview (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
    if (r == nullptr || r->lengthInSamples <= 0 || r->sampleRate <= 0) return;
    const int n = (int) juce::jmin<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 4.0));
    juce::AudioBuffer<float> b ((int) juce::jlimit (1u, 2u, r->numChannels), n);
    r->read (&b, 0, n, 0, true, b.getNumChannels() > 1);
    auto smp = makeSample (b, r->sampleRate, f.getFileNameWithoutExtension(), f.getFullPathName(), -1, false);
    previewKeep.push_back (smp);
    if (previewKeep.size() > 8) previewKeep.erase (previewKeep.begin());
    const juce::SpinLock::ScopedLockType l (sampleLock);
    pendingPreview = smp;
}

// ── Audio ────────────────────────────────────────────────────────────────────
bool AutoRollAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono()) && layouts.getMainInputChannelSet().isDisabled();
}

void AutoRollAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    engine.prepare (sampleRate, samplesPerBlock);
    const juce::SpinLock::ScopedLockType l (sampleLock);
    pendingDirty = true;
}

void AutoRollAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    {
        const juce::SpinLock::ScopedTryLockType l (sampleLock);
        if (l.isLocked() && pendingDirty)
        {
            for (int s = 0; s < numSlots; ++s) engine.setSample (s, pending[(size_t) s]);
            pendingDirty = false;
        }
        if (l.isLocked() && pendingPreview != nullptr) { engine.previewSample (pendingPreview); pendingPreview = nullptr; }
        if (l.isLocked() && editsDirty) { audioEdits = pendingEdits; editsDirty = false; }   // the old one is on the retire list
    }

    Transport t;
    t.bpm = lastBpm.load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (*b > 1.0) t.bpm = *b;
            if (auto ts = pos->getTimeSignature(); ts.hasValue() && ts->denominator > 0)
                t.beatsPerBar = juce::jlimit (1.0, 32.0, ts->numerator * 4.0 / ts->denominator);
            t.playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) t.ppq = *q; else t.playing = false;
            t.looping = pos->getIsLooping();
            if (auto lp = pos->getLoopPoints()) { t.loopStart = lp->ppqStart; t.loopEnd = lp->ppqEnd; } else t.looping = false;
        }
    lastBpm = t.bpm;
    lastBpb = t.beatsPerBar;
    playing = t.playing || audition.load();

    noteOffsets.clear();
    for (const auto m : midi)
        if (m.getMessage().isNoteOn() && (int) noteOffsets.size() < (int) noteOffsets.capacity())
            noteOffsets.push_back (juce::jlimit (0, juce::jmax (0, n - 1), m.samplePosition));
    std::sort (noteOffsets.begin(), noteOffsets.end());

    engine.setSettings (effectiveSettings (unlocked.load()));
    if (ar::gate::edit (unlocked.load())) engine.setEdits (audioEdits); else engine.setEdits (nullptr);
    engine.setAudition (audition.load() && ! t.playing);
    if (const int pr = previewRequest.exchange (-1); pr >= 0) engine.preview (pr);

    if (buffer.getNumChannels() >= 2)
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n, t, noteOffsets.data(), (int) noteOffsets.size());
    else if (buffer.getNumChannels() == 1)
    {
        // mono out: render into the spare half of the buffer is not possible, so use a small stack loop
        float l[256], r[256];
        for (int done = 0; done < n;)
        {
            const int m = juce::jmin (256, n - done);
            Transport tt = t; tt.ppq = t.ppq + done * t.bpm / 60.0 / sr;
            engine.process (l, r, m, tt, nullptr, 0);
            auto* o = buffer.getWritePointer (0, done);
            for (int i = 0; i < m; ++i) o[i] = 0.5f * (l[i] + r[i]);
            done += m;
        }
    }
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    midi.clear();
}

// ── Offline render + drag-out ────────────────────────────────────────────────
juce::AudioBuffer<float> AutoRollAudioProcessor::renderOffline (double rate, double bpm, double from, double to, bool u)
{
    RollEngine e;
    e.prepare (rate, 512);
    auto s = effectiveSettings (u);
    s.trigger = atBar;
    s.dropBar = s.plan.lengthBars + 5;   // roll starts at bar 5: room for a kick lead-in
    e.setSettings (s);
    e.setEdits (ar::gate::edit (u) ? edits : nullptr);   // the edited hits + markers, exactly as they play
    for (int i = 0; i < numSlots; ++i)
        e.setSample (i, (u || soundAllowed (i, sources[(size_t) i])) ? chosen[(size_t) i] : builtinSample (i, 0));
    Transport t; t.playing = true; t.bpm = bpm; t.beatsPerBar = lastBpb.load();
    const double anchor = 4.0 * t.beatsPerBar;
    const int total = juce::jmax (1, (int) std::ceil ((to - from) * 60.0 / bpm * rate));
    juce::AudioBuffer<float> out (2, total);
    out.clear();
    for (int done = 0; done < total;)
    {
        const int m = juce::jmin (512, total - done);
        t.ppq = anchor + from + done * bpm / 60.0 / rate;
        e.process (out.getWritePointer (0, done), out.getWritePointer (1, done), m, t);
        done += m;
    }
    return out;
}

juce::File AutoRollAudioProcessor::exportFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("99Hertz").getChildFile ("AutoRoll");
}

juce::String AutoRollAudioProcessor::exportName() const
{
    const auto s = rawSettings();
    const int st = juce::jlimit (0, numStyles - 1, (int) std::lround (param ("style")));
    // "TECH HOUSE" -> "Tech House", "JUNGLE / DNB" -> "Jungle - DnB" (file-name safe)
    juce::StringArray words;
    words.addTokens (juce::String (styles[st].name).replace ("/", "-"), " ", {});
    words.removeEmptyStrings();
    for (auto& w : words) w = w.substring (0, 1) + w.substring (1).toLowerCase();
    juce::String style = words.joinIntoString (" ").replace ("Uk", "UK").replace ("Dnb", "DnB");
    return "AutoRoll " + style + " " + juce::String (s.plan.lengthBars) + (s.plan.lengthBars == 1 ? " bar " : " bars ")
         + juce::String (juce::roundToInt (lastBpm.load())) + " bpm";
}

juce::File AutoRollAudioProcessor::renderAudio (const juce::File& dir)
{
    const bool u = unlocked.load();
    if (! ar::gate::drag (u)) return {};
    dir.createDirectory();
    const auto& plan = playPlan();
    const double rate = sr > 0 ? sr : 44100.0;
    // 1.3.1: the (cropped) roll from its bar 1, the drop and 2 bars for the crash to ring
    auto audio = renderOffline (rate, lastBpm.load(), plan.cropStart(), plan.last, u);
    auto f = dir.getChildFile (exportName() + ".wav").getNonexistentSibling();
    std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
    if (os == nullptr) return {};
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), rate, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    return f;
}

juce::File AutoRollAudioProcessor::renderMidi (const juce::File& dir)
{
    const bool u = unlocked.load();
    if (! ar::gate::drag (u)) return {};
    dir.createDirectory();
    const auto& plan = playPlan();
    const int tpq = 960;
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / lastBpm.load())), 0);
    const int bpb = (int) std::round (lastBpb.load());
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (juce::jmax (1, bpb), 4), 0);
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "AutoRoll"), 0);
    const auto s = effectiveSettings (u);
    for (const auto& e : plan.events)
    {
        if (! s.fx[(size_t) e.slot].audible) continue;   // 1.4: MUTE / SOLO (what you hear is what you drag)
        if (e.ppq < plan.cropStart() - 1.0e-9 || e.ppq >= plan.last) continue;   // 1.3.1: the crop (already moved onto the drop)
        int note = 38;
        switch (e.slot)
        {
            case clap:  note = 39; break;
            case crash: note = 49; break;
            case kick:  note = 36; break;
            case fill:  note = e.semis > 2.0f ? 50 : e.semis > -2.0f ? 48 : e.semis > -5.0f ? 47 : e.semis > -8.0f ? 45 : 41; break;
            default: break;
        }
        const float g = e.gain * s.slotGain[(size_t) e.slot];
        const auto vel = (juce::uint8) juce::jlimit (1, 127, (int) std::round (127.0 * std::sqrt (juce::jmin (1.0f, g))));
        const double on = (e.ppq - plan.cropStart()) * tpq;   // the drag starts at the crop's bar 1
        const double dur = (e.flags & evReverse) ? (plan.len - e.ppq) * tpq : tpq / 8.0;
        seq.addEvent (juce::MidiMessage::noteOn (10, note, vel), on);
        seq.addEvent (juce::MidiMessage::noteOff (10, note), on + dur);
    }
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);
    auto f = dir.getChildFile (exportName() + ".mid").getNonexistentSibling();
    juce::FileOutputStream os (f);
    if (! os.openedOk() || ! mf.writeTo (os)) return {};
    return f;
}

// ── State ────────────────────────────────────────────────────────────────────
void AutoRollAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    auto sounds = state.getOrCreateChildWithName ("Sounds", nullptr);
    sounds.removeAllChildren (nullptr);
    for (int s = 0; s < numSlots; ++s)
    {
        juce::ValueTree v ("Slot");
        v.setProperty ("i", s, nullptr);
        v.setProperty ("builtin", sources[(size_t) s].builtin, nullptr);
        v.setProperty ("path", sources[(size_t) s].path, nullptr);
        sounds.appendChild (v, nullptr);
    }
    // 1.3 NOTE EDITOR: the edit layer (appended; a 1.1 / 1.2 session has none and loads as the plain roll)
    state.removeChild (state.getChildWithName ("Edits"), nullptr);
    if (isEdited())
    {
        juce::ValueTree ev ("Edits");
        ev.setProperty ("madeLen", edits->madeLen, nullptr);
        ev.setProperty ("markFrom", edits->markFrom, nullptr);
        ev.setProperty ("markTo", edits->markTo, nullptr);
        for (int s = 0; s < numSlots; ++s)
        {
            if (! edits->edited[(size_t) s]) continue;
            juce::MemoryOutputStream mo;   // little-endian, exact (bit-identical after a reload)
            for (auto& h : edits->hits[(size_t) s])
            {
                mo.writeDouble (h.ppq); mo.writeFloat (h.gain); mo.writeFloat (h.semisOff); mo.writeFloat (h.pan);
                mo.writeByte ((char) (h.panFollows ? 1 : 0)); mo.writeByte ((char) h.flags);
            }
            juce::ValueTree lane ("Lane");
            lane.setProperty ("slot", s, nullptr);
            lane.setProperty ("hits", mo.getMemoryBlock().toBase64Encoding(), nullptr);
            ev.appendChild (lane, nullptr);
        }
        state.appendChild (ev, nullptr);
    }
    state.setProperty ("viewZoom", uiZoom, nullptr);         // 1.3.1: the editor's zoom (view only)
    state.setProperty ("viewStart", uiViewStart, nullptr);
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void AutoRollAudioProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    // 1.2: a session saved before 1.2 has no FEEL / FILTER TYPE / 1/4 CRASH / KICK ROLL length: give it 1.1's sound
    // (ramp, high-pass, no 1/4 crashes). Its KICK was AFTER DROP / OUT + BACK / IN TILL FILL, all 4/4 patterns, which
    // AutoRoll no longer plays (Sam, 2 Dec 2026): those become OFF.
    auto paramNode = [&state] (const char* id) { return state.getChildWithProperty ("id", id); };
    if (! paramNode ("velShape").isValid())
    {
        auto add = [&state] (const char* id, float v) { juce::ValueTree t ("PARAM"); t.setProperty ("id", id, nullptr); t.setProperty ("value", v, nullptr); state.appendChild (t, nullptr); };
        add ("velShape", (float) velRamp);
        add ("filterMode", (float) filterHighPass);
        add ("crashBuild", 0.0f);
        add ("kickRollBars", 1.0f);
        if (auto k = paramNode ("kick"); k.isValid() && (int) k.getProperty ("value") >= kickBuild) k.setProperty ("value", (float) kickOff, nullptr);
    }
    auto sounds = state.getChildWithName ("Sounds");
    state.removeChild (sounds, nullptr);
    uiZoom = juce::jmax (1.0, (double) state.getProperty ("viewZoom", 1.0));
    uiViewStart = juce::jmax (0.0, (double) state.getProperty ("viewStart", 0.0));
    auto editTree = state.getChildWithName ("Edits");
    state.removeChild (editTree, nullptr);
    apvts.replaceState (state);
    {
        EditsPtr loaded;
        if (editTree.isValid())
        {
            auto ed = std::make_shared<Edits>();
            ed->madeLen = editTree.getProperty ("madeLen", 0.0);
            ed->markFrom = editTree.getProperty ("markFrom", -1.0);
            ed->markTo = editTree.getProperty ("markTo", -1.0);
            for (auto lane : editTree)
            {
                const int s = lane.getProperty ("slot", -1);
                if (s < 0 || s >= numSlots) continue;
                juce::MemoryBlock mb;
                if (! mb.fromBase64Encoding (lane.getProperty ("hits").toString())) continue;
                juce::MemoryInputStream mi (mb, false);
                auto& hits = ed->hits[(size_t) s];
                while (mi.getNumBytesRemaining() >= 22 && (int) hits.size() < maxLaneHits)
                {
                    EditHit h;
                    h.ppq = mi.readDouble(); h.gain = juce::jlimit (0.0f, 1.0f, mi.readFloat()); h.semisOff = mi.readFloat(); h.pan = mi.readFloat();
                    h.panFollows = mi.readByte() != 0; h.flags = (uint8_t) mi.readByte();
                    hits.push_back (h);
                }
                ed->edited[(size_t) s] = true;
            }
            loaded = ed;
        }
        undoStack.clear(); redoStack.clear();
        setEdits (loaded);
    }
    for (int s = 0; s < numSlots; ++s) { chosen[(size_t) s] = builtinSample (s, 0); sources[(size_t) s] = { 0, {} }; }
    for (auto v : sounds)
    {
        const int s = v.getProperty ("i", -1);
        if (s < 0 || s >= numSlots) continue;
        const juce::String path = v.getProperty ("path").toString();
        bool ok = false;
        if (path.isNotEmpty() && juce::File (path).existsAsFile()) ok = loadFile (s, juce::File (path));
        if (ok) continue;
        if (path.isNotEmpty()) { sources[(size_t) s] = { -1, path }; continue; }   // missing file: keep it in the session, play the default
        loadBuiltin (s, (int) v.getProperty ("builtin", 0));
    }
    publishSlots();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AutoRollAudioProcessor(); }
