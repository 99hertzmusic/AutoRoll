#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Finder/FinderPanel.h"

class HardwareLookAndFeel;
class AutoRollAudioProcessorEditor;

// Upgrade panel (family component): what the upgrade adds, the 7-day trial, paste a key, or buy.
class ProPanel : public juce::Component
{
public:
    explicit ProPanel (AutoRollAudioProcessor& p);
    void show (const juce::String& reason);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void licenceChanged() { if (isVisible()) refresh(); }
    std::function<void()> onLicenceChanged;
private:
    void refresh();
    void licenceResult (const juce::String& error, const juce::String& okMessage);
    juce::Rectangle<int> card() const;
    AutoRollAudioProcessor& proc;
    juce::String reason, message;
    bool messageIsError = false, busy = false;
    juce::TextEditor emailBox, keyBox;
    juce::ToggleButton subscribe { "Send me tips and offers" };
    juce::TextButton trialButton { "START 7-DAY FREE TRIAL" }, unlockButton { "UNLOCK" },
                     buyButton { "UPGRADE" }, closeButton { "CLOSE" },
                     activateButton { "ACTIVATE THIS COMPUTER" }, moveButton { "MOVE TO ANOTHER COMPUTER" };
};

// DRUM FINDER (1.2): AutoDrums' full browser (Finder/FinderPanel) on a card over the main screen, with the five
// sound slots across the top: pick a slot, browse your folders by kind, click to hear, double-click (or LIVE) to use.
class FinderOverlay : public juce::Component, private juce::Timer
{
public:
    explicit FinderOverlay (AutoRollAudioProcessorEditor& e);
    void show (int slot);
    void setSlot (int slot);
    int slot() const { return current; }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    FinderPanel panel;
private:
    juce::Rectangle<int> card() const;
    void timerCallback() override { if (isVisible()) repaint (statusArea); }
    juce::Rectangle<int> statusArea;
    AutoRollAudioProcessorEditor& ed;
    std::array<juce::TextButton, 5> tabs;
    juce::TextButton closeButton { "CLOSE" };
    int current = 0;
};

