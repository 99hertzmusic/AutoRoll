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
    bool keyPressed (const juce::KeyPress&) override;
    void flash (const juce::String& text, bool warn = false);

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
    enum Zone { none, lane, hit, ruler, markerStart, markerEnd, pillGrid, pillUndo, pillRedo, pillReset, pillRate };
    struct Hit { Zone zone = none; int slot = -1; double ppq = 0.0; int index = -1; };
    Hit hitTest (juce::Point<float>) const;
    void layout();                                   // geometry from the current plan
    double ppqAt (float x) const;
    float xAt (double ppq) const;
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
    juce::Rectangle<float> inner, headR, toolsR, rulerR, lanesR, gridR, undoR, redoR, resetR;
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
    juce::Point<float> boxA, boxB;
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
class LockSlider : public juce::Slider
{
public:
    std::function<bool()> isLocked;
    std::function<void()> onLockedClick;
    void mouseDown (const juce::MouseEvent& e) override { if (isLocked && isLocked()) { if (onLockedClick) onLockedClick(); return; } juce::Slider::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (isLocked && isLocked()) return; juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (isLocked && isLocked()) return; juce::Slider::mouseUp (e); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (isLocked && isLocked()) return; juce::Slider::mouseWheelMove (e, w); }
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
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;
    // a sound dragged out of DRUM FINDER's list ("adfile:<path>")
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("adfile:"); }
    void itemDropped (const SourceDetails& d) override { filesDropped ({ d.description.toString().fromFirstOccurrenceOf ("adfile:", false, false) }, 0, 0); }
    void refresh();
    juce::TextButton key, modeKey, prevKey { "<" }, nextKey { ">" }, similarKey { "SIMILAR" };   // modeKey: snare = VOICE, crash = 1/4 CRASHES, kick = ROLL length, fill = length
    LockSlider level;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAtt;
    const int slot;
private:
    AutoRollAudioProcessorEditor& ed;
};

class AutoRollAudioProcessorEditor final : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, public juce::TooltipClient,
                                           private juce::Timer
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
    void openFinder (int slot);
    void showBrowser (bool show);
    bool browserOpen() const { return browser.isVisible(); }
    void selectSlot (int s);
    void refreshAll();
    bool u() const { return proc.unlocked.load(); }
    AutoRollAudioProcessor& proc;

    static constexpr int W = 1180, H = 846, padX = 40;

private:
    void timerCallback() override;
    void renderBackground();
    void configureKnob (LockSlider& s, const char* id, std::function<bool()> locked, const juce::String& why);
    void pickStyle (int style);
    void updateKeys();

    std::unique_ptr<HardwareLookAndFeel> laf;
    juce::TextButton stylePrev { "<" }, styleNext { ">" }, licenceButton, finderButton { "DRUM FINDER" },
                     atBarKey { "DROP AT BAR" }, midiKey { "MIDI NOTE" }, barMinus { "-" }, barPlus { "+" },
                     stepsKey { "STEPS" }, smoothKey { "SMOOTH" }, auditionKey { "AUDITION" }, tripletKey { "TRIPLETS" },
                     feelKey { "FEEL" }, filterTypeKey { "FILTER" };
    std::array<juce::TextButton, 5> lengthKeys { juce::TextButton ("1"), juce::TextButton ("2"), juce::TextButton ("4"),
                                                 juce::TextButton ("8"), juce::TextButton ("16") };
    DragKey audioKey { "AUDIO" }, midiOutKey { "MIDI" };
    LockSlider startKnob, endKnob, curveKnob, velKnob, swingKnob, pitchKnob, filterKnob, spaceKnob, widthKnob, riserKnob, outputKnob;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> atts;
    juce::Rectangle<int> styleArea, barArea;
    Timeline timeline;
    juce::OwnedArray<SlotStrip> strips;
    StyleBrowser browser { *this };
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
