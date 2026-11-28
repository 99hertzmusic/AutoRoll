#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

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

// DRUM FINDER folders (the same folders + index as AutoDrums).
class FinderPanel : public juce::Component, private juce::ChangeListener, private juce::Timer
{
public:
    explicit FinderPanel (AutoRollAudioProcessor& p);
    ~FinderPanel() override;
    void show();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override { if (isVisible()) repaint(); }
    void refresh();
    juce::Rectangle<int> card() const;
    AutoRollAudioProcessor& proc;
    juce::TextButton addButton { "ADD FOLDER" }, spliceButton { "ADD SPLICE" }, diskButton { "SCAN MY DISK" },
                     rescanButton { "RESCAN" }, closeButton { "CLOSE" };
    juce::OwnedArray<juce::TextButton> removeButtons;
    juce::StringArray shown;
    std::unique_ptr<juce::FileChooser> chooser;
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
class SlotStrip : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    SlotStrip (AutoRollAudioProcessorEditor& e, int slot);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void refresh();
    juce::TextButton key, modeKey, prevKey { "<" }, nextKey { ">" }, similarKey { "SIMILAR" };
    LockSlider level;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAtt;
    const int slot;
private:
    AutoRollAudioProcessorEditor& ed;
};

class AutoRollAudioProcessorEditor final : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit AutoRollAudioProcessorEditor (AutoRollAudioProcessor&);
    ~AutoRollAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void openPro (const juce::String& reason) { proPanel.show (reason); }
    void selectSlot (int s);
    void refreshAll();
    bool u() const { return proc.unlocked.load(); }
    AutoRollAudioProcessor& proc;

    static constexpr int W = 1180, H = 846, padX = 40;

private:
    void timerCallback() override;
    void renderBackground();
    void configureKnob (LockSlider& s, const char* id, std::function<bool()> locked, const juce::String& why);
    void styleMenu();
    void updateKeys();

    std::unique_ptr<HardwareLookAndFeel> laf;
    juce::TextButton stylePrev { "<" }, styleNext { ">" }, licenceButton, finderButton { "DRUM FINDER" },
                     atBarKey { "DROP AT BAR" }, midiKey { "MIDI NOTE" }, barMinus { "-" }, barPlus { "+" },
                     stepsKey { "STEPS" }, smoothKey { "SMOOTH" }, auditionKey { "AUDITION" };
    std::array<juce::TextButton, 5> lengthKeys { juce::TextButton ("1"), juce::TextButton ("2"), juce::TextButton ("4"),
                                                 juce::TextButton ("8"), juce::TextButton ("16") };
    DragKey audioKey { "AUDIO" }, midiOutKey { "MIDI" };
    LockSlider startKnob, endKnob, curveKnob, velKnob, swingKnob, pitchKnob, filterKnob, spaceKnob, widthKnob, riserKnob, outputKnob;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> atts;
    juce::Rectangle<int> styleArea, barArea;
    Timeline timeline;
    juce::OwnedArray<SlotStrip> strips;
    ProPanel proPanel;
    FinderPanel finderPanel;
    juce::Image background;
    int seenLicence = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoRollAudioProcessorEditor)
};