// The roll on one screen, and (1.3) its NOTE EDITOR: one lane per sound (SNARE, CLAP, PERC, KICK, CRASH) on a
// bar / beat grid across the build, each hit's height = its level, the fill / gap, the pitch / filter curves, the
// START / END markers on the bar ruler, and the playhead (hits light up as they play). Like AutoChop's chop lane:
//   lane:    click an empty spot to add a hit (on the GRID), drag a hit to move it, drag up / down to change its
//            level (or hold ALT), double-click or DELETE to remove, drag a box to select several / a stretch
//   STEP:    with a stretch selected, the step pills re-fill it at 1/8, 1/16, 1/32, 1/16T... keeping the levels' shape
//   ruler:   drag the START / END markers (bars; SHIFT = beats, CMD = the grid), double-click to reset them,
//            click a bar to select that bar of the roll
//   header:  GRID, UNDO, REDO, RESET (back to the style). Editing is in the upgrade (Features.h): free just shows it.
class Timeline : public juce::Component
{
public:
    explicit Timeline (AutoRollAudioProcessorEditor& e);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float scale) override;
    bool keyPressed (const juce::KeyPress&) override;
    void flash (const juce::String& text, bool warn = false);
    // where the mouse is over the lanes, as play time from the roll start (-1 = not over them): the filter scopes follow it when stopped
    double hoverRel() const;
    void tick();                                          // the editor's timer: eased zoom + auto-scroll while dragging

    // 1.3.1 ZOOM (a view setting: kept in the processor + session, not a sound parameter)
    void setZoom (double zoom, double startQ, bool instant = true);   // zoom 1 = the whole roll; startQ = left edge
    void fit();                                                       // the crop, or the whole roll
    double zoomLevel() const { return zoomT; }
    double maxZoom() const;
    bool hitAt (juce::Point<float> p, int& slot, double& ppq);       // tests: what a click there would grab
    float xOf (double ppq);                                           // tests: where a hit is drawn
    float laneCentreY (int slot) { layout(); return laneR[(size_t) juce::jlimit (0, roll::numSlots - 1, slot)].getCentreY(); }
    bool inView (float x) { layout(); return x >= xAt (from) && x <= lanesR.getRight(); }
    static juce::String lengthText (double beats, double beatsPerBar);
    // 1.4: each lane's label (click = select that sound) with its M / S keys
    // 1.5: + the lane's padlock and dice (its RANDOM part), and the RISER lane (lane = AutoRollAudioProcessor::riserLane)
    juce::Rectangle<float> laneRect (int lane) const { return lane == AutoRollAudioProcessor::riserLane ? riserR : laneR[(size_t) juce::jlimit (0, roll::numSlots - 1, lane)]; }
    juce::Rectangle<float> lockRect (int lane) const { auto r = laneRect (lane); return { r.getX(), r.getCentreY() - 6.5f, 10.0f, 13.0f }; }
    juce::Rectangle<float> diceRect (int lane) const { auto r = laneRect (lane); return { r.getX() + 64.0f, r.getCentreY() - 6.0f, 12.0f, 12.0f }; }
    juce::Rectangle<float> muteRect (int slot) const { auto r = laneRect (slot); return { r.getX() + 80.0f, r.getCentreY() - 6.0f, 12.0f, 12.0f }; }
    juce::Rectangle<float> soloRect (int slot) const { return muteRect (slot).translated (14.0f, 0.0f); }
    static int lanePart (int lane);                    // the RANDOM part a lane's dice / padlock is
    void pulseLanes (unsigned laneMask);               // 1.5: what a RANDOM press changed glows and fades
    juce::Rectangle<float> barFillsPill() { layout(); return fillsR; }

    // selection (public for the snapshots / tests)
    std::vector<roll::HitKey> selected;
    double selFrom = -1.0, selTo = -1.0;   // a stretch (SET STEP), -1 = none
    unsigned selLanes = 0;                 // the lanes the stretch covers (bit per slot)
    void selectRange (unsigned lanes, double from, double to);
    void clearSelection() { selected.clear(); selFrom = selTo = -1.0; selLanes = 0; repaint(); }

    static constexpr int numRates = 8;
    static int rateDiv (int i) { static const int d[] = { 4, 8, 16, 32, 64, 12, 24, 48 }; return d[juce::jlimit (0, numRates - 1, i)]; }
    static juce::String rateName (int div);

private:
    enum Zone { none, lane, hit, ruler, markerStart, markerEnd, pillGrid, pillUndo, pillRedo, pillReset, pillRate, pillZoomIn, pillZoomOut, pillFit, laneLabel, laneMute, laneSolo,
                laneLock, laneDice, pillFills };
    struct Hit { Zone zone = none; int slot = -1; double ppq = 0.0; int index = -1; };
    Hit hitTest (juce::Point<float>) const;
    void layout();                                   // geometry from the current plan
    double ppqAt (float x) const;
    float xAt (double ppq) const;
    float dispX (double ppq) const;                  // a hit's x (the drop's hits sit on the drop, at END)
    void dragTo (juce::Point<float> pos, juce::ModifierKeys mods);
    void zoomAround (double factor, float x);
    void clampView();
    double fullSpan() const { return len + 0.5 * bpb; }
    static constexpr float tabW = 38.0f;             // the START / END tabs
    static constexpr float gutterW = 112.0f;         // lane padlock, name, dice, M / S
    void showBarFillsMenu();
    double snap (double ppq, double grid) const { return std::round (ppq / grid) * grid; }
    double gridQ() const;                            // the grid in quarter notes
    bool isSelected (int slot, double ppq) const;
    bool locked() const;
    void openPro();
    void deleteSelection();
    void message (const juce::String& t, bool warn = false) { flash (t, warn); }
    void showGridMenu();
    int laneAt (float y) const;

    AutoRollAudioProcessorEditor& ed;
    // geometry (from layout())
    juce::Rectangle<float> inner, headR, toolsR, rulerR, lanesR, gridR, undoR, redoR, resetR, fitR, zoomInR, zoomOutR, riserR, fillsR;
    double pulseAt = 0.0; unsigned pulseMask = 0;
    juce::String fillsText;
    std::array<juce::Rectangle<float>, numRates> rateR;
    std::array<juce::Rectangle<float>, roll::numSlots> laneR;
    double from = 0.0, to = 32.0, len = 32.0, bpb = 4.0;
    // gestures
    Hit hover, press;
    enum Drag { dragNone, dragPending, dragMove, dragLevel, dragBox, dragMarker };
    Drag drag = dragNone;
    bool gesturePushed = false;
    double pressPpq = 0.0, movedBy = 0.0;
    float lastY = 0.0f, levelShown = 0.0f;
    juce::Point<float> boxB, lastDragPos;
    juce::ModifierKeys lastDragMods;
    double boxAT = 0.0, pressTimeQ = 0.0;   // the box's first corner / where the press was, in time (survives scrolling)
    float boxAY = 0.0f;
    double zoom = 1.0, zoomT = 1.0, viewStart = 0.0, viewStartT = 0.0;   // shown / target (eased)
    juce::String flashText; bool flashWarn = false; double flashUntil = 0.0;
    std::vector<roll::EditHit> scratch;
};

