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

// The roll on one screen: hits (height = level), the fill, the gap, crash + kick on the drop, pitch / filter curves,
// and the playhead.
class Timeline : public juce::Component
{
public:
    explicit Timeline (AutoRollAudioProcessorEditor& e) : ed (e) {}
    void paint (juce::Graphics&) override;
private:
    AutoRollAudioProcessorEditor& ed;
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
private:
    juce::Image background;
    int seenLicence = -1;
    juce::TooltipWindow tooltips { this, 700 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoRollAudioProcessorEditor)
};