// 1.1: every style on one screen, in columns by genre group (HOUSE / GARAGE / HARD + TECHNO / BIG BUILDS / BREAKS),
// each with its one-line note. Click the STYLE screen to open it, click a style to use it.
class StyleBrowser : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StyleBrowser (AutoRollAudioProcessorEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -2; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void (int style)> onPick;
    std::function<void()> onClose;
    juce::Rectangle<float> itemRect (int style) const;
    juce::Rectangle<float> closeRect() const { return { (float) getWidth() - 106.0f, 10.0f, 90.0f, 22.0f }; }
    int itemAt (juce::Point<float>) const;   // style, -1 close, -2 nothing
private:
    AutoRollAudioProcessorEditor& ed;
    int hover = -2;
};

// A dial that opens the upgrade panel instead of turning while it's locked.
// 1.5: OPTION-click it (or click the dice that shows while you hover it) for a random value within the style's real
// range for that control (onRandom; the upgrade).
class LockSlider : public juce::Slider
{
public:
    std::function<bool()> isLocked;
    std::function<void()> onLockedClick;
    std::function<void()> onRandom;
    std::function<bool()> randomLocked;   // the upgrade
    bool inverted = false;                 // turns the other way: right = lower value (CUTOFF: right = more filter, Sam 3 Dec)
    double valueToProportionOfLength (double v) override { const double p = juce::Slider::valueToProportionOfLength (v); return inverted ? 1.0 - p : p; }
    double proportionOfLengthToValue (double p) override { return juce::Slider::proportionOfLengthToValue (inverted ? 1.0 - p : p); }
    juce::Rectangle<float> diceRect() const { return { (float) getWidth() - 14.0f, 1.0f, 12.0f, 12.0f }; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        diceClick = false;
        if (onRandom && (e.mods.isAltDown() || diceRect().expanded (2.0f).contains (e.position)))
        {
            diceClick = true;
            if ((isLocked && isLocked()) || (randomLocked && randomLocked())) { if (onLockedClick) onLockedClick(); return; }
            onRandom();
            return;
        }
        if (isLocked && isLocked()) { if (onLockedClick) onLockedClick(); return; }
        juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (diceClick || (isLocked && isLocked())) return; juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (diceClick) { diceClick = false; return; } if (isLocked && isLocked()) return; juce::Slider::mouseUp (e); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (isLocked && isLocked()) return; juce::Slider::mouseWheelMove (e, w); }
    void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { juce::Slider::mouseExit (e); repaint(); }
    void paint (juce::Graphics& g) override;
    bool showDice = false;   // snapshots: draw the hover dice
private:
    bool diceClick = false;
};

// 1.5.1 FILTER SCOPE (Serum-style): the filter's curve, filled. With BUILD it moves: live while the roll plays,
// else it sweeps start -> drop on a slow loop so you SEE what it will do. A faint ghost = where it ends at the drop.
class FilterScope : public juce::Component
{
public:
    struct Info
    {
        int type = 0;                         // 0 off, 1 low-pass, 2 high-pass
        int stages = 2;                       // 2 = 24 dB/oct
        bool moves = false;                   // BUILD (or the RISE filter)
        std::function<float (double x)> hzAt; // x 0..1 across the roll (1 = the drop)
        double liveX = -1.0;                  // the playhead's x (-1: not playing)
        juce::Colour colour;
        juce::String title;
    };
    std::function<Info()> query;
    void paint (juce::Graphics&) override;
    bool animating() const;
};

// 1.5.1 ROLL SPEED: the real roll's speed across the build (from the plan), with each hit's level under it,
// so START / END / CURVE / STEPS / TRIPLETS / VELOCITY all show what they do.
class RateScope : public juce::Component
{
public:
    explicit RateScope (AutoRollAudioProcessorEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
private:
    AutoRollAudioProcessorEditor& ed;
};

// 1.5: a small key with an icon: the dice (RANDOM) or the padlock (LOCK). Same look as the RANDOM row and the lanes.
class IconKey : public juce::Button
{
public:
    enum Icon { diceIcon = 0, lockIcon, powerIcon, leftIcon, rightIcon };
    explicit IconKey (Icon i) : juce::Button ({}), icon (i) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
    bool on = false, lockedUpgrade = false;
private:
    Icon icon;
};

// 1.5 RANDOM row: one chip per part (ROLL, BAR FILLS, END FILL, CLAP, PERC, KICK, CRASH, RISER, RISE, SWING, SOUNDS),
// all the same: the padlock (LOCK: RANDOM and NEW ROLL leave that part alone), its name and the dice (a new roll of
// that part; SHIFT = a gentler variation). The lanes in the note editor carry the same padlock + dice for their part.
class RandomBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    RandomBar (AutoRollAudioProcessorEditor& e, std::vector<int> partsShown) : ed (e), parts (std::move (partsShown)) {}   // 1.5.1: small chips on a section header
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    juce::Rectangle<float> chipRect (int part) const;
    juce::Rectangle<float> lockRect (int part) const { auto c = chipRect (part); return { c.getX() + 5.0f, c.getCentreY() - 7.0f, 11.0f, 14.0f }; }
    juce::Rectangle<float> diceRect (int part) const { auto c = chipRect (part); return { c.getRight() - 18.0f, c.getCentreY() - 6.5f, 13.0f, 13.0f }; }
    void pulse (int part);           // the chip glows and fades after a press
    bool animating() const;
    int preferredWidth() const { return (int) parts.size() * 100 - 6; }
private:
    AutoRollAudioProcessorEditor& ed;
    std::vector<int> parts;
    int hover = -1;
    std::array<double, roll::rnd::numParts> pulseAt {};
};

// 1.5.1 HISTORY: a small picture of each of your last rolls (oldest left). Click one = back to it (CMD+Z undoes the jump).
class HistoryStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit HistoryStrip (AutoRollAudioProcessorEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    juce::Rectangle<float> cellRect (int i) const;
private:
    AutoRollAudioProcessorEditor& ed;
    int hover = -1;
};

// 1.5 PRESETS: every preset on one screen, in columns by genre group + SAM'S REFERENCES, each with its line.
class PresetBrowser : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PresetBrowser (AutoRollAudioProcessorEditor& e);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshMine();                                   // 1.5.1 MY PRESETS: re-read the folder
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -2; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void (int preset)> onPick;
    std::function<void()> onClose;
    juce::Rectangle<float> itemRect (int preset) const;
    juce::Rectangle<float> closeRect() const { return { (float) getWidth() - 106.0f, 10.0f, 90.0f, 22.0f }; }
    int itemAt (juce::Point<float>) const;
    // 1.5.1 MY PRESETS, under the middle columns: name box + SAVE, then your presets (each with a ×)
    juce::Rectangle<float> mineArea() const;
    juce::Rectangle<float> mineRect (int k) const;        // k = slot on this page
    juce::Rectangle<float> mineDelRect (int k) const { auto r = mineRect (k); return r.removeFromRight (28.0f).reduced (3.0f, 5.0f); }
    juce::Rectangle<float> pageRect (int dir) const;      // -1 = earlier page, +1 = next
private:
    AutoRollAudioProcessorEditor& ed;
    int hover = -2;
    juce::TextEditor nameBox;
    juce::TextButton saveKey { "SAVE" };
    juce::Array<juce::File> mine;
    int page = 0;
    static constexpr int perPage = 12;
    int pages() const { return juce::jmax (1, (mine.size() + perPage - 1) / perPage); }
    void saveMine();
};

// A key you can click (saves to ~/Music/99Hertz/AutoRoll and shows it) or drag straight into the DAW.
class DragKey : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    std::function<juce::File()> makeFile;
    std::function<bool()> allowed;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override { juce::TextButton::mouseUp (e); dragged = false; }
private:
    bool dragged = false;
};

// One sound slot: on/off (or mode) key, the sound's name, PREV / NEXT / SIMILAR and its level.
class SlotStrip : public juce::Component, public juce::FileDragAndDropTarget, public juce::DragAndDropTarget
{
public:
    SlotStrip (AutoRollAudioProcessorEditor& e, int slot);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hot = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hot = false; repaint(); }
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;
    // a sound dragged out of DRUM FINDER's list ("adfile:<path>")
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("adfile:"); }
    void itemDropped (const SourceDetails& d) override { filesDropped ({ d.description.toString().fromFirstOccurrenceOf ("adfile:", false, false) }, 0, 0); }
    void refresh();
    juce::TextButton key, modeKey, prevKey { "<" }, nextKey { ">" }, similarKey { "SIMILAR" }, muteKey { "M" }, soloKey { "S" };   // 1.4: M / S
    IconKey soundDice { IconKey::diceIcon }, soundLock { IconKey::lockIcon };
    IconKey powerKey { IconKey::powerIcon };   // 1.5.1: ON / OFF, its own button (the rest of the box = pick this sound)
    int lastKick = 3, lastFill = 1;            // what POWER brings back (kickRollEnd, fillFlam)   // 1.5: this slot's sound RANDOM (SHIFT = SIMILAR) + its lock   // modeKey: snare = VOICE, crash = 1/4 CRASHES, kick = ROLL length, fill = length
    LockSlider level;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAtt;
    const int slot;
    juce::Rectangle<float> screenRect() const { return { 6.0f, 46.0f, (float) getWidth() - 12.0f, 56.0f }; }
    juce::Rectangle<int> nameR;
private:
    AutoRollAudioProcessorEditor& ed;
    bool hot = false;
};

// 1.4 PER-SOUND controls for one slot (the editor shows the selected slot's set in the SOUND strip):
// FILTER type (OFF / LP / HP) + BUILD, CUTOFF, PAN, SPACE, TUNE + BUILD, DRIVE. Upgrade (Features.h soundFx).
struct SoundControls
{
    juce::TextButton filterKey, filterBuildKey { "BUILD" }, tuneBuildKey { "BUILD" };
    LockSlider cutoff, pan, space, tune, drive;
    LockSlider level;   // 1.5.1: the sound's level lives here now (declared before atts: they are destroyed first)
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> atts;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> batts;
    LockSlider* knobs[5] { &cutoff, &pan, &space, &tune, &drive };
};

class AutoRollAudioProcessorEditor final : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, public juce::TooltipClient,
                                           private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit AutoRollAudioProcessorEditor (AutoRollAudioProcessor&);
    ~AutoRollAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    juce::String getTooltip() override;   // the painted STYLE / DROP BAR screens
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void openPro (const juce::String& reason) { proPanel.show (reason); }
    // 1.5
    void doRandom (int part, bool gentle);
    void doNewRoll (bool gentle);
    void togglePartLock (int part);
    void pickPreset (int preset);
    void showPresets (bool show);
    bool presetsOpen() const { return presetBrowser.isVisible(); }
    RandomBar& randomRow() { return rollChips; }
    void pulsePart (int part) { for (auto* b : { &rollChips, &riseChips, &soundChips }) b->pulse (part); }
    void jumpHistory (int i);
    void showKnobDice (bool on) { for (auto* k : { &pitchKnob, &filterKnob }) { k->showDice = on; k->repaint(); } }   // snapshots
    void flash (const juce::String& t, bool warn = false) { timeline.flash (t, warn); }
    void openFinder (int slot);
    void showBrowser (bool show);
    bool browserOpen() const { return browser.isVisible(); }
    void selectSlot (int s);
    void refreshAll();
    bool u() const { return proc.unlocked.load(); }
    AutoRollAudioProcessor& proc;

    static constexpr int W = 1180, H = 890, padX = 40;   // 1.5: +44 for the RANDOM row (1.5.1: now the HISTORY strip)

private:
    void timerCallback() override;
    // 1.5.1 AUTO TURN-DOWN (Sam, 3 Dec): changing STYLE or switching on KICK / CLAP / CRASH / PERC (or their length)
    // lowers OUTPUT just enough to stay under -1 dBFS, like NEW ROLL and presets do. Only down, 0.3 s after the last click.
    void parameterChanged (const juce::String& id, float) override;
    static constexpr const char* guardIds[] = { "style", "kick", "clap", "crash", "fill", "kickRollBars", "crashBuild", "fillLength" };
    std::atomic<double> guardDue { 0.0 };
    void renderBackground();
    void configureKnob (LockSlider& s, const char* id, std::function<bool()> locked, const juce::String& why);
public:
    void wireKnobRandom (LockSlider& s, const juce::String& paramId);   // 1.5: OPTION-click / hover dice
private:
    void pickStyle (int style);
    void updateKeys();

    std::unique_ptr<HardwareLookAndFeel> laf;
    juce::TextButton stylePrev { "<" }, styleNext { ">" }, licenceButton, finderButton { "DRUM FINDER" },
                     atBarKey { "DROP AT BAR" }, midiKey { "MIDI NOTE" }, barMinus { "-" }, barPlus { "+" },
                     stepsKey { "STEPS" }, smoothKey { "SMOOTH" }, auditionKey { "AUDITION" }, tripletKey { "TRIPLETS" },
                     feelKey { "FEEL" }, filterTypeKey { "FILTER" }, presetsKey { "PRESETS" }, newRollKey { "NEW ROLL" };
    std::array<juce::TextButton, 5> lengthKeys { juce::TextButton ("1"), juce::TextButton ("2"), juce::TextButton ("4"),
                                                 juce::TextButton ("8"), juce::TextButton ("16") };
    DragKey audioKey { "AUDIO" }, midiOutKey { "MIDI" };
    LockSlider startKnob, endKnob, curveKnob, velKnob, swingKnob, pitchKnob, filterKnob, spaceKnob, widthKnob, riserKnob, outputKnob;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> atts;
    juce::Rectangle<int> styleArea, barArea;
    Timeline timeline;
    juce::OwnedArray<SlotStrip> strips;
    std::array<std::unique_ptr<SoundControls>, roll::numSlots> sound;   // 1.4
    void buildSoundControls();
    void showSoundControls();
    juce::Rectangle<int> soundArea;
    StyleBrowser browser { *this };
    PresetBrowser presetBrowser { *this };
    RandomBar rollChips { *this, { roll::rnd::pBarFills, roll::rnd::pEndFill, roll::rnd::pSwing } },
              riseChips { *this, { roll::rnd::pRise } }, soundChips { *this, { roll::rnd::pSounds } };   // 1.5.1: on the section headers
    HistoryStrip historyStrip { *this };
    FilterScope soundScope, riseScope;   // 1.5.1
    RateScope rateScope { *this };
    IconKey inspPrev { IconKey::leftIcon }, inspNext { IconKey::rightIcon };   // 1.5.1: big arrows: the previous / next sample
    juce::TextButton inspSimilar { "SIMILAR" };   // 1.5.1: for the selected sound
    ProPanel proPanel;
    FinderOverlay finderOverlay;
public:
    FinderOverlay& finder() { return finderOverlay; }   // tests / snapshots
    Timeline& notes() { return timeline; }
private:
    juce::Image background;
    int seenLicence = -1;
    juce::TooltipWindow tooltips { this, 700 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoRollAudioProcessorEditor)
};
