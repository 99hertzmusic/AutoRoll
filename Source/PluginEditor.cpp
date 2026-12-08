// AutoRoll 1.0 – UI (99Hertz family look: brushed panel, knurled dials, lit keys, LED screens)
#include "PluginEditor.h"
#include "UI/Look.h"

using namespace roll;

#if JUCE_WINDOWS
// The two user32 calls DragKey needs, declared here rather than pulling <windows.h> into this file
// (same signatures as winuser.h, so they're compatible if it ever gets included too).
struct HWND__;
extern "C" __declspec(dllimport) HWND__* __stdcall GetAncestor (HWND__* hwnd, unsigned int gaFlags);
extern "C" __declspec(dllimport) HWND__* __stdcall SetFocus (HWND__* hwnd);
#endif

// ── ProPanel ─────────────────────────────────────────────────────────────────
static void styleBox (juce::TextEditor& t, const juce::String& placeholder)
{
    t.setColour (juce::TextEditor::backgroundColourId, Pal::screen);
    t.setColour (juce::TextEditor::textColourId, Pal::accent);
    t.setColour (juce::TextEditor::outlineColourId, Pal::lampOff);
    t.setColour (juce::TextEditor::focusedOutlineColourId, Pal::accent);
    t.setColour (juce::CaretComponent::caretColourId, Pal::accent);
    t.setFont (Fonts::led (15.0f, 0.02f));
    t.setTextToShowWhenEmpty (placeholder, Pal::silkLo);
    t.setIndents (10, 10);
    t.setSelectAllWhenFocused (true);
}

ProPanel::ProPanel (AutoRollAudioProcessor& p) : proc (p)
{
    styleBox (emailBox, "you@email.com");
    styleBox (keyBox, "99HZ-...");
    subscribe.setColour (juce::ToggleButton::textColourId, Pal::silkMid);
    subscribe.setColour (juce::ToggleButton::tickColourId, Pal::accent);
    subscribe.setColour (juce::ToggleButton::tickDisabledColourId, Pal::silkLo);
    for (auto* c : std::initializer_list<juce::Component*> { &emailBox, &keyBox, &subscribe, &trialButton, &unlockButton, &buyButton, &closeButton,
                                                             &activateButton, &moveButton })
        addAndMakeVisible (c);
    activateButton.getProperties().set ("lit", true);
    buyButton.getProperties().set ("lit", true);
    trialButton.getProperties().set ("lit", true);

    closeButton.onClick = [this] { setVisible (false); };
    buyButton.onClick = []
    {
        juce::URL ("https://99hertz.com/autoroll?utm_source=plugin&utm_medium=autoroll&utm_campaign=upgrade").launchInDefaultBrowser();
    };
    unlockButton.onClick = [this]
    {
        busy = true; message = "ACTIVATING..."; messageIsError = false; refresh();
        juce::Component::SafePointer<ProPanel> safe (this);
        proc.licence.unlock (keyBox.getText(), [safe] (hz::LicenceInfo info, juce::String error)
        {
            if (safe == nullptr) return;
            if (error.isEmpty() && info.unlocked()) safe->keyBox.clear();
            safe->licenceResult (error, info.kind == hz::LicenceInfo::pro ? "UNLOCKED. THANK YOU!" : "TRIAL UNLOCKED");
        });
    };
    activateButton.onClick = [this]
    {
        busy = true; message = "ACTIVATING..."; messageIsError = false; refresh();
        juce::Component::SafePointer<ProPanel> safe (this);
        proc.licence.activate ([safe] (hz::LicenceInfo, juce::String error)
        {
            if (safe != nullptr) safe->licenceResult (error, "ACTIVATED. THANK YOU!");
        });
    };
    moveButton.onClick = [this]
    {
        busy = true; message = "MOVING..."; messageIsError = false; refresh();
        juce::Component::SafePointer<ProPanel> safe (this);
        proc.licence.deactivate ([safe] (hz::LicenceInfo, juce::String error)
        {
            if (safe != nullptr) safe->licenceResult (error, "DONE. PASTE YOUR KEY ON THE OTHER COMPUTER");
        });
    };
    trialButton.onClick = [this]
    {
        const auto email = emailBox.getText().trim();
        if (! email.containsChar ('@') || ! email.fromFirstOccurrenceOf ("@", false, false).containsChar ('.'))
        {
            message = "ENTER YOUR EMAIL TO START THE TRIAL"; messageIsError = true; refresh(); return;
        }
        busy = true; message = "STARTING YOUR TRIAL..."; messageIsError = false; refresh();
        juce::Component::SafePointer<ProPanel> safe (this);
        proc.licence.requestTrial (email, subscribe.getToggleState(), [safe] (hz::LicenceInfo info, juce::String error)
        {
            if (safe == nullptr) return;
            safe->busy = false;
            if (info.unlocked())
            {
                safe->proc.setLicenceInfo (info);
                safe->message = "EVERYTHING UNLOCKED FOR 7 DAYS. YOUR KEY IS ON ITS WAY BY EMAIL.";
                safe->messageIsError = false;
                if (safe->onLicenceChanged) safe->onLicenceChanged();
            }
            else { safe->message = error.toUpperCase(); safe->messageIsError = true; }
            safe->refresh();
        });
    };
}

void ProPanel::licenceResult (const juce::String& error, const juce::String& okMessage)
{
    busy = false;
    proc.setLicenceInfo (proc.licence.check());
    message = error.isNotEmpty() ? error.toUpperCase() : okMessage;
    messageIsError = error.isNotEmpty();
    if (onLicenceChanged) onLicenceChanged();
    refresh();
}

void ProPanel::show (const juce::String& why)
{
    reason = why; message = {}; messageIsError = false;
    refresh();
    setVisible (true);
    toFront (true);
}

juce::Rectangle<int> ProPanel::card() const { return getLocalBounds().withSizeKeepingCentre (620, 478); }

void ProPanel::refresh()
{
    const auto k = proc.licenceInfo.kind;
    const bool canTrial = k == hz::LicenceInfo::none || k == hz::LicenceInfo::invalid;
    const bool isPro = k == hz::LicenceInfo::pro;
    const bool needsAct = k == hz::LicenceInfo::needsActivation;
    emailBox.setVisible (canTrial); subscribe.setVisible (canTrial); trialButton.setVisible (canTrial);
    keyBox.setVisible (! isPro && ! needsAct); unlockButton.setVisible (! isPro && ! needsAct); buyButton.setVisible (! isPro && ! needsAct);
    activateButton.setVisible (needsAct); moveButton.setVisible (isPro);
    for (auto* b : { &trialButton, &unlockButton, &activateButton, &moveButton }) b->setEnabled (! busy);
    getProperties().set ("hzMessage", message);
    trialButton.setButtonText (busy ? "STARTING..." : "START 7-DAY FREE TRIAL");
    resized();
    repaint();
}

void ProPanel::resized()
{
    const auto c = card();
    const int x = c.getX() + 36, w = c.getWidth() - 72;
    emailBox.setBounds (x, c.getY() + 244, w - 232, 38);
    trialButton.setBounds (x + w - 220, c.getY() + 240, 220, 46);
    subscribe.setBounds (x - 4, c.getY() + 286, 260, 24);
    keyBox.setBounds (x, c.getY() + 342, w - 232, 38);
    unlockButton.setBounds (x + w - 220, c.getY() + 338, 220, 46);
    buyButton.setBounds (x, c.getBottom() - 62, 220, 46);
    closeButton.setBounds (x + w - 120, c.getBottom() - 62, 120, 46);
    activateButton.setBounds (x, c.getY() + 240, 280, 46);
    moveButton.setBounds (x, c.getBottom() - 62, 270, 46);
}

void ProPanel::mouseDown (const juce::MouseEvent& e)
{
    if (! card().contains (e.getPosition())) setVisible (false);
}

static void paintCard (juce::Graphics& g, juce::Rectangle<float> c)
{
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (c.translated (0, 8.0f).expanded (4.0f), 12.0f);
    g.setGradientFill (juce::ColourGradient (Pal::panelTop.brighter (0.04f), 0, c.getY(), Pal::panelBot, 0, c.getBottom(), false));
    g.fillRoundedRectangle (c, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawRoundedRectangle (c.reduced (0.5f), 10.0f, 1.0f);
}

void ProPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));
    const auto c = card().toFloat();
    paintCard (g, c);

    const float x = c.getX() + 36.0f, w = c.getWidth() - 72.0f;
    g.setFont (Fonts::silkSemi (12.0f, 0.34f));
    g.setColour (juce::Colour (0xffa9adb3));
    g.drawText ("99HERTZ", juce::Rectangle<float> (x, c.getY() + 24.0f, w, 14.0f), juce::Justification::centredLeft);
    const auto titleFont = Fonts::silkBold (28.0f, 0.06f);
    g.setFont (titleFont);
    g.setColour (Pal::silk);
    g.drawText ("AUTOROLL", juce::Rectangle<float> (x, c.getY() + 38.0f, w, 34.0f), juce::Justification::centredLeft);
    if (! proc.licenceInfo.isProKey())
    {
        g.setColour (Pal::accent);
        g.drawText ("UPGRADE", juce::Rectangle<float> (x + textWidth (titleFont, "AUTOROLL") + 9.0f, c.getY() + 38.0f, 160.0f, 34.0f), juce::Justification::centredLeft);
    }

    const auto k = proc.licenceInfo.kind;
    juce::String sub = reason;
    if (k == hz::LicenceInfo::trial)             sub = "TRIAL: " + proc.licenceInfo.daysLeftText();
    else if (k == hz::LicenceInfo::trialExpired) sub = "YOUR FREE TRIAL HAS ENDED";
    else if (proc.licenceInfo.isProKey())        sub = proc.licenceInfo.licensedText();
    else if (sub.isEmpty())                      sub = "TRY EVERYTHING FREE FOR 7 DAYS";
    g.setFont (Fonts::led (14.0f, 0.08f));
    glowText (g, sub, { x, c.getY() + 78.0f, w, 18.0f }, juce::Justification::centredLeft, k == hz::LicenceInfo::trialExpired ? Pal::warn : Pal::accent);

    g.setFont (Fonts::silkMed (16.0f, 0.03f));
    for (int i = 0; i < ar::numUpgradeLines; ++i)
    {
        const float y = c.getY() + 106.0f + i * 22.0f;
        g.setColour (Pal::accent);
        g.fillEllipse (x + 1.0f, y + 7.0f, 6.0f, 6.0f);
        g.setColour (Pal::silk);
        g.drawText (ar::upgradeLines[i], juce::Rectangle<float> (x + 16.0f, y, w - 16.0f, 20.0f), juce::Justification::centredLeft);
    }

    g.setFont (Fonts::silkSemi (12.5f, 0.16f));
    g.setColour (Pal::silkMid);
    if (k == hz::LicenceInfo::none || k == hz::LicenceInfo::invalid)
        g.drawText ("NO CARD NEEDED. AFTER 7 DAYS IT GOES BACK TO FREE.", juce::Rectangle<float> (x, c.getY() + 222.0f, w, 14.0f), juce::Justification::centredLeft);
    if (k == hz::LicenceInfo::needsActivation)
        g.drawText ("YOUR KEY IS SAVED. ONE CLICK TO ACTIVATE THIS COMPUTER.", juce::Rectangle<float> (x, c.getY() + 222.0f, w, 14.0f), juce::Justification::centredLeft);
    if (! proc.licenceInfo.isProKey())
        g.drawText ("ALREADY UPGRADED? PASTE YOUR KEY", juce::Rectangle<float> (x, c.getY() + 324.0f, w, 14.0f), juce::Justification::centredLeft);

    if (message.isNotEmpty())
    {
        const bool longMsg = message.length() > 70;
        g.setFont (Fonts::led (longMsg ? 11.5f : 13.0f, 0.04f));
        g.setColour (messageIsError ? Pal::warn : Pal::accent);
        g.drawFittedText (message, juce::Rectangle<int> ((int) x, (int) c.getBottom() - (longMsg ? 93 : 86), (int) w, longMsg ? 30 : 18),
                          juce::Justification::centredLeft, longMsg ? 2 : 1);
    }
}

// ── DRUM FINDER ──────────────────────────────────────────────────────────────
FinderOverlay::FinderOverlay (AutoRollAudioProcessorEditor& e) : panel (e.proc), ed (e)
{
    panel.showTitle = false;   // the card has the title; its status line is drawn by the card
    addAndMakeVisible (panel);
    startTimerHz (4);
    for (int i = 0; i < numSlots; ++i)
    {
        auto& t = tabs[(size_t) i];
        t.setButtonText (slotNames[i]);
        t.setTooltip (juce::String ("Browse sounds for the ") + juce::String (slotNames[i]).toLowerCase() + " slot");
        t.onClick = [this, i] { setSlot (i); ed.selectSlot (i); };
        addAndMakeVisible (t);
    }
    closeButton.onClick = [this] { setVisible (false); ed.refreshAll(); };
    addAndMakeVisible (closeButton);
    panel.onLocked = [this] (const juce::String& why) { ed.openPro (why); };
    panel.onSampleLoaded = [this] { ed.refreshAll(); };
}

void FinderOverlay::show (int s)
{
    ed.proc.library->start();   // DRUM FINDER reads your folders only once you open it
    setSlot (s);
    setVisible (true);
    toFront (true);
    panel.refresh();
}

void FinderOverlay::setSlot (int s)
{
    current = juce::jlimit (0, numSlots - 1, s);
    for (int i = 0; i < numSlots; ++i) tabs[(size_t) i].setToggleState (i == current, juce::dontSendNotification);
    panel.setLane (current);
    repaint();
}

juce::Rectangle<int> FinderOverlay::card() const { return getLocalBounds().reduced (40, 30); }

void FinderOverlay::resized()
{
    auto c = card().reduced (28, 22);
    auto top = c.removeFromTop (44);
    closeButton.setBounds (top.removeFromRight (100));
    top.removeFromRight (16);
    top.removeFromLeft (230);   // the title
    const int tw = juce::jmin (120, (top.getWidth() - 4 * 8) / numSlots);
    for (int i = 0; i < numSlots; ++i) { tabs[(size_t) i].setBounds (top.removeFromLeft (tw)); top.removeFromLeft (8); }
    statusArea = c.removeFromTop (26).withTrimmedTop (6);
    c.removeFromTop (6);
    panel.setBounds (c);
}

void FinderOverlay::mouseDown (const juce::MouseEvent& e) { if (! card().contains (e.getPosition())) { setVisible (false); ed.refreshAll(); } }

void FinderOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));
    const auto c = card().toFloat();
    paintCard (g, c);
    const auto t = card().reduced (28, 22).toFloat();
    g.setFont (Fonts::silkSemi (12.0f, 0.34f));
    g.setColour (juce::Colour (0xffa9adb3));
    g.drawText ("99HERTZ", t.withHeight (14.0f), juce::Justification::centredLeft);
    g.setFont (Fonts::silkBold (26.0f, 0.06f));
    g.setColour (Pal::silk);
    g.drawText ("DRUM FINDER", t.withTrimmedTop (14.0f).withHeight (30.0f), juce::Justification::centredLeft);
    g.setFont (Fonts::silkMed (12.0f, 0.04f));
    g.setColour (Pal::silkLo);
    g.drawText ("FOR THE", juce::Rectangle<float> (t.getX() + 172.0f, t.getY() + 22.0f, 56.0f, 14.0f), juce::Justification::centredLeft);
    g.drawText ("Click a sound to hear it. Double-click (or LIVE on) puts it in the " + juce::String (slotNames[current]).toLowerCase() + " slot. Drag one onto any slot.",
                statusArea.toFloat(), juce::Justification::centredLeft);
    g.setFont (Fonts::led (12.0f, 0.06f));
    glowText (g, panel.statusText(), statusArea.toFloat(), juce::Justification::centredRight, Pal::accent);
}

// ── Drag keys ────────────────────────────────────────────────────────────────
void DragKey::mouseDrag (const juce::MouseEvent& e)
{
    juce::TextButton::mouseDrag (e);
    if (dragged || e.getDistanceFromDragStart() < 7 || makeFile == nullptr) return;
    if (allowed && ! allowed()) return;
    dragged = true;
    const auto f = makeFile();   // renders synchronously: the button may have been let go meanwhile
    if (! f.existsAsFile() || ! juce::ModifierKeys::getCurrentModifiersRealtime().isLeftButtonDown()) return;
   #if JUCE_WINDOWS
    // 1.5.2: Ableton (Windows) can crash if the plugin window holds focus as the OLE drag starts
    // (forum.juce.com/t/65028): hand focus back to the host's top window first.
    if (auto* peer = getPeer())
        if (auto* h = static_cast<HWND__*> (peer->getNativeHandle()))
            ::SetFocus (::GetAncestor (h, 3 /* GA_ROOTOWNER */));
   #endif
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

// ── Timeline + NOTE EDITOR (1.3) ─────────────────────────────────────────────
namespace
{
// top to bottom: cymbal on top, kick at the bottom (like a drum map)
const int laneOrder[] = { crash, snare, clap, fill, kick };
const char* const laneNames[] = { "SNARE", "CLAP", "CRASH", "KICK", "PERC" };   // by slot
juce::Colour slotColour (int slot, int rollSlot)
{
    if (slot == rollSlot) return Pal::accent;
    switch (slot)
    {
        case clap:  return LaneCol::forLane (1);
        case crash: return LaneCol::forLane (5);
        case kick:  return LaneCol::forLane (0);
        case fill:  return LaneCol::forLane (13);
        default:    return LaneCol::forLane (2);
    }
}
void pill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, bool hot, bool enabled = true, bool lit = false)
{
    const auto c = Pal::accent.withAlpha (enabled ? 1.0f : 0.35f);
    g.setColour (c.withAlpha (lit ? 0.32f : hot ? 0.25f : 0.1f));
    g.fillRoundedRectangle (r, r.getHeight() / 2);
    g.setColour (c.withAlpha (enabled ? 0.75f : 0.3f));
    g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() / 2, 1.0f);
    g.setFont (Fonts::led (11.0f, 0.06f));
    g.setColour (c);
    g.drawText (t, r, juce::Justification::centred, false);
}
float levelOf (float gain) { return juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (gain, -30.0f) / 30.0f); }
}

juce::String Timeline::lengthText (double beats, double bpb)
{
    // "5 bars", "1 bar", "4 bars 2 beats", "3 beats"
    const int totalBeats = (int) std::lround (beats);
    const int bars = (int) std::floor ((totalBeats + 1.0e-6) / bpb), rest = totalBeats - (int) std::lround (bars * bpb);
    juce::String t;
    if (bars > 0) t << bars << (bars == 1 ? " bar" : " bars");
    if (rest > 0) t << (t.isEmpty() ? "" : " ") << rest << (rest == 1 ? " beat" : " beats");
    return t.isEmpty() ? juce::String ("0 beats") : t;
}

juce::String Timeline::rateName (int div)
{
    switch (div)
    {
        case 2: return "1/2"; case 4: return "1/4"; case 8: return "1/8"; case 16: return "1/16"; case 32: return "1/32"; case 64: return "1/64";
        case 12: return "1/8T"; case 24: return "1/16T"; case 48: return "1/32T"; default: return "1/" + juce::String (div);
    }
}

Timeline::Timeline (AutoRollAudioProcessorEditor& e) : ed (e)
{
    setWantsKeyboardFocus (true);
    zoom = zoomT = juce::jmax (1.0, ed.proc.uiZoom);            // the zoom you left it at
    viewStart = viewStartT = juce::jmax (0.0, ed.proc.uiViewStart);
}

bool Timeline::locked() const { return ! ed.proc.canEdit(); }
void Timeline::openPro() { ed.openPro ("EDITING THE NOTES IS IN THE UPGRADE"); }
double Timeline::gridQ() const { return 4.0 / juce::jmax (1, ed.proc.uiGrid); }

void Timeline::flash (const juce::String& t, bool warn)
{
    flashText = t; flashWarn = warn;
    flashUntil = juce::Time::getMillisecondCounterHiRes() + 2800.0;
    repaint();
}

void Timeline::layout()
{
    const auto& plan = ed.proc.uiPlan();
    len = plan.len; bpb = plan.s.beatsPerBar;
    // 1.3.1 ZOOM: the view is a window onto the whole roll (+ half a bar after the drop)
    const double full = fullSpan();
    zoom = juce::jlimit (1.0, maxZoom(), zoom);
    const double span = full / zoom;
    viewStart = juce::jlimit (0.0, juce::jmax (0.0, full - span), viewStart);
    from = viewStart; to = from + span;
    inner = getLocalBounds().toFloat().reduced (16.0f, 10.0f);
    headR = inner.withHeight (16.0f);
    toolsR = inner.withTrimmedTop (19.0f).withHeight (14.0f);
    rulerR = inner.withTrimmedTop (36.0f).withHeight (13.0f).withTrimmedLeft (gutterW);
    lanesR = inner.withTrimmedTop (51.0f);
    resetR = { headR.getRight() - 56.0f, headR.getY(), 56.0f, 16.0f };
    redoR = resetR.translated (-52.0f, 0.0f).withWidth (48.0f);
    undoR = redoR.translated (-52.0f, 0.0f);
    gridR = { undoR.getX() - 86.0f, headR.getY(), 82.0f, 16.0f };
    fitR = { gridR.getX() - 46.0f, headR.getY(), 40.0f, 16.0f };
    zoomInR = { fitR.getX() - 28.0f, headR.getY(), 24.0f, 16.0f };
    zoomOutR = { zoomInR.getX() - 28.0f, headR.getY(), 24.0f, 16.0f };
    // 1.5: the RISER lane, thin, under the others (its level + filter curve)
    riserR = { lanesR.getX(), lanesR.getBottom() - 24.0f, lanesR.getWidth(), 24.0f };
    // the roll lane is twice as tall as the others
    const int rollSlot = rollVoice (plan.s);
    float unit = (lanesR.getHeight() - 25.0f) / (float) (numSlots + 1), y = lanesR.getY();
    for (int s : laneOrder)
    {
        const float h = unit * (s == rollSlot ? 2.0f : 1.0f);
        laneR[(size_t) s] = { lanesR.getX(), y, lanesR.getWidth(), h };
        y += h;
    }
    if (selFrom < selTo)
    {
        float x = toolsR.getX() + 150.0f;
        for (int i = 0; i < numRates; ++i) { rateR[(size_t) i] = { x, toolsR.getY(), 46.0f, 14.0f }; x += 50.0f; }
    }
    else for (auto& r : rateR) r = {};
    // 1.5 BAR FILLS pill (tools row, left) when no stretch is selected
    if (selFrom < selTo) fillsR = {};
    else
    {
        static const char* const ev[] = { "OFF", "EVERY 4", "EVERY 2", "EVERY BAR" };
        static const char* const ln[] = { "1/2 BEAT", "1 BEAT", "2 BEATS" };
        static const char* const rt[] = { "1/16", "1/16T", "1/32", "1/8T", "FLAMS", "PICKUP" };
        const auto& s = plan.s;
        fillsText = juce::String ("BAR FILLS ") + ev[juce::jlimit (0, 3, s.barFills)];
        if (s.barFills > 0) fillsText << "  " << ln[juce::jlimit (0, 2, s.barFillLen)] << "  " << rt[juce::jlimit (0, 5, s.barFillRate)]
                                      << (s.barFillVoice == bfPerc ? "  PERC" : s.barFillVoice == bfClap ? "  CLAP" : "") << (s.barFillGrow ? "  GROWS" : "");
        fillsR = { toolsR.getX(), toolsR.getY(), textWidth (Fonts::led (11.0f, 0.06f), fillsText) + 18.0f, 14.0f };
    }
}

int Timeline::lanePart (int lane)
{
    using namespace roll::rnd;
    switch (lane)
    {
        case crash: return pCrash;
        case clap:  return pClap;
        case fill:  return pPerc;
        case kick:  return pKick;
        case snare: return pRoll;
        default:    return pRiser;
    }
}

void Timeline::pulseLanes (unsigned mask)
{
    pulseMask = mask;
    pulseAt = juce::Time::getMillisecondCounterHiRes();
    repaint();
}

float Timeline::xAt (double ppq) const
{
    const float x0 = lanesR.getX() + gutterW, w = lanesR.getRight() - x0;
    return x0 + (float) ((ppq - from) / juce::jmax (1.0e-9, to - from)) * w;
}

double Timeline::ppqAt (float x) const
{
    const float x0 = lanesR.getX() + gutterW, w = lanesR.getRight() - x0;
    return from + (double) (x - x0) / juce::jmax (1.0f, w) * (to - from);
}

int Timeline::laneAt (float y) const
{
    for (int s = 0; s < numSlots; ++s) if (y >= laneR[(size_t) s].getY() && y < laneR[(size_t) s].getBottom()) return s;
    return -1;
}

float Timeline::dispX (double ppq) const
{
    // the drop's hits are drawn on the drop, which is at the END marker (the crop plays into it)
    const auto& plan = ed.proc.uiPlan();
    return xAt (ppq >= plan.len - 1.0e-9 ? plan.markTo + (ppq - plan.len) : ppq);
}

double Timeline::maxZoom() const { return juce::jmax (1.0, fullSpan() / 2.0); }   // down to 2 beats across the screen

void Timeline::clampView()
{
    zoomT = juce::jlimit (1.0, maxZoom(), zoomT);
    const double span = fullSpan() / zoomT;
    viewStartT = juce::jlimit (0.0, juce::jmax (0.0, fullSpan() - span), viewStartT);
}

void Timeline::setZoom (double z, double startQ, bool instant)
{
    layout();
    zoomT = z; viewStartT = startQ;
    clampView();
    if (instant) { zoom = zoomT; viewStart = viewStartT; }
    ed.proc.uiZoom = zoomT; ed.proc.uiViewStart = viewStartT;
    repaint();
}

void Timeline::zoomAround (double factor, float x)
{
    layout();
    const double t = ppqAt (x);
    const float x0 = xAt (from), w = lanesR.getRight() - x0;
    const double frac = juce::jlimit (0.0, 1.0, (double) ((x - x0) / juce::jmax (1.0f, w)));
    const double z = juce::jlimit (1.0, maxZoom(), zoomT * factor);
    setZoom (z, t - frac * fullSpan() / z, false);
}

void Timeline::fit()
{
    layout();
    const auto& plan = ed.proc.uiPlan();
    const bool atCrop = std::abs (zoomT - fullSpan() / (plan.cropLen() + 0.75 * bpb)) < 1.0e-3;
    if (plan.trimmed() && ! atCrop) setZoom (fullSpan() / (plan.cropLen() + 0.75 * bpb), plan.markFrom - 0.25 * bpb, false);   // the crop
    else setZoom (1.0, 0.0, false);                                                                                      // the whole roll
}

void Timeline::tick()
{
    bool moved = false;
    if (std::abs (std::log (zoomT / zoom)) > 1.0e-4 || std::abs (viewStartT - viewStart) > 1.0e-5)
    {
        zoom = std::exp (std::log (zoom) + (std::log (zoomT) - std::log (zoom)) * 0.35);   // eased, ~150 ms
        viewStart += (viewStartT - viewStart) * 0.35;
        if (std::abs (std::log (zoomT / zoom)) < 2.0e-3 && std::abs (viewStartT - viewStart) < 1.0e-3) { zoom = zoomT; viewStart = viewStartT; }
        moved = true;
    }
    // auto-scroll while dragging a hit, a marker or a box past the edge
    if ((drag == dragMove || drag == dragMarker || drag == dragBox) && zoomT > 1.0001)
    {
        layout();
        const float x0 = xAt (from), x1 = lanesR.getRight();
        const double span = to - from;
        double d = 0.0;
        if (lastDragPos.x < x0 + 14.0f) d = -span * 0.04 * juce::jlimit (0.2, 2.0, (double) (x0 + 14.0f - lastDragPos.x) / 14.0);
        if (lastDragPos.x > x1 - 14.0f) d = span * 0.04 * juce::jlimit (0.2, 2.0, (double) (lastDragPos.x - (x1 - 14.0f)) / 14.0);
        if (d != 0.0)
        {
            viewStartT += d; clampView(); viewStart = viewStartT;
            ed.proc.uiViewStart = viewStartT;
            dragTo (lastDragPos, lastDragMods);
            moved = true;
        }
    }
    if (moved) repaint();
}

void Timeline::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown())   // CMD + scroll: zoom around the mouse
    {
        zoomAround (std::exp ((double) (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * 1.6), e.position.x);
        return;
    }
    if (zoomT > 1.0001)   // zoomed: scroll / SHIFT + scroll pans
    {
        layout();
        const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        viewStartT -= (double) d * (to - from) * 0.6;
        clampView();
        ed.proc.uiViewStart = viewStartT;
        repaint();
        return;
    }
    juce::Component::mouseWheelMove (e, w);
}

void Timeline::mouseMagnify (const juce::MouseEvent& e, float scale) { zoomAround ((double) scale, e.position.x); }

bool Timeline::hitAt (juce::Point<float> p, int& slot, double& ppq)
{
    layout();
    const auto h = hitTest (p);
    slot = h.slot; ppq = h.ppq;
    return h.zone == hit;
}

float Timeline::xOf (double ppq) { layout(); return dispX (ppq); }

double Timeline::hoverRel() const
{
    if ((hover.zone != lane && hover.zone != hit) || len <= 0.0) return -1.0;
    return hover.ppq + len - ed.proc.uiPlan().markTo;   // same mapping as the playhead (relShown)
}

bool Timeline::isSelected (int slot, double ppq) const
{
    for (auto& k : selected) if (k.slot == slot && std::abs (k.ppq - ppq) < keyTol) return true;
    return false;
}

void Timeline::selectRange (unsigned lanes, double a, double b)
{
    selLanes = lanes; selFrom = juce::jmin (a, b); selTo = juce::jmax (a, b);
    selected.clear();
    for (auto& e : ed.proc.uiPlan().events)
        if ((lanes & (1u << e.slot)) && e.ppq >= selFrom - keyTol && e.ppq < selTo - keyTol) selected.push_back ({ e.slot, e.ppq });
    repaint();
}

// 1.5.1: hits draw like DAW notes: they START on their line and run right, to the next hit in the lane (at most a beat),
// so a 1/8 roll is wide 1/8 blocks and a 1/32 roll is thin ones (Sam liked the wide steps in the mockup)
static std::vector<double> noteLens (const std::vector<roll::Event>& ev)
{
    std::vector<double> len (ev.size(), 0.25);
    std::array<double, 64> next; next.fill (-1.0);
    for (size_t i = ev.size(); i-- > 0;)
    {
        const size_t s = (size_t) juce::jlimit (0, 63, ev[i].slot);
        if (next[s] > ev[i].ppq + 1.0e-6) len[i] = juce::jmin (1.0, next[s] - ev[i].ppq);
        if (next[s] < 0.0 || ev[i].ppq < next[s] - 1.0e-6) next[s] = ev[i].ppq;
    }
    return len;
}

Timeline::Hit Timeline::hitTest (juce::Point<float> pt) const
{
    Hit h;
    if (gridR.contains (pt)) { h.zone = pillGrid; return h; }
    if (zoomOutR.contains (pt)) { h.zone = pillZoomOut; return h; }
    if (zoomInR.contains (pt)) { h.zone = pillZoomIn; return h; }
    if (fitR.contains (pt)) { h.zone = pillFit; return h; }
    if (undoR.contains (pt)) { h.zone = pillUndo; return h; }
    if (redoR.contains (pt)) { h.zone = pillRedo; return h; }
    if (resetR.contains (pt)) { h.zone = pillReset; return h; }
    for (int i = 0; i < numRates; ++i) if (rateR[(size_t) i].contains (pt)) { h.zone = pillRate; h.index = i; return h; }
    if (fillsR.contains (pt)) { h.zone = pillFills; return h; }
    const auto& plan = ed.proc.uiPlan();
    if (riserR.contains (pt))   // 1.5: the RISER lane (no hits: padlock, dice, M, S)
    {
        if (pt.x >= lanesR.getX() + gutterW) return h;
        h.slot = AutoRollAudioProcessor::riserLane;
        h.zone = lockRect (h.slot).expanded (2.0f).contains (pt) ? laneLock : diceRect (h.slot).expanded (1.5f).contains (pt) ? laneDice
               : muteRect (h.slot).expanded (1.5f).contains (pt) ? laneMute : soloRect (h.slot).expanded (1.5f).contains (pt) ? laneSolo : laneLabel;
        return h;
    }
    if (rulerR.expanded (0.0f, 3.0f).contains (pt))
    {
        // the START / END tabs (and 8 px either side of their lines) are the grab areas
        const float xs = xAt (plan.markFrom), xe = xAt (plan.markTo);
        if (pt.x >= xe - tabW - 2.0f && pt.x <= xe + 8.0f) { h.zone = markerEnd; return h; }
        if (pt.x >= xs - 8.0f && pt.x <= xs + tabW + 2.0f) { h.zone = markerStart; return h; }
        h.zone = ruler; h.ppq = ppqAt (pt.x);
        return h;
    }
    const int slot = laneAt (pt.y);
    if (slot >= 0 && pt.x < lanesR.getX() + gutterW)   // 1.4: the lane's label, M, S
    {
        h.slot = slot;
        h.zone = muteRect (slot).expanded (1.5f).contains (pt) ? laneMute : soloRect (slot).expanded (1.5f).contains (pt) ? laneSolo
               : lockRect (slot).expanded (2.0f).contains (pt) ? laneLock : diceRect (slot).expanded (1.5f).contains (pt) ? laneDice : laneLabel;
        return h;
    }
    if (slot < 0 || pt.x < xAt (from) - 4.0f) return h;
    h.slot = slot; h.ppq = juce::jlimit (0.0, len, ppqAt (pt.x));
    float best = 5.0f;
    const auto nl = noteLens (plan.events);
    for (size_t i = 0; i < plan.events.size(); ++i)
    {
        const auto& e = plan.events[i];
        if (e.slot != slot) continue;
        // only the note's head (its first half grid step) grabs it: clicking further into a long note adds a hit
        // on the grid there, so a 1/8 roll can be filled in to 1/16 (Sam, 3 Dec)
        const float x0 = dispX (e.ppq), full = juce::jmax (2.0f, dispX (e.ppq + nl[i]) - x0 - 1.0f);
        const float x1 = x0 + juce::jmin (full, juce::jmax (6.0f, dispX (e.ppq + gridQ() * 0.5) - x0));
        const float d = pt.x < x0 ? x0 - pt.x : pt.x > x1 ? pt.x - x1 : 0.0f;   // on the head = 0
        if (d < best || (d == 0.0f && best == 0.0f)) { best = d; h.zone = hit; h.ppq = e.ppq; }
    }
    if (h.zone != hit) h.zone = lane;
    return h;
}

void Timeline::mouseMove (const juce::MouseEvent& e)
{
    const auto h = hitTest (e.position);
    if (h.zone != hover.zone || h.slot != hover.slot || std::abs (h.ppq - hover.ppq) > 1.0e-6 || h.index != hover.index) { hover = h; repaint(); }
    setMouseCursor (h.zone == markerStart || h.zone == markerEnd ? juce::MouseCursor::LeftRightResizeCursor
                    : h.zone == none ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
}

void Timeline::deleteSelection()
{
    if (selected.empty()) return;
    auto keys = selected;
    if (ed.proc.edit ([keys] (Edits& x, const Plan& g) { return deleteHits (x, g, keys); }))
        message (juce::String ((int) keys.size()) + (keys.size() == 1 ? " HIT REMOVED" : " HITS REMOVED"));
    selected.clear();
    repaint();
}

void Timeline::showGridMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&ed.getLookAndFeel());
    const int cur = ed.proc.uiGrid;
    for (int i = 0; i < numRates; ++i)
    {
        if (i == 5) m.addSeparator();
        const int d = rateDiv (i);
        m.addItem (d, "Grid " + rateName (d) + (i == 2 ? "  (new hits land on this)" : ""), true, cur == d);
    }
    juce::Component::SafePointer<Timeline> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (gridR.toNearestInt())), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        safe->ed.proc.uiGrid = r;
        safe->repaint();
    });
}

void Timeline::showBarFillsMenu()
{
    auto& p = ed.proc;
    if (! ar::gate::barFills (ed.u())) { ed.openPro ("BAR FILLS ARE IN THE UPGRADE (3 FREE PRESETS USE THEM)"); return; }
    juce::PopupMenu m;
    m.setLookAndFeel (&ed.getLookAndFeel());
    auto cur = [&p] (const char* id) { return (int) std::lround (p.param (id)); };
    m.addSectionHeader ("BAR FILLS: little fills at the end of the bars");
    const char* ev[] = { "Off", "Every 4 bars", "Every 2 bars", "Every bar" };
    for (int i = 0; i < 4; ++i) m.addItem (100 + i, ev[i], true, cur ("barFills") == i);
    m.addSeparator();
    const char* ln[] = { "1/2 beat long", "1 beat long", "2 beats long" };
    for (int i = 0; i < 3; ++i) m.addItem (200 + i, ln[i], true, cur ("barFillLen") == i);
    m.addSeparator();
    const char* rt[] = { "1/16", "1/16 triplets", "1/32", "1/8 triplets", "Flams (1/8)", "Pickup (3 hits into the bar)" };
    for (int i = 0; i < 6; ++i) m.addItem (300 + i, rt[i], true, cur ("barFillRate") == i);
    m.addSeparator();
    const char* vc[] = { "On the roll's sound", "On PERC (a run, high to low)", "On the CLAP" };
    for (int i = 0; i < 3; ++i) m.addItem (400 + i, vc[i], true, cur ("barFillVoice") == i);
    m.addSeparator();
    m.addItem (500, "GROWS: every bar and longer near the drop", true, p.param ("barFillGrow") > 0.5f);
    juce::Component::SafePointer<Timeline> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (fillsR.toNearestInt())), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& q = safe->ed.proc;
        if (r >= 100 && r < 104) q.setParam ("barFills", (float) (r - 100));
        else if (r >= 200 && r < 203) q.setParam ("barFillLen", (float) (r - 200));
        else if (r >= 300 && r < 306) q.setParam ("barFillRate", (float) (r - 300));
        else if (r >= 400 && r < 403) q.setParam ("barFillVoice", (float) (r - 400));
        else if (r == 500) q.setParam ("barFillGrow", q.param ("barFillGrow") > 0.5f ? 0.0f : 1.0f);
        if (r >= 200 && q.param ("barFills") < 0.5f) q.setParam ("barFills", 2.0f);   // picking a fill shape turns them on
        safe->ed.refreshAll();
    });
}

void Timeline::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    layout();
    press = hitTest (e.position);
    drag = dragNone; gesturePushed = false; movedBy = 0.0;
    auto& proc = ed.proc;
    const bool right = e.mods.isPopupMenu();
    const bool needsEdit = press.zone != none && press.zone != pillGrid && press.zone != pillZoomIn && press.zone != pillZoomOut && press.zone != pillFit
                           && press.zone != laneLabel && press.zone != laneMute && press.zone != laneSolo   // M / S and picking a sound are free
                           && press.zone != laneLock && press.zone != laneDice && press.zone != pillFills;  // 1.5: their own gates
    pressTimeQ = ppqAt (e.position.x); lastDragPos = e.position; lastDragMods = e.mods;
    if (needsEdit && locked()) { openPro(); press = {}; return; }
    switch (press.zone)
    {
        case pillGrid: showGridMenu(); break;
        case pillZoomIn:  zoomAround (1.6, (xAt (from) + lanesR.getRight()) * 0.5f); break;
        case pillZoomOut: zoomAround (1.0 / 1.6, (xAt (from) + lanesR.getRight()) * 0.5f); break;
        case pillFit: fit(); break;
        case laneLabel:
            if (press.slot < numSlots) { ed.selectSlot (press.slot); if (! proc.getEngine().uiActive.load()) proc.previewSlot (press.slot); }
            press = {};
            break;
        case laneLock: ed.togglePartLock (lanePart (press.slot)); press = {}; break;
        case laneDice: ed.doRandom (lanePart (press.slot), e.mods.isShiftDown()); press = {}; break;
        case pillFills: showBarFillsMenu(); press = {}; break;
        case laneMute: case laneSolo:
        {
            // DAW rules: ALT-click = exclusive, CMD-click = clear all; one UNDO step per click
            const auto mode = e.mods.isAltDown() ? AutoRollAudioProcessor::msExclusive : e.mods.isCommandDown() ? AutoRollAudioProcessor::msClearAll : AutoRollAudioProcessor::msToggle;
            proc.muteSolo (press.slot, press.zone == laneSolo, mode);
            ed.refreshAll();
            press = {};
            break;
        }
        case pillUndo: if (proc.undoEdit()) { selected.clear(); message ("UNDONE"); } else message ("NOTHING TO UNDO", true); ed.refreshAll(); break;
        case pillRedo: if (proc.redoEdit()) { selected.clear(); message ("REDONE"); } else message ("NOTHING TO REDO", true); ed.refreshAll(); break;
        case pillReset:
            if (proc.resetEdits()) { clearSelection(); message ("BACK TO THE STYLE (UNDO BRINGS YOUR EDITS BACK)"); }
            else message ("NOTHING EDITED YET", true);
            break;
        case pillRate:
        {
            const int div = rateDiv (press.index);
            const unsigned lanes = selLanes; const double a = selFrom, b = selTo;
            int made = 0;
            if (proc.edit ([&] (Edits& x, const Plan& g) { made = setRate (x, g, lanes, a, b, div); return made > 0; }))
            {
                selectRange (lanes, a, b);
                message ("STEPS " + rateName (div) + ": " + juce::String (made) + " HITS");
            }
            break;
        }
        case markerStart: case markerEnd: drag = dragMarker; break;
        case ruler:
        {
            // click a bar: select that bar of the roll (then pick a STEP)
            const auto& pl = proc.uiPlan();   // bars count from the START marker (its bar 1)
            const double b0 = pl.markFrom + std::floor ((juce::jlimit (0.0, len - 1.0e-6, press.ppq) - pl.markFrom) / bpb) * bpb;
            selectRange (1u << rollVoice (pl.s), juce::jmax (0.0, b0), juce::jmin (len, b0 + bpb));
            break;
        }
        case hit:
        {
            const bool toggle = e.mods.isShiftDown() || e.mods.isCommandDown();
            if (right)
            {
                if (! isSelected (press.slot, press.ppq)) selected = { { press.slot, press.ppq } };
                const int slot = press.slot;
                juce::PopupMenu m;
                m.setLookAndFeel (&ed.getLookAndFeel());
                m.addItem (1, "Remove");
                m.addItem (2, "Louder (+3 dB)");
                m.addItem (3, "Softer (-3 dB)");
                m.addItem (5, "Tune up 1 semitone (SHIFT + up)");
                m.addItem (6, "Tune down 1 semitone (SHIFT + down)");
                m.addItem (7, "Tune back to 0");
                m.addSeparator();
                m.addItem (4, juce::String ("Reset the ") + laneNames[slot] + " lane to the style", proc.currentEdits() != nullptr && proc.currentEdits()->edited[(size_t) slot]);
                juce::Component::SafePointer<Timeline> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, slot] (int r)
                {
                    if (safe == nullptr) return;
                    auto keys = safe->selected;
                    if (r == 1) safe->deleteSelection();
                    if (r == 2 || r == 3) safe->ed.proc.edit ([keys, r] (Edits& x, const Plan& g) { return changeLevel (x, g, keys, r == 2 ? 3.0f : -3.0f); });
                    if (r == 4) { safe->ed.proc.edit ([slot] (Edits& x, const Plan&) { return resetLane (x, slot); }); safe->selected.clear(); }
                    if (r >= 5 && r <= 7) safe->ed.proc.edit ([keys, r] (Edits& x, const Plan& g) { return changeTune (x, g, keys, r == 5 ? 1.0f : -1.0f, r == 7); });
                    safe->repaint();
                });
                press = {};
                break;
            }
            if (toggle)
            {
                if (isSelected (press.slot, press.ppq))
                    selected.erase (std::remove_if (selected.begin(), selected.end(), [this] (const HitKey& k) { return k.slot == press.slot && std::abs (k.ppq - press.ppq) < keyTol; }), selected.end());
                else selected.push_back ({ press.slot, press.ppq });
            }
            else if (! isSelected (press.slot, press.ppq)) { selected = { { press.slot, press.ppq } }; selFrom = selTo = -1.0; selLanes = 0; }
            drag = dragPending;
            pressPpq = press.ppq; lastY = e.position.y;
            if (! proc.getEngine().uiActive.load()) proc.previewSlot (press.slot);
            break;
        }
        case lane:
            if (right)
            {
                const int slot = press.slot;
                juce::PopupMenu m;
                m.setLookAndFeel (&ed.getLookAndFeel());
                m.addItem (1, juce::String ("Select the whole ") + laneNames[slot] + " lane");
                m.addItem (2, juce::String ("Clear the ") + laneNames[slot] + " lane");
                m.addItem (3, juce::String ("Reset the ") + laneNames[slot] + " lane to the style", proc.currentEdits() != nullptr && proc.currentEdits()->edited[(size_t) slot]);
                juce::Component::SafePointer<Timeline> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, slot] (int r)
                {
                    if (safe == nullptr) return;
                    if (r == 1) safe->selectRange (1u << slot, 0.0, safe->len + 1.0e-3);
                    if (r == 2) { safe->selectRange (1u << slot, 0.0, safe->len + 1.0e-3); safe->deleteSelection(); safe->clearSelection(); }
                    if (r == 3) { safe->ed.proc.edit ([slot] (Edits& x, const Plan&) { return resetLane (x, slot); }); safe->clearSelection(); }
                    safe->repaint();
                });
                press = {};
                break;
            }
            drag = dragPending;
            boxAT = pressTimeQ; boxAY = e.position.y; boxB = e.position;
            break;
        case none: clearSelection(); break;
        default: break;
    }
    repaint();
}

void Timeline::mouseDrag (const juce::MouseEvent& e)
{
    lastDragPos = e.position; lastDragMods = e.mods;
    if (drag == dragPending)
    {
        if (e.getDistanceFromDragStart() < 3) return;
        if (press.zone == hit)
        {
            const auto d = e.getOffsetFromDragStart();
            drag = (e.mods.isAltDown() || std::abs (d.y) > std::abs (d.x)) ? dragLevel : dragMove;
        }
        else if (press.zone == lane) drag = dragBox;
    }
    dragTo (e.position, e.mods);
}

void Timeline::dragTo (juce::Point<float> pos, juce::ModifierKeys mods)
{
    auto& proc = ed.proc;
    layout();
    if (drag == dragMove && ! selected.empty())
    {
        double target = pressPpq + (ppqAt (pos.x) - pressTimeQ);
        if (! mods.isShiftDown()) target = snap (target, gridQ());   // SHIFT: off the grid
        const double delta = (target - pressPpq) - movedBy;
        if (std::abs (delta) > 1.0e-9)
        {
            auto keys = selected;
            const double before = keys.front().ppq;
            if (proc.edit ([&keys, delta] (Edits& x, const Plan& g) { return moveHits (x, g, keys, delta); }, ! gesturePushed))
            {
                gesturePushed = true;
                movedBy += keys.front().ppq - before;
                selected = keys;
            }
        }
    }
    else if (drag == dragLevel && ! selected.empty())
    {
        const float dDb = (lastY - pos.y) * 0.25f;   // 0.25 dB a pixel: the whole range in 120 px
        lastY = pos.y;
        auto keys = selected;
        if (std::abs (dDb) > 1.0e-4f && proc.edit ([keys, dDb] (Edits& x, const Plan& g) { return changeLevel (x, g, keys, dDb); }, ! gesturePushed))
            gesturePushed = true;
    }
    else if (drag == dragBox)
    {
        boxB = pos;
        const auto box = juce::Rectangle<float> (juce::Point<float> (xAt (boxAT), boxAY), boxB);
        unsigned lanes = 0;
        for (int s = 0; s < numSlots; ++s) if (laneR[(size_t) s].intersects (box) || laneR[(size_t) s].contains (box.getCentre())) lanes |= 1u << s;
        double a = juce::jlimit (0.0, len, ppqAt (box.getX())), b = juce::jlimit (0.0, len, ppqAt (box.getRight()));
        if (! mods.isShiftDown()) { a = snap (a, gridQ()); b = snap (b, gridQ()); }
        if (b >= len - gridQ() * 0.5) b = len + 1.0e-3;   // to the drop: the drop hits too
        if (b - a > 1.0e-6) selectRange (lanes, a, b);
        else { selected.clear(); selFrom = selTo = -1.0; }
    }
    else if (drag == dragMarker)
    {
        const auto& plan = proc.uiPlan();
        double t = juce::jlimit (0.0, len, ppqAt (pos.x));
        const double q = mods.isCommandDown() ? gridQ() : mods.isShiftDown() ? 1.0 : bpb;   // bars; SHIFT beats; CMD the grid
        t = snap (t, q);
        const bool isStart = press.zone == markerStart;
        const double a = isStart ? t : plan.markFrom, b = isStart ? plan.markTo : t;
        if (proc.edit ([a, b] (Edits& x, const Plan& g) { return setMarkers (x, g.len, a, b); }, ! gesturePushed)) gesturePushed = true;
    }
    repaint();
}

void Timeline::mouseUp (const juce::MouseEvent& e)
{
    auto& proc = ed.proc;
    if (drag == dragPending && press.zone == lane && ! e.mods.isPopupMenu())
    {
        const int slot = press.slot;
        const double t = juce::jlimit (0.0, len, e.mods.isShiftDown() ? press.ppq : snap (press.ppq, gridQ()));
        if (proc.edit ([slot, t] (Edits& x, const Plan& g) { return addHit (x, g, slot, t); }))
        {
            selected = { { slot, t } }; selFrom = selTo = -1.0; selLanes = 0;
            if (! proc.getEngine().uiActive.load()) proc.previewSlot (slot);
        }
        else clearSelection();
    }
    else if (drag == dragPending && press.zone == hit && ! e.mods.isShiftDown() && ! e.mods.isCommandDown())
        selected = { { press.slot, press.ppq } };
    if (drag == dragMarker && gesturePushed)
    {
        const auto& plan = proc.uiPlan();
        message (plan.trimmed() ? "CROPPED TO " + lengthText (plan.cropLen(), bpb).toUpperCase() + ": IT PLAYS INTO THE DROP. DRAG BACK TO GET THE REST BACK"
                                : juce::String ("THE WHOLE BUILD PLAYS"));
    }
    drag = dragNone; press = {};
    repaint();
}

void Timeline::mouseDoubleClick (const juce::MouseEvent& e)
{
    layout();
    const auto h = hitTest (e.position);
    if (h.zone == none || h.zone == pillGrid) return;
    if (locked()) return;   // mouseDown already opened the upgrade panel
    auto& proc = ed.proc;
    if (h.zone == hit)
    {
        selected = { { h.slot, h.ppq } };
        deleteSelection();
    }
    else if (h.zone == ruler || h.zone == markerStart || h.zone == markerEnd)
    {
        if (proc.edit ([] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 0.0, g.len); })) message ("CROP UNDONE: THE WHOLE BUILD PLAYS");
        clearSelection();
    }
    repaint();
}

bool Timeline::keyPressed (const juce::KeyPress& k)
{
    auto& proc = ed.proc;
    const auto mods = k.getModifiers();
    if (mods.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z' || k.getKeyCode() == 'Y' || k.getKeyCode() == 'y'))
    {
        if (locked()) { openPro(); return true; }
        const bool redo = mods.isShiftDown() || k.getKeyCode() == 'Y' || k.getKeyCode() == 'y';
        if (redo ? proc.redoEdit() : proc.undoEdit()) { selected.clear(); message (redo ? "REDONE" : "UNDONE"); } else message (redo ? "NOTHING TO REDO" : "NOTHING TO UNDO", true);
        ed.refreshAll();
        return true;
    }
    if (k == juce::KeyPress::escapeKey) { clearSelection(); return true; }
    if (mods.isCommandDown() && (k.getKeyCode() == 'A' || k.getKeyCode() == 'a'))
    {
        unsigned lanes = 0;
        for (auto& e : proc.uiPlan().events) lanes |= 1u << e.slot;
        selectRange (lanes, 0.0, len + 1.0e-3);
        return true;
    }
    if (selected.empty()) return false;   // the arrows go to the editor (sounds / slots)
    if (locked()) { openPro(); return true; }
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { deleteSelection(); return true; }
    if (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey)
    {
        auto keys = selected;
        const double d = (k == juce::KeyPress::rightKey ? 1.0 : -1.0) * gridQ();
        if (proc.edit ([&keys, d] (Edits& x, const Plan& g) { return moveHits (x, g, keys, d); })) selected = keys;
        repaint();
        return true;
    }
    if ((k.getKeyCode() == juce::KeyPress::upKey || k.getKeyCode() == juce::KeyPress::downKey) && mods.isShiftDown())
    {   // 1.5: SHIFT + up / down tunes the hits a semitone
        auto keys = selected;
        const float d = k.getKeyCode() == juce::KeyPress::upKey ? 1.0f : -1.0f;
        if (proc.edit ([keys, d] (Edits& x, const Plan& g) { return changeTune (x, g, keys, d); })) message (d > 0 ? "TUNED UP 1 ST" : "TUNED DOWN 1 ST");
        repaint();
        return true;
    }
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
    {
        auto keys = selected;
        const float d = k == juce::KeyPress::upKey ? 1.5f : -1.5f;
        proc.edit ([keys, d] (Edits& x, const Plan& g) { return changeLevel (x, g, keys, d); });
        repaint();
        return true;
    }
    return false;
}

void Timeline::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    drawScreen (g, r);
    auto& proc = ed.proc;
    layout();
    const auto& plan = proc.uiPlan();
    const bool atBarMode = (int) std::lround (proc.param ("trigger")) == atBar;
    const int dropBar = (int) std::lround (proc.param ("dropBar"));
    const int rollSlot = rollVoice (plan.s);
    const auto* edits = proc.canEdit() ? proc.currentEdits() : nullptr;
    const bool edited = edits != nullptr && edits->any();
    const bool isLocked = locked();
    const float gx0 = lanesR.getX() + gutterW, gx1 = lanesR.getRight();   // the view (zoomed or not)
    const float laneTop = lanesR.getY(), laneBot = lanesR.getBottom();
    auto& eng = proc.getEngine();
    const bool live = eng.uiActive.load();
    const double rel = live ? eng.uiRel.load() : -1.0e9;

    // ── header: what the roll is + EDITED, then GRID / UNDO / REDO / RESET
    {
        const char* rn[] = { "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };
        auto rname = [&] (int div, bool trip) { for (int i = 0, d = 2; i < 6; ++i, d *= 2) if (d == div) return juce::String (rn[i]) + (trip && div >= 8 ? "T" : ""); return juce::String ("?"); };
        const int endDiv = juce::jmax (plan.s.startDiv, plan.s.endDiv);
        const juce::String lenText = plan.trimmed() ? lengthText (plan.cropLen(), bpb).toUpperCase() + " (CROP OF " + juce::String (plan.s.lengthBars) + ")  "
                                                    : juce::String (plan.s.lengthBars) + (plan.s.lengthBars == 1 ? " BAR  " : " BARS  ");
        juce::String head = "ROLL " + lenText
                          + rname (plan.s.startDiv, plan.s.triplet == tripletAll) + " > " + rname (endDiv, plan.s.triplet != tripletOff)
                          + (plan.s.curveType == smooth ? "  SMOOTH  " : "  STEPS  ") + juce::String (plan.rollHits) + " HITS"
                          + (plan.s.voice == clap ? "  ON CLAP" : plan.s.voice == fill ? "  ON PERC" : "");
        if (! atBarMode) head = "MIDI NOTE STARTS IT  " + head.fromFirstOccurrenceOf ("ROLL ", false, false);
        g.setFont (Fonts::led (12.0f, 0.06f));
        g.setColour (Pal::silkMid);
        const float hw = textWidth (Fonts::led (12.0f, 0.06f), head);
        g.drawText (head, headR.withWidth (hw + 4.0f), juce::Justification::centredLeft);
        if (edited)
        {
            g.setFont (Fonts::led (12.0f, 0.12f));
            glowText (g, "EDITED", headR.withX (headR.getX() + hw + 14.0f).withWidth (70.0f), juce::Justification::centredLeft, Pal::accent);
        }
        if (isLocked) padlock (g, { zoomOutR.getX() - 16.0f, headR.getY() + 2.0f, 9.0f, 12.0f }, Pal::silkLo);
        pill (g, zoomOutR, "-", hover.zone == pillZoomOut, zoomT > 1.0001);
        pill (g, zoomInR, "+", hover.zone == pillZoomIn, zoomT < maxZoom() - 1.0e-3);
        pill (g, fitR, "FIT", hover.zone == pillFit, true, zoomT > 1.0001);
        pill (g, gridR, "GRID " + rateName (proc.uiGrid), hover.zone == pillGrid);
        pill (g, undoR, "UNDO", hover.zone == pillUndo, ! isLocked && proc.canUndoEdit());
        pill (g, redoR, "REDO", hover.zone == pillRedo, ! isLocked && proc.canRedoEdit());
        pill (g, resetR, "RESET", hover.zone == pillReset, ! isLocked && edited, edited);
    }

    // ── tools row: STEP pills for a selected stretch, else the curves' legend + a hint (or a message)
    {
        g.setFont (Fonts::led (10.5f, 0.06f));
        if (selFrom < selTo)
        {
            juce::String what;
            for (int s : laneOrder) if (selLanes & (1u << s)) what << (what.isEmpty() ? "" : "+") << laneNames[s];
            const double span = juce::jmin (selTo, len) - selFrom;
            glowText (g, "STEP " + what + " " + juce::String (span / bpb, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + (std::abs (span - bpb) < 1.0e-6 ? " BAR" : " BARS"),
                      toolsR.withWidth (146.0f), juce::Justification::centredLeft, Pal::accent);
            for (int i = 0; i < numRates; ++i) pill (g, rateR[(size_t) i], rateName (rateDiv (i)), hover.zone == pillRate && hover.index == i, ! isLocked);
        }
        else
        {
            juce::String legend;
            if (plan.s.filter > 0.0f) legend << (plan.s.filterMode == filterLowPass ? "LOW-PASS OPENS  " : "LOW-CUT UP  ");
            if (plan.s.pitch > 0.0f) legend << "- - PITCH +" << juce::String (plan.s.pitch, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") << " ST";
            if (plan.s.crash && plan.s.crashBuild > 0) legend << "  1/4 CRASH";
            if (plan.s.kick == kickRollEnd || plan.s.kick == kickRollHit) legend << "  KICK ROLL " << plan.s.kickRollBars << (plan.s.kickRollBars == 1 ? " BAR" : " BARS");
            else if (plan.s.kick == kickBuild) legend << "  KICK BUILD";
            // 1.5 BAR FILLS pill (click: the menu), then the legend
            const bool fl = ! ar::gate::barFills (ed.u());
            pill (g, fillsR, fillsText, hover.zone == pillFills, ! fl, plan.s.barFills > 0);
            if (fl) padlock (g, { fillsR.getRight() + 4.0f, fillsR.getY() + 1.0f, 8.0f, 11.0f }, Pal::silkLo);
            juce::ignoreUnused (legend);   // 1.5.1: the lines themselves show it (no legend text)
        }
        juce::String right;
        bool hot = false;
        if (juce::Time::getMillisecondCounterHiRes() < flashUntil) { right = flashText; hot = true; }
        else
        {
            const juce::String sn = hover.slot >= 0 ? juce::String (laneNames[hover.slot]) : juce::String();
            if (isLocked && (hover.zone == lane || hover.zone == hit)) right = "EDITING IS IN THE UPGRADE";   // 1.5.1: no how-to hints
        }
        if (right.isNotEmpty() && selFrom < selTo && ! hot) right = {};   // the step pills need the room
        if (right.isNotEmpty())
        {
            const auto room = toolsR.withLeft (selFrom < selTo ? rateR[numRates - 1].getRight() + 10.0f : juce::jmax (toolsR.getX() + 300.0f, fillsR.getRight() + 24.0f));
            float f = 10.5f;
            while (f > 8.5f && textWidth (Fonts::led (f, 0.06f), right) > room.getWidth()) f -= 0.5f;
            g.setFont (Fonts::led (f, 0.06f));
            if (hot) glowText (g, right, room, juce::Justification::centredRight, flashWarn ? Pal::warn : Pal::accent);
            else { g.setColour (Pal::silkMid); g.drawText (right, room, juce::Justification::centredRight); }
        }
    }

    // ── lanes: backgrounds + names, M / S (1.4), the selected sound lit, muted lanes dim
    const int selSlot = proc.selectedSlot.load();
    const auto es = proc.effectiveSettings (proc.unlocked.load());
    auto keyBox = [&] (juce::Rectangle<float> kr, const char* t, bool on, juce::Colour onC, bool hot)
    {
        g.setColour (on ? onC : juce::Colours::white.withAlpha (hot ? 0.16f : 0.07f));
        g.fillRoundedRectangle (kr, 2.5f);
        g.setColour (on ? Pal::screen : Pal::silkMid);
        g.setFont (Fonts::led (9.0f, 0.0f));
        g.drawText (t, kr, juce::Justification::centred, false);
    };
    const double pulseU = (juce::Time::getMillisecondCounterHiRes() - pulseAt) / 650.0;
    const float pulseG = pulseU >= 0.0 && pulseU < 1.0 ? (float) ((1.0 - pulseU) * (1.0 - pulseU)) : 0.0f;   // a RANDOM press: glows and fades
    auto lockAndDice = [&] (int lane)
    {
        const int part = lanePart (lane);
        const bool kept = proc.isPartLocked (part);
        const bool rl = ! proc.canRandom();
        padlock (g, lockRect (lane).reduced (0.5f), kept ? Pal::accent : Pal::silkLo.withAlpha (hover.zone == laneLock && hover.slot == lane ? 0.9f : 0.45f), ! kept);
        const auto d = diceRect (lane);
        g.setColour (juce::Colours::white.withAlpha (hover.zone == laneDice && hover.slot == lane ? 0.16f : 0.07f));
        g.fillRoundedRectangle (d.expanded (1.0f), 2.5f);
        dice (g, d.reduced (1.5f), (kept || rl ? Pal::silkLo.withAlpha (0.5f) : Pal::silkMid), 1.0f);
    };
    for (int s : laneOrder)
    {
        const auto lr = laneR[(size_t) s];
        const bool audible = es.fx[(size_t) s].audible;
        g.setColour (s == selSlot ? Pal::accent.withAlpha (0.06f) : juce::Colours::white.withAlpha (s == rollSlot ? 0.035f : 0.018f));
        g.fillRect (lr.withLeft (gx0).reduced (0.0f, 0.5f));
        if (pulseG > 0.0f && ((pulseMask >> s) & 1)) { g.setColour (Pal::accent.withAlpha (0.12f * pulseG)); g.fillRect (lr.withLeft (gx0).reduced (0.0f, 0.5f)); }
        if (proc.isPartLocked (lanePart (s))) { g.setColour (Pal::accent.withAlpha (0.5f)); g.drawRect (lr.withRight (gx0 - 3.0f).expanded (2.0f, -1.0f), 1.0f); }
        lockAndDice (s);
        if (s == selSlot) { g.setColour (Pal::accent.withAlpha (0.8f)); g.fillRect (lr.getX() - 6.0f, lr.getY() + 2.0f, 2.0f, lr.getHeight() - 4.0f); }
        const bool laneEdited = edits != nullptr && edits->edited[(size_t) s];
        g.setFont (Fonts::led (s == rollSlot ? 10.5f : 9.5f, 0.06f));
        g.setColour (slotColour (s, rollSlot).withAlpha (! audible ? 0.3f : (hover.slot == s || s == selSlot) ? 1.0f : 0.75f));
        g.drawText (laneNames[s], juce::Rectangle<float> (lr.getX() + 14.0f, lr.getCentreY() - 7.0f, 44.0f, 14.0f), juce::Justification::centredLeft);
        if (laneEdited) { g.setColour (Pal::accent); g.fillEllipse (lr.getX() + 58.0f, lr.getCentreY() - 2.0f, 4.0f, 4.0f); }
        keyBox (muteRect (s), "M", proc.isMuted (s), Pal::warn, hover.zone == laneMute && hover.slot == s);
        keyBox (soloRect (s), "S", proc.isSoloed (s), Pal::accent, hover.zone == laneSolo && hover.slot == s);
    }
    {   // 1.5: the RISER lane's gutter
        const int rl = AutoRollAudioProcessor::riserLane;
        const bool audible = es.riserAudible;
        g.setColour (juce::Colours::white.withAlpha (0.018f));
        g.fillRect (riserR.withLeft (gx0).reduced (0.0f, 0.5f));
        if (pulseG > 0.0f && ((pulseMask >> rl) & 1)) { g.setColour (Pal::accent.withAlpha (0.12f * pulseG)); g.fillRect (riserR.withLeft (gx0)); }
        if (proc.isPartLocked (roll::rnd::pRiser)) { g.setColour (Pal::accent.withAlpha (0.5f)); g.drawRect (riserR.withRight (gx0 - 3.0f).expanded (2.0f, -1.0f), 1.0f); }
        lockAndDice (rl);
        g.setFont (Fonts::led (9.5f, 0.06f));
        g.setColour (LaneCol::forLane (4).withAlpha (! audible ? 0.3f : hover.slot == rl ? 1.0f : 0.75f));
        g.drawText ("RISER", juce::Rectangle<float> (riserR.getX() + 14.0f, riserR.getCentreY() - 7.0f, 44.0f, 14.0f), juce::Justification::centredLeft);
        keyBox (muteRect (rl), "M", proc.isMuted (rl), Pal::warn, hover.zone == laneMute && hover.slot == rl);
        keyBox (soloRect (rl), "S", proc.isSoloed (rl), Pal::accent, hover.zone == laneSolo && hover.slot == rl);
    }

    // everything on the time axis is clipped to the view (zoom)
    g.saveState();
    g.reduceClipRegion (juce::Rectangle<float>::leftTopRightBottom (gx0 - 1.0f, rulerR.getY() - 3.0f, inner.getRight() + 1.0f, laneBot).toNearestInt());

    // ── grid: bars, beats and (if there's room) the GRID
    {
        const double gq = gridQ();
        const float pxPerQ = (xAt (1.0) - xAt (0.0));
        const double v0 = juce::jmax (0.0, from), v1 = juce::jmin (len, to);
        if (pxPerQ * gq >= 5.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.035f));
            for (double t = std::floor (v0 / gq) * gq; t <= v1 + 1.0e-6; t += gq) g.fillRect (xAt (t), laneTop, 1.0f, laneBot - laneTop);
        }
        if (pxPerQ >= 6.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            for (double t = std::floor (v0); t <= v1 + 1.0e-6; t += 1.0) g.fillRect (xAt (t), laneTop, 1.0f, laneBot - laneTop);
        }
        const int nb = (int) std::round (len / bpb);
        for (int b = 0; b <= nb; ++b)
        {
            const float x = xAt (b * bpb);
            g.setColour (juce::Colours::white.withAlpha (b == 0 || b == nb ? 0.22f : 0.12f));
            g.fillRect (x, laneTop, 1.0f, laneBot - laneTop);
        }
        // 1.3.1: the ruler counts from the START marker (bar 1 of the roll as it plays; the song bar is in the DROP
        // BAR hint). Beat-precise: if START is on a beat, the bars count from there.
        const float pxPerBar = pxPerQ * (float) bpb;
        const int every = pxPerBar < 12.0f ? 4 : pxPerBar < 24.0f ? 2 : 1;
        g.setFont (Fonts::led (10.0f, 0.04f));
        int k = 0;
        for (double t = plan.markFrom; t < plan.markTo - 1.0e-6; t += bpb, ++k)
        {
            const float x = xAt (t);
            g.setColour (Pal::silkLo);
            g.fillRect (x, rulerR.getBottom() - 4.0f, 1.0f, 4.0f);
            if (k % every != 0) continue;
            const float lx = k == 0 ? x + tabW + 3.0f : x + 3.0f;   // bar 1 sits just after the START tab
            g.setColour (k == 0 ? Pal::accent : Pal::silkMid);
            g.drawText (juce::String (k + 1), juce::Rectangle<float> (lx, rulerR.getY() - 1.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
        }
    }

    // ── the fill / gap
    if (plan.fillStart < plan.len)
    {
        const auto fr = juce::Rectangle<float>::leftTopRightBottom (xAt (plan.fillStart), laneTop, xAt (plan.len), laneBot);
        if (plan.s.fill == fillGap)
        {
            g.saveState();
            g.reduceClipRegion (fr.toNearestInt());
            g.setColour (Pal::warn.withAlpha (0.22f));
            for (float hx = fr.getX() - fr.getHeight(); hx < fr.getRight(); hx += 7.0f) g.drawLine (hx, fr.getBottom(), hx + fr.getHeight(), fr.getY(), 1.0f);
            g.restoreState();
        }
        else { g.setColour (Pal::warn.withAlpha (0.07f)); g.fillRect (fr); }
        g.setFont (Fonts::led (9.5f, 0.06f));
        g.setColour (Pal::warn);
        g.drawText (fillNames[juce::jlimit (0, 4, plan.s.fill)], juce::Rectangle<float> (fr.getX() - 40.0f, rulerR.getY() - 1.0f, fr.getWidth() + 80.0f, 12.0f), juce::Justification::centred);
    }

    // ── curves: filter (accent) and pitch (silk, dashed), faint, across the lanes
    {
        const float hitsH = laneBot - laneTop;
        juce::Path filt, pit;
        for (int i = 0; i <= 120; ++i)
        {
            const double t = plan.len * i / 120.0 - (i == 120 ? 1.0e-6 : 0.0);
            const float fx = xAt (t);
            const float fy = plan.s.filterMode == filterLowPass
                               ? laneBot - hitsH * (float) (std::log (plan.lowPassHz (t) / 150.0f) / std::log (20000.0f / 150.0f))
                               : laneBot - hitsH * (float) (std::log (plan.filterHz (t) / 20.0f) / std::log (60.0f));
            const float py = laneBot - hitsH * (float) (plan.s.pitch * std::pow (t / plan.len, 2.0) / 24.0);
            if (i == 0) { filt.startNewSubPath (fx, fy); pit.startNewSubPath (fx, py); } else { filt.lineTo (fx, fy); pit.lineTo (fx, py); }
        }
        if (plan.s.filter > 0.0f) { g.setColour (Pal::accent.withAlpha (0.22f)); g.strokePath (filt, juce::PathStrokeType (1.2f)); }
        if (plan.s.pitch > 0.0f)
        {
            juce::Path dashed; const float dl[] = { 4.0f, 3.0f };
            juce::PathStrokeType (1.1f).createDashedStroke (dashed, pit, dl, 2);
            g.setColour (Pal::silk.withAlpha (0.3f)); g.fillPath (dashed);
        }
    }

    // ── 1.5 RISER lane: its level (filled) and its band-pass sweep (a line), 350 Hz .. 8.4 kHz on the lane's height
    {
        const auto rr = riserR.withLeft (gx0).reduced (0.0f, 2.0f);
        const auto col = LaneCol::forLane (4).withAlpha (es.riserAudible ? 1.0f : 0.3f);
        if (plan.s.riser > 0.0f)
        {
            juce::Path lvl, hz;
            bool hzStarted = false;
            lvl.startNewSubPath (xAt (0.0), rr.getBottom());
            for (int i = 0; i <= 160; ++i)
            {
                const double t = plan.len * i / 160.0 - (i == 160 ? 1.0e-6 : 0.0);
                const float x = xAt (t);
                const float rlv = plan.riserLevel (t);
                lvl.lineTo (x, rr.getBottom() - rr.getHeight() * (rlv > 1.0e-4f ? levelOf (rlv) : 0.0f));   // dB, like the hits
                const float hy = rr.getBottom() - rr.getHeight() * (float) (std::log (plan.riserHz (t) / 350.0f) / std::log (24.0f));
                if (plan.riserLevel (t) > 1.0e-4f) { if (! hzStarted) { hz.startNewSubPath (x, hy); hzStarted = true; } else hz.lineTo (x, hy); }
            }
            lvl.lineTo (xAt (plan.len), rr.getBottom());
            lvl.closeSubPath();
            g.setColour (col.withAlpha (0.28f * col.getFloatAlpha())); g.fillPath (lvl);
            g.setColour (Pal::silk.withAlpha (0.8f * col.getFloatAlpha())); g.strokePath (hz, juce::PathStrokeType (1.2f));   // its band-pass, rising
        }
        else
        {
            g.setFont (Fonts::led (8.5f, 0.06f)); g.setColour (Pal::silkLo.withAlpha (0.6f));
            g.drawText ("NO RISER (RISER DIAL OR ITS DICE)", rr.withLeft (xAt (from) + 6.0f), juce::Justification::centredLeft);
        }
    }

    // ── the selected stretch
    if (selFrom < selTo)
        for (int s = 0; s < numSlots; ++s)
            if (selLanes & (1u << s))
            {
                const auto lr = laneR[(size_t) s];
                const auto sr = juce::Rectangle<float>::leftTopRightBottom (xAt (selFrom), lr.getY() + 1.0f, juce::jmin (gx1, xAt (selTo)), lr.getBottom() - 1.0f);
                g.setColour (Pal::accent.withAlpha (0.09f)); g.fillRect (sr);
                g.setColour (Pal::accent.withAlpha (0.45f)); g.drawRect (sr, 1.0f);
            }

    // ── the drop line (1.3.1: at the END marker: the crop plays into the drop)
    const float dropX = xAt (plan.markTo);
    g.setColour (Pal::accent);
    g.fillRect (dropX - 0.5f, rulerR.getBottom(), 1.5f, laneBot - rulerR.getBottom());

    // ── hits: height = level; brightness too. They light up as the playhead passes (smooth decay).
    {
        const auto nl = noteLens (plan.events);
        for (size_t ei = 0; ei < plan.events.size(); ++ei)
        {
            const auto& e = plan.events[ei];
            const float x = dispX (e.ppq);
            if (x < gx0 - 6.0f || x > inner.getRight() + 6.0f) continue;
            const auto lr = laneR[(size_t) juce::jlimit (0, numSlots - 1, e.slot)];
            const float lv = levelOf (e.gain);
            const float maxH = lr.getHeight() - 4.0f;
            const float h = juce::jmax (2.0f, maxH * (0.12f + 0.88f * lv));
            const bool plays = plan.plays (e.ppq);
            const bool sel = isSelected (e.slot, e.ppq);
            float glow = 0.0f;
            if (live && plays)   // the playhead (moved into this timeline) has just passed it
            {
                const double tShown = e.ppq >= plan.len - 1.0e-9 ? plan.markTo + (e.ppq - plan.len) : e.ppq;
                const double since = rel - (plan.len - plan.markTo) - tShown;
                if (since >= 0.0 && since < 0.6) { const float u = (float) (since / 0.6); glow = (1.0f - u) * (1.0f - u); }
            }
            auto c = slotColour (e.slot, rollSlot);
            if (e.flags & evFill) c = c.interpolatedWith (juce::Colours::white, 0.35f);   // 1.5: a BAR FILL hit
            if (pulseG > 0.0f && ((pulseMask >> e.slot) & 1)) glow = juce::jmax (glow, 0.6f * pulseG);
            float alpha = (0.45f + 0.55f * lv) * (plays ? 1.0f : 0.28f);
            if (e.flags & evGrace) alpha *= 0.6f;
            const float bottom = lr.getBottom() - 2.0f;
            if (e.flags & evReverse)
            {
                juce::Path ramp; ramp.startNewSubPath (x, bottom); ramp.lineTo (xAt (plan.len), lr.getY() + 3.0f); ramp.lineTo (xAt (plan.len), bottom); ramp.closeSubPath();
                g.setColour (c.withAlpha (0.35f * alpha)); g.fillPath (ramp);
            }
            const float span = dispX (e.ppq + nl[ei]) - x;
            const float w = juce::jmax (1.5f, span - (span > 8.0f ? 2.0f : 1.0f));   // from the line to (just before) the next hit
            const bool dense = selected.size() > 6;   // many selected: tint them (outlines would merge into a block)
            g.setColour (c.interpolatedWith (juce::Colours::white, juce::jmax (glow * 0.7f, sel && dense ? 0.75f : 0.0f)).withAlpha (juce::jmin (1.0f, alpha + glow * 0.5f + (sel ? 0.3f : 0.0f))));
            g.fillRect (juce::Rectangle<float> (x, bottom - h, w, h));
            if (glow > 0.0f) { g.setColour (juce::Colours::white.withAlpha (0.6f * glow)); g.fillRect (juce::Rectangle<float> (x, bottom - h, juce::jmin (w, 2.0f), h)); }
            if (sel && ! dense)
            {
                g.setColour (juce::Colours::white);
                g.drawRect (juce::Rectangle<float> (x - 1.5f, bottom - h - 1.5f, w + 3.0f, h + 3.0f), 1.0f);
            }
            else if (hover.zone == hit && hover.slot == e.slot && std::abs (hover.ppq - e.ppq) < keyTol)
            {
                g.setColour (juce::Colours::white.withAlpha (0.5f));
                g.drawRect (juce::Rectangle<float> (x - 1.5f, bottom - h - 1.5f, w + 3.0f, h + 3.0f), 1.0f);
            }
        }
    }
    // 1.5 per-hit TUNE: an edited lane whose hits have their own tuning shows it as a line (lane centre = 0, +-24 st)
    if (edits != nullptr)
        for (int s = 0; s < numSlots; ++s)
        {
            if (! edits->edited[(size_t) s]) continue;
            bool tuned = false;
            for (auto& h : edits->hits[(size_t) s]) tuned |= std::abs (h.semisOff) > 0.01f && ! (s == fill && rollVoice (plan.s) == fill);
            if (! tuned) continue;
            const auto lr = laneR[(size_t) s];
            juce::Path pth;
            bool started = false;
            for (auto& e : plan.events)
            {
                if (e.slot != s || (e.flags & evGrace)) continue;
                const float x = dispX (e.ppq), y = lr.getCentreY() - (lr.getHeight() * 0.45f) * juce::jlimit (-1.0f, 1.0f, e.semis / 24.0f);
                if (! started) { pth.startNewSubPath (x, y); started = true; } else pth.lineTo (x, y);
            }
            g.setColour (Pal::screen.withAlpha (0.85f));
            g.strokePath (pth, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (Pal::silk.withAlpha (0.95f));
            g.strokePath (pth, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setFont (Fonts::led (8.5f, 0.04f));
            g.drawText ("TUNE", juce::Rectangle<float> (gx1 - 40.0f, lr.getY() + 1.0f, 36.0f, 9.0f), juce::Justification::centredRight);
        }

    // where a click would add a hit
    if (hover.zone == lane && drag == dragNone && ! isLocked)
    {
        const auto lr = laneR[(size_t) hover.slot];
        const float x = xAt (snap (hover.ppq, gridQ()));
        g.setColour (Pal::accent.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (x - 1.0f, lr.getY() + 2.0f, 2.0f, lr.getHeight() - 4.0f));
    }
    // level readout while dragging a level
    if (drag == dragLevel && ! selected.empty())
        for (auto& e : plan.events)
            if (e.slot == selected.front().slot && std::abs (e.ppq - selected.front().ppq) < keyTol)
            {
                const auto lr = laneR[(size_t) e.slot];
                g.setFont (Fonts::led (11.0f, 0.04f));
                glowText (g, juce::String (juce::Decibels::gainToDecibels (e.gain, -60.0f), 1) + " DB",
                          { dispX (e.ppq) + 6.0f, lr.getY() - 2.0f, 70.0f, 13.0f }, juce::Justification::centredLeft, Pal::accent);
            }

    // ── 1.4 per-sound: muted lanes dim; a lane's own filter as a curve in the lane, its settings as a tag
    for (int s : laneOrder)
    {
        const auto lr = laneR[(size_t) s].withLeft (gx0);
        const auto& fx = es.fx[(size_t) s];
        if (! fx.audible) { g.setColour (Pal::screen.withAlpha (0.65f)); g.fillRect (lr); }
        juce::String tag;
        if (fx.filterType != 0)
        {
            const auto hz = [] (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, 1) + "K" : juce::String (juce::roundToInt (f)); };
            tag << (fx.filterType == 1 ? "LOW-PASS " : "LOW-CUT ")
                << (! fx.filterBuild ? hz (fx.cutoff) : fx.filterType == 1 ? hz (fx.cutoff) + " TO OPEN" : "OPEN TO " + hz (fx.cutoff)) << "  ";
            juce::Path c;   // cutoff over the roll, 20 Hz - 20 kHz on the lane's height
            for (int i = 0; i <= 60; ++i)
            {
                const double t = from + (to - from) * i / 60.0;
                double f = fx.cutoff;
                if (fx.filterBuild)
                {
                    const double tt = juce::jlimit (0.0, plan.len, t), x = tt / plan.len;
                    f = t >= plan.len ? (fx.filterType == 1 ? 20000.0 : 20.0)
                      : fx.filterType == 1 ? fx.cutoff * std::pow (20000.0 / fx.cutoff, std::pow (x, 1.15)) : 20.0 * std::pow (fx.cutoff / 20.0, std::pow (x, 1.6));
                }
                const float y = lr.getBottom() - 2.0f - (lr.getHeight() - 4.0f) * (float) (std::log (f / 20.0) / std::log (1000.0));
                if (i == 0) c.startNewSubPath (xAt (t), y); else c.lineTo (xAt (t), y);
            }
            {   // 1.5.1: shade what the filter takes away (low-pass: the top, high-pass: the bottom), so you SEE it work
                juce::Path cut (c);
                const float edgeY = fx.filterType == 1 ? lr.getY() : lr.getBottom();
                cut.lineTo (xAt (to), edgeY); cut.lineTo (xAt (from), edgeY); cut.closeSubPath();
                g.setColour (Pal::screen.withAlpha (0.55f)); g.fillPath (cut);
            }
            g.setColour (slotColour (s, rollSlot).withAlpha (0.9f));
            g.strokePath (c, juce::PathStrokeType (1.6f));
        }
        if (fx.pan > 0.001f) tag << "AUTO-PAN " << juce::roundToInt (fx.pan * 100.0f) << "%  ";
        if (fx.tune != 0.0f) tag << (fx.tune > 0 ? "+" : "") << juce::String (fx.tune, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") << " ST" << (fx.tuneBuild ? " BUILD" : "") << "  ";
        if (fx.drive > 0.0f) tag << "DRIVE " << juce::roundToInt (fx.drive * 100.0f) << "  ";
        if (fx.space != 0.0f) tag << "SPACE " << (fx.space > 0 ? "+" : "") << juce::roundToInt (fx.space * 100.0f);
        if (tag.isNotEmpty())
        {
            g.setFont (Fonts::led (8.5f, 0.04f));
            g.setColour (slotColour (s, rollSlot).withAlpha (0.8f));
            g.drawText (tag.trimEnd(), juce::Rectangle<float> (gx0 + 4.0f, lr.getY() + 1.0f, 360.0f, 9.0f), juce::Justification::centredLeft);
        }
    }

    // ── START / END markers (a CROP): the bars outside are kept, shown faintly; drag the markers back to get them back
    {
        const float xs = xAt (plan.markFrom), xe = dropX;
        g.setColour (Pal::screen.withAlpha (0.62f));
        if (xs > gx0 + 0.5f) g.fillRect (juce::Rectangle<float>::leftTopRightBottom (gx0, rulerR.getY() - 2.0f, xs, laneBot));
        if (plan.markTo < plan.len - 1.0e-9) g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xe + 3.0f, rulerR.getY() - 2.0f, xAt (plan.len + 0.5 * bpb) + 1.0f, laneBot));
        auto marker = [&] (float x, bool start, bool hot)
        {
            const auto c = (hot ? Pal::silk : Pal::accent).withAlpha (isLocked ? 0.5f : 1.0f);
            g.setColour (c.withAlpha (hot ? 0.9f : 0.55f));
            g.fillRect (x - (hot ? 1.0f : 0.5f), rulerR.getBottom(), hot ? 2.0f : 1.0f, laneBot - rulerR.getBottom());
            // a tab with its name: START reaches right of its line, END left of it (big grab areas)
            const auto tab = start ? juce::Rectangle<float> (x, rulerR.getY() - 2.0f, tabW, rulerR.getHeight() + 2.0f)
                                   : juce::Rectangle<float> (x - tabW, rulerR.getY() - 2.0f, tabW, rulerR.getHeight() + 2.0f);
            juce::Path p;
            p.addRoundedRectangle (tab.getX(), tab.getY(), tab.getWidth(), tab.getHeight(), 3.0f, 3.0f, ! start, start, ! start, start);
            g.setColour (c.withAlpha (hot ? 1.0f : 0.9f)); g.fillPath (p);
            g.setColour (Pal::screen);
            g.setFont (Fonts::led (9.5f, 0.08f));
            g.drawText (start ? "START" : "END", tab, juce::Justification::centred, false);
        };
        marker (xe, false, hover.zone == markerEnd || (drag == dragMarker && press.zone == markerEnd));
        marker (xs, true, hover.zone == markerStart || (drag == dragMarker && press.zone == markerStart));
        g.setFont (Fonts::silkBold (12.0f, 0.12f));
        glowText (g, atBarMode ? "DROP " + juce::String (dropBar) : juce::String ("DROP"), { xe + 5.0f, rulerR.getY() - 2.0f, 80.0f, 14.0f }, juce::Justification::centredLeft, Pal::accent);
    }

    // ── a box being dragged
    if (drag == dragBox)
    {
        const auto box = juce::Rectangle<float> (juce::Point<float> (xAt (boxAT), boxAY), boxB);
        g.setColour (Pal::accent.withAlpha (0.08f)); g.fillRect (box);
        g.setColour (Pal::accent.withAlpha (0.6f)); g.drawRect (box, 1.0f);
    }

    // ── the playhead
    const double relShown = rel - (plan.len - plan.markTo);   // play time -> this timeline (the crop plays into the drop)
    if (live && relShown >= from && relShown <= to)
    {
        const float x = xAt (relShown);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (x - 0.75f, rulerR.getY(), 1.5f, laneBot - rulerR.getY());
    }
    g.restoreState();
}

// ── 1.5: knob dice, icon keys, the RANDOM row, the PRESETS browser ──────────────
void LockSlider::paint (juce::Graphics& g)
{
    juce::Slider::paint (g);
    if (onRandom && (showDice || isMouseOverOrDragging (true)))
    {
        const auto d = diceRect();
        g.setColour (Pal::screen.withAlpha (0.85f));
        g.fillRoundedRectangle (d.expanded (1.5f), 3.0f);
        dice (g, d.reduced (1.0f), (randomLocked && randomLocked()) ? Pal::silkLo : Pal::accent, 1.0f);
    }
}

void IconKey::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (on ? Pal::accent.withAlpha (0.22f) : juce::Colour (0xff222326).brighter (over ? 0.15f : 0.0f).darker (down ? 0.2f : 0.0f));
    g.fillRoundedRectangle (r, 3.0f);
    const auto c = lockedUpgrade ? Pal::silkLo.withAlpha (0.5f) : on ? Pal::accent : Pal::silkMid.withAlpha (over ? 1.0f : 0.75f);
    const float sz = juce::jmin (r.getWidth(), r.getHeight()) - 6.0f;
    if (icon == powerIcon)
    {   // 1.5.1: a real power button: lit solid when ON
        if (on && ! lockedUpgrade) { g.setColour (Pal::accent); g.fillRoundedRectangle (r, juce::jmin (r.getWidth(), r.getHeight()) * 0.5f); }
        const auto pr = r.withSizeKeepingCentre (sz * 0.72f, sz * 0.72f);
        juce::Path arc;
        arc.addCentredArc (pr.getCentreX(), pr.getCentreY() + 0.5f, pr.getWidth() * 0.5f, pr.getHeight() * 0.5f, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
        g.setColour (on && ! lockedUpgrade ? Pal::screen : c);
        g.strokePath (arc, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (pr.getCentreX(), pr.getY() - 1.0f, pr.getCentreX(), pr.getCentreY(), 1.7f);
        return;
    }
    if (icon == leftIcon || icon == rightIcon)
    {   // 1.5.1: the sample arrows: a key with a bold accent chevron
        g.setColour (juce::Colour (0xff2a2b2f).brighter (over ? 0.12f : 0.0f).darker (down ? 0.25f : 0.0f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        const float h = r.getHeight() * 0.42f, w = h * 0.55f, cx = r.getCentreX() + (icon == leftIcon ? -1.0f : 1.0f), cy = r.getCentreY();
        juce::Path p;
        if (icon == leftIcon) { p.startNewSubPath (cx + w * 0.5f, cy - h * 0.5f); p.lineTo (cx - w * 0.5f, cy); p.lineTo (cx + w * 0.5f, cy + h * 0.5f); }
        else                  { p.startNewSubPath (cx - w * 0.5f, cy - h * 0.5f); p.lineTo (cx + w * 0.5f, cy); p.lineTo (cx - w * 0.5f, cy + h * 0.5f); }
        g.setColour (lockedUpgrade ? Pal::silkLo.withAlpha (0.5f) : Pal::accent.brighter (over ? 0.2f : 0.0f));
        g.strokePath (p, juce::PathStrokeType (3.2f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        return;
    }
    if (icon == diceIcon) dice (g, r.withSizeKeepingCentre (sz, sz), c, 1.0f);
    else padlock (g, r.withSizeKeepingCentre (sz * 0.75f, sz), c, ! on);
}

juce::Rectangle<float> RandomBar::chipRect (int part) const
{
    for (size_t i = 0; i < parts.size(); ++i)
        if (parts[i] == part) return { (float) getWidth() - (float) (parts.size() - i) * 100.0f + 6.0f, 1.0f, 94.0f, (float) getHeight() - 2.0f };
    return {};
}

void RandomBar::pulse (int part)
{
    if (part >= 0 && part < roll::rnd::numParts) pulseAt[(size_t) part] = juce::Time::getMillisecondCounterHiRes();
    repaint();
}

bool RandomBar::animating() const
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (auto t : pulseAt) if (now - t < 700.0) return true;
    return false;
}

void RandomBar::paint (juce::Graphics& g)
{
    using namespace roll::rnd;
    auto& p = ed.proc;
    const bool rl = ! p.canRandom();
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (int part : parts)
    {
        const auto c = chipRect (part);
        const bool kept = p.isPartLocked (part), hot = hover == part;
        const double u = (now - pulseAt[(size_t) part]) / 650.0;
        const float glow = u >= 0.0 && u < 1.0 ? (float) ((1.0 - u) * (1.0 - u)) : 0.0f;
        drawScreen (g, c, 4.0f);
        if (glow > 0.0f) { g.setColour (Pal::accent.withAlpha (0.25f * glow)); g.fillRoundedRectangle (c, 4.0f); }
        g.setColour (kept ? Pal::accent.withAlpha (0.9f) : Pal::accent.withAlpha (hot ? 0.5f : 0.14f));
        g.drawRoundedRectangle (c.reduced (0.5f), 4.0f, kept ? 1.5f : 1.0f);
        padlock (g, lockRect (part), kept ? Pal::accent : Pal::silkLo.withAlpha (hot ? 0.9f : 0.5f), ! kept);
        g.setFont (Fonts::led (10.0f, 0.04f));
        const auto nameR = c.withTrimmedLeft (20.0f).withTrimmedRight (21.0f);
        if (kept || rl) { g.setColour (Pal::silkLo); g.drawFittedText (chipNames[part], nameR.toNearestInt(), juce::Justification::centred, 1, 0.8f); }
        else glowText (g, chipNames[part], nameR, juce::Justification::centred, Pal::accent.withAlpha (hot ? 1.0f : 0.85f));
        dice (g, diceRect (part), kept || rl ? Pal::silkLo.withAlpha (0.5f) : (hot ? Pal::accent : Pal::silkMid), 1.1f);
    }
}

void RandomBar::mouseMove (const juce::MouseEvent& e)
{
    using namespace roll::rnd;
    int h = -1;
    for (int part : parts) if (chipRect (part).contains (e.position)) h = part;
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (h >= 0)
        setTooltip (lockRect (h).expanded (3.0f).contains (e.position)
                        ? juce::String ("LOCK ") + partNames[h] + ": RANDOM and NEW ROLL leave it alone"
                        : juce::String ("RANDOM ") + partNames[h] + ": " + partTips[h] + ".");
    else setTooltip ({});
}

void RandomBar::mouseDown (const juce::MouseEvent& e)
{
    for (int part : parts)
    {
        if (! chipRect (part).contains (e.position)) continue;
        if (lockRect (part).expanded (3.0f).contains (e.position)) ed.togglePartLock (part);
        else ed.doRandom (part, e.mods.isShiftDown());
        return;
    }
}

// ── 1.5.1 ROLL SPEED display ──────────────────────────────────────────────────
void RateScope::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawScreen (g, r, 4.0f);
    const auto& pl = ed.proc.uiPlan();
    const int voice = roll::rollVoice (pl.s);
    std::vector<std::pair<double, float>> hits;   // ppq, gain
    for (auto& e : pl.events)
        if (e.slot == voice && (e.flags & roll::evRoll) && ! (e.flags & (roll::evLayer | roll::evFill | roll::evGrace | roll::evReverse)))
            hits.push_back ({ e.ppq, e.gain });
    const auto plot = r.reduced (6.0f, 4.0f).withTrimmedTop (12.0f);
    const double t0 = pl.markFrom, t1 = juce::jmax (t0 + 1.0e-3, pl.markTo);
    auto xOf = [&] (double t) { return plot.getX() + plot.getWidth() * (float) juce::jlimit (0.0, 1.0, (t - t0) / (t1 - t0)); };
    auto yOfDen = [&] (double den) { return plot.getBottom() - plot.getHeight() * (float) juce::jlimit (0.0, 1.0, (std::log2 (den) - 2.0) / 4.0); };   // 1/4 .. 1/64
    g.setFont (Fonts::led (8.0f, 0.02f));
    for (int d : { 8, 16, 32, 64 })
    {
        const float y = yOfDen (d);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (plot.getX(), y, plot.getWidth(), 1.0f);
    }
    // each hit's level, faint, under the line (VELOCITY)
    for (auto& [t, gn] : hits)
    {
        if (t < t0 || t > t1) continue;
        const float lv = levelOf (gn), x = xOf (t);
        g.setColour (Pal::accent.withAlpha (0.10f + 0.22f * lv));
        g.fillRect (x, plot.getBottom() - plot.getHeight() * 0.55f * lv, 1.0f, plot.getHeight() * 0.55f * lv);
    }
    // the speed: the gap to the next hit, as a note value
    juce::Path p; bool started = false; double firstDen = 0.0, lastDen = 0.0;
    for (size_t i = 0; i + 1 < hits.size(); ++i)
    {
        const double t = hits[i].first, gap = hits[i + 1].first - t;
        if (gap <= 1.0e-4 || t < t0 - 1.0e-6 || t >= t1) continue;
        const double den = 4.0 / gap;
        const float x = xOf (t), x2 = xOf (hits[i + 1].first), y = yOfDen (den);
        if (! started) { p.startNewSubPath (x, y); started = true; firstDen = den; } else p.lineTo (x, y);
        p.lineTo (x2, y);
        lastDen = den;
    }
    if (started)
    {
        juce::Path fill (p); fill.lineTo (plot.getRight(), plot.getBottom()); fill.lineTo (plot.getX(), plot.getBottom()); fill.closeSubPath();
        g.setColour (Pal::accent.withAlpha (0.10f)); g.fillPath (fill);
        g.setColour (Pal::accent); g.strokePath (p, juce::PathStrokeType (1.8f));
    }
    auto noteName = [] (double den)
    {
        const int d = (int) std::lround (den);
        for (int n : { 4, 8, 16, 32, 64 }) if (std::abs (den - n) < 0.6) return "1/" + juce::String (n);
        for (int n : { 6, 12, 24, 48 }) if (std::abs (den - n) < 0.6) return "1/" + juce::String (n * 2 / 3) + "T";
        return "1/" + juce::String (d);
    };
    g.setFont (Fonts::led (9.0f, 0.04f));
    g.setColour (Pal::silkMid);
    g.drawText ("ROLL SPEED", r.reduced (6.0f, 2.0f).withHeight (11.0f), juce::Justification::centredLeft);
    if (started) glowText (g, noteName (firstDen) + juce::String (juce::CharPointer_UTF8 (" \xe2\x86\x92 ")) + noteName (lastDen), r.reduced (6.0f, 2.0f).withHeight (11.0f), juce::Justification::centredRight, Pal::accent);
}

// ── 1.5.1 FILTER SCOPE ────────────────────────────────────────────────────────
bool FilterScope::animating() const
{
    if (! query) return false;
    const auto in = query();
    return in.type != 0 && in.moves;
}

void FilterScope::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawScreen (g, r, 4.0f);
    if (! query) return;
    const auto in = query();
    const auto plot = r.reduced (4.0f, 4.0f).withTrimmedTop (11.0f);
    auto xOfHz = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0)); };
    auto yOfDb = [&] (double db) { return plot.getY() + plot.getHeight() * (float) juce::jlimit (0.0, 1.0, (6.0 - db) / 42.0); };   // +6 .. -36 dB
    // grid: 100 Hz, 1 kHz, 10 kHz + 0 dB
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    for (double f : { 100.0, 1000.0, 10000.0 }) g.fillRect (xOfHz (f), plot.getY(), 1.0f, plot.getHeight());
    g.fillRect (plot.getX(), yOfDb (0.0), plot.getWidth(), 1.0f);
    g.setFont (Fonts::led (8.0f, 0.02f));
    g.setColour (Pal::silkLo.withAlpha (0.7f));
    g.drawText ("100", juce::Rectangle<float> (xOfHz (100.0) + 2.0f, plot.getBottom() - 9.0f, 24.0f, 9.0f), juce::Justification::centredLeft);
    g.drawText ("1K", juce::Rectangle<float> (xOfHz (1000.0) + 2.0f, plot.getBottom() - 9.0f, 24.0f, 9.0f), juce::Justification::centredLeft);
    g.drawText ("10K", juce::Rectangle<float> (xOfHz (10000.0) + 2.0f, plot.getBottom() - 9.0f, 24.0f, 9.0f), juce::Justification::centredLeft);

    const auto hzStr = [] (float f) { return f >= 19500.0f ? juce::String ("OPEN") : f <= 21.0f ? juce::String ("OPEN") : f >= 1000.0f ? juce::String (f / 1000.0f, 1) + "K" : juce::String (juce::roundToInt (f)); };
    g.setFont (Fonts::led (9.0f, 0.04f));
    if (in.type == 0 || ! in.hzAt)
    {
        g.setColour (Pal::silkLo);
        g.fillRect (plot.getX(), yOfDb (0.0), plot.getWidth(), 1.5f);
        g.drawText (in.title + "  OFF", r.reduced (6.0f, 2.0f).withHeight (11.0f), juce::Justification::centredLeft);
        return;
    }
    // where it is now: at the line (playhead, or the mouse over the lanes), else at the start. No sweep of its own.
    double x = 0.0;
    if (in.liveX >= 0.0) x = juce::jlimit (0.0, 1.0, in.liveX);
    const float fNow = in.hzAt (x), fEnd = in.hzAt (1.0), fStart = in.hzAt (0.0);
    auto curve = [&] (float fc)
    {
        juce::Path p;
        for (int i = 0; i <= 80; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 80.0), w = f / juce::jmax (10.0, (double) fc);
            const double m2 = 1.0 / ((1.0 - w * w) * (1.0 - w * w) + 2.0 * w * w);   // Q 0.707
            double mag2 = in.type == 1 ? m2 : m2 * w * w * w * w;
            double db = 10.0 * std::log10 (juce::jmax (1.0e-9, mag2)) * in.stages;
            const float px = plot.getX() + plot.getWidth() * i / 80.0f, py = yOfDb (db);
            if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        return p;
    };
    if (in.moves && std::abs (fEnd - fNow) > 1.0f)
    {   // the ghost: where it ends up at the drop
        juce::Path ghost; const float dl[] = { 3.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (ghost, curve (fEnd), dl, 2);
        g.setColour (in.colour.withAlpha (0.35f)); g.fillPath (ghost);
    }
    auto p = curve (fNow);
    juce::Path fill (p); fill.lineTo (plot.getRight(), plot.getBottom()); fill.lineTo (plot.getX(), plot.getBottom()); fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (in.colour.withAlpha (0.35f), 0, plot.getY(), in.colour.withAlpha (0.04f), 0, plot.getBottom(), false));
    g.fillPath (fill);
    g.setColour (in.colour);
    g.strokePath (p, juce::PathStrokeType (1.8f));
    // the cutoff point
    const float cx = juce::jlimit (plot.getX(), plot.getRight(), xOfHz (juce::jlimit (20.0f, 20000.0f, fNow)));
    g.fillEllipse (cx - 3.0f, yOfDb (-3.0 * in.stages) - 3.0f, 6.0f, 6.0f);
    // title + what it does, in words
    juce::String what = in.moves ? hzStr (fStart) + juce::String (juce::CharPointer_UTF8 (" \xe2\x86\x92 ")) + hzStr (fEnd) : hzStr (fNow);
    g.setColour (Pal::silkMid);
    g.drawText (in.title, r.reduced (6.0f, 2.0f).withHeight (11.0f), juce::Justification::centredLeft);
    glowText (g, what, r.reduced (6.0f, 2.0f).withHeight (11.0f), juce::Justification::centredRight, in.colour);
}

// ── 1.5.1 HISTORY strip ───────────────────────────────────────────────────────
juce::Rectangle<float> HistoryStrip::cellRect (int i) const
{
    const float labelW = 72.0f, gap = 6.0f, n = (float) AutoRollAudioProcessor::historyMax;
    const float w = ((float) getWidth() - labelW - gap * (n - 1.0f)) / n;
    return { labelW + i * (w + gap), 2.0f, w, (float) getHeight() - 4.0f };
}

void HistoryStrip::paint (juce::Graphics& g)
{
    auto& p = ed.proc;
    g.setFont (Fonts::silkBold (13.0f, 0.26f));
    g.setColour (Pal::silkMid);
    g.drawText ("HISTORY", juce::Rectangle<float> (0.0f, 0.0f, 70.0f, (float) getHeight()), juce::Justification::centredLeft);
    const int n = p.historySize(), cur = p.historyCurrent();
    const int rollSlot = roll::rollVoice (p.uiPlan().s);
    for (int i = 0; i < AutoRollAudioProcessor::historyMax; ++i)
    {
        const auto c = cellRect (i);
        if (i >= n)
        {
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawRoundedRectangle (c.reduced (0.5f), 4.0f, 1.0f);
            continue;
        }
        drawScreen (g, c, 4.0f);
        const auto in = c.reduced (5.0f, 4.0f);
        const float rowH = in.getHeight() / 5.0f;
        for (auto& h : p.historyThumb (i))
        {
            int row = 0;
            for (int k = 0; k < 5; ++k) if (laneOrder[k] == h.slot) row = k;
            const float lv = levelOf (h.gain);
            g.setColour (slotColour (h.slot, rollSlot).withAlpha ((i == cur || i == hover ? 0.5f : 0.3f) + 0.5f * lv));
            g.fillRect (in.getX() + h.x * in.getWidth(), in.getY() + row * rowH + rowH * (1.0f - (0.3f + 0.7f * lv)), 1.0f, rowH * (0.3f + 0.7f * lv));
        }
        if (i == cur)
        {
            g.setColour (Pal::accent);
            g.drawRoundedRectangle (c.reduced (0.5f), 4.0f, 1.6f);
        }
        else if (i == hover)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawRoundedRectangle (c.reduced (0.5f), 4.0f, 1.0f);
        }
    }
    if (n == 0)
    {
        g.setFont (Fonts::silkMed (11.5f, 0.06f));
        g.setColour (Pal::silkLo);
        g.drawText ("EVERY RANDOM / NEW ROLL LANDS HERE. CLICK ONE TO GO BACK TO IT.", cellRect (0).withRight (cellRect (AutoRollAudioProcessor::historyMax - 1).getRight()), juce::Justification::centred);
    }
}

void HistoryStrip::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i < ed.proc.historySize(); ++i) if (cellRect (i).contains (e.position)) h = i;
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (h >= 0 ? (h == ed.proc.historyCurrent() ? "THIS IS WHAT YOU HEAR NOW" : "CLICK: BACK TO THIS ROLL (CMD+Z UNDOES IT)") : "");
}

void HistoryStrip::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < ed.proc.historySize(); ++i)
        if (cellRect (i).contains (e.position)) { ed.jumpHistory (i); return; }
}

void AutoRollAudioProcessorEditor::jumpHistory (int i)
{
    if (proc.jumpToHistory (i))
    {
        flash ("BACK TO THAT ROLL. CMD+Z UNDOES IT");
        timeline.pulseLanes (0x3fu);
    }
    timeline.clearSelection();
    refreshAll();
    historyStrip.repaint();
}

PresetBrowser::PresetBrowser (AutoRollAudioProcessorEditor& e) : ed (e)
{
    addAndMakeVisible (nameBox);
    addAndMakeVisible (saveKey);
    nameBox.setFont (Fonts::led (14.0f, 0.06f));
    nameBox.setTextToShowWhenEmpty ("NAME YOUR ROLL", Pal::silkLo);
    nameBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b0c0e));
    nameBox.setColour (juce::TextEditor::textColourId, Pal::accent);
    nameBox.setColour (juce::TextEditor::outlineColourId, Pal::accent.withAlpha (0.35f));
    nameBox.setColour (juce::TextEditor::focusedOutlineColourId, Pal::accent.withAlpha (0.8f));
    nameBox.setColour (juce::TextEditor::highlightColourId, Pal::accent.withAlpha (0.25f));
    nameBox.setColour (juce::CaretComponent::caretColourId, Pal::accent);
    nameBox.setIndents (10, 7);
    nameBox.setInputRestrictions (40);
    nameBox.onReturnKey = [this] { saveMine(); };
    saveKey.setTooltip ("Saves this whole roll (dials, sounds, edited hits) as one of MY PRESETS. Same name = saved over.");
    saveKey.onClick = [this] { saveMine(); };
}

juce::Rectangle<float> PresetBrowser::mineArea() const
{
    // the four middle columns (GARAGE .. BREAKS), from under their last preset to the bottom
    const int ng = numGroups + 1;
    const float pad = 16.0f, gap = 10.0f;
    const float colW = ((float) getWidth() - 2 * pad - gap * (ng - 1)) / ng;
    float top = 58.0f;
    for (int i = 0; i < numPresets(); ++i)
    {
        const int c = presets()[(size_t) i].group;
        if (c >= 1 && c <= 4) top = juce::jmax (top, itemRect (i).getBottom());
    }
    const float x0 = pad + colW + gap;
    return { x0, top + 16.0f, 4.0f * colW + 3.0f * gap, (float) getHeight() - top - 28.0f };
}

juce::Rectangle<float> PresetBrowser::mineRect (int k) const
{
    const auto a = mineArea();
    const float gap = 10.0f, colW = (a.getWidth() - 3.0f * gap) / 4.0f;
    return { a.getX() + (float) (k % 4) * (colW + gap), a.getY() + 62.0f + (float) (k / 4) * 38.0f, colW, 34.0f };
}

juce::Rectangle<float> PresetBrowser::pageRect (int dir) const
{
    const auto a = mineArea();
    return { a.getRight() - (dir < 0 ? 72.0f : 34.0f), a.getY() + 22.0f, 34.0f, 32.0f };
}

void PresetBrowser::resized()
{
    const auto a = mineArea();
    const float gap = 10.0f, colW = (a.getWidth() - 3.0f * gap) / 4.0f;
    nameBox.setBounds (juce::Rectangle<float> (a.getX(), a.getY() + 22.0f, 2.0f * colW + gap, 32.0f).toNearestInt());
    saveKey.setBounds (juce::Rectangle<float> (a.getX() + 2.0f * (colW + gap), a.getY() + 22.0f, colW * 0.7f, 32.0f).toNearestInt());
}

void PresetBrowser::refreshMine()
{
    mine = AutoRollAudioProcessor::userPresets();
    page = juce::jlimit (0, pages() - 1, page);
    repaint();
}

void PresetBrowser::saveMine()
{
    auto name = nameBox.getText().trim().toUpperCase();
    if (name.isEmpty())
    {   // no name typed: the style's name and the next free number
        const int st = juce::jlimit (0, numStyles - 1, (int) std::lround (ed.proc.param ("style")));
        for (int n = 1; n < 1000; ++n)
        {
            name = juce::String (styles[st].name).replace ("/", "-") + " " + juce::String (n);
            if (! AutoRollAudioProcessor::userPresetFolder().getChildFile (juce::File::createLegalFileName (name) + ".autoroll").exists()) break;
        }
    }
    const bool existed = AutoRollAudioProcessor::userPresetFolder().getChildFile (juce::File::createLegalFileName (name) + ".autoroll").exists();
    if (! ed.proc.saveUserPreset (name)) { ed.flash ("COULDN'T SAVE THE PRESET", true); return; }
    nameBox.clear();
    refreshMine();
    for (int i = 0; i < mine.size(); ++i) if (mine[i].getFileNameWithoutExtension() == ed.proc.currentUserPreset()) page = i / perPage;
    ed.flash ((existed ? "SAVED OVER " : "SAVED ") + ed.proc.currentUserPreset() + " IN MY PRESETS");
    repaint();
}

juce::Rectangle<float> PresetBrowser::itemRect (int preset) const
{
    const int ng = numGroups + 1;
    const float pad = 16.0f, gap = 10.0f, top = 58.0f, rowH = 46.0f;
    const float colW = ((float) getWidth() - 2 * pad - gap * (ng - 1)) / ng;
    const auto& ps = presets();
    const int c = ps[(size_t) preset].group;
    int row = 0;
    for (int i = 0; i < preset; ++i) if (ps[(size_t) i].group == c) ++row;
    return { pad + c * (colW + gap), top + row * (rowH + 4.0f), colW, rowH };
}

int PresetBrowser::itemAt (juce::Point<float> p) const
{
    if (closeRect().contains (p)) return -1;
    for (int i = 0; i < numPresets(); ++i) if (itemRect (i).contains (p)) return i;
    if (pages() > 1) { if (pageRect (-1).contains (p)) return 3000; if (pageRect (1).contains (p)) return 3001; }
    for (int k = 0; k < perPage && page * perPage + k < mine.size(); ++k)
    {
        if (mineDelRect (k).expanded (2.0f).contains (p)) return 2000 + k;
        if (mineRect (k).contains (p)) return 1000 + k;
    }
    return -2;
}

void PresetBrowser::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0, 4.0f), 6.0f);
    drawScreen (g, r);
    g.setColour (Pal::accent.withAlpha (0.4f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    const bool u = ed.u();
    const int cur = ed.proc.currentPreset();
    g.setFont (Fonts::led (13.0f, 0.14f));
    glowText (g, "PRESETS", { 16.0f, 12.0f, 120.0f, 18.0f }, juce::Justification::centredLeft, Pal::accent);
    g.setFont (Fonts::silkMed (12.0f, 0.06f));
    g.setColour (Pal::silkLo);
    g.drawText (u ? "A steady roll with bar fills, or one of your 6 reference rolls. One UNDO step; every hit, dial and sound stays editable."
                  : "Free: GROOVE HOLD, FLAM TURNAROUND, TRIPLET TAG. The other 19 are in the upgrade.",
                juce::Rectangle<float> (110.0f, 12.0f, r.getWidth() - 240.0f, 18.0f), juce::Justification::centredLeft);
    {
        const auto cr = closeRect();
        const bool hot = hover == -1;
        g.setColour (Pal::accent.withAlpha (hot ? 0.16f : 0.06f));
        g.fillRoundedRectangle (cr, cr.getHeight() * 0.5f);
        g.setColour (Pal::accent.withAlpha (hot ? 0.8f : 0.35f));
        g.drawRoundedRectangle (cr.reduced (0.5f), cr.getHeight() * 0.5f, 1.0f);
        g.setFont (Fonts::silkBold (12.0f, 0.2f));
        g.setColour (hot ? Pal::accent : Pal::silkMid);
        g.drawText ("CLOSE", cr, juce::Justification::centred);
    }
    const auto& ps = presets();
    for (int c = 0; c <= numGroups; ++c)
    {
        int first = 0;
        while (first < numPresets() && ps[(size_t) first].group != c) ++first;
        if (first >= numPresets()) continue;
        const auto ir = itemRect (first);
        g.setFont (Fonts::silkBold (13.0f, 0.22f));
        g.setColour (c == groupRefs ? Pal::accent.withAlpha (0.8f) : Pal::silkMid);
        g.drawText (presetGroupNames[c], juce::Rectangle<float> (ir.getX() + 2.0f, 38.0f, ir.getWidth(), 16.0f), juce::Justification::centredLeft);
    }
    for (int i = 0; i < numPresets(); ++i)
    {
        const auto ir = itemRect (i);
        const bool on = i == cur, hot = i == hover, locked = ! ed.proc.presetAllowed (i);
        g.setColour (Pal::accent.withAlpha (on ? 0.22f : (hot ? 0.12f : 0.05f)));
        g.fillRoundedRectangle (ir, 4.0f);
        g.setColour (Pal::accent.withAlpha (on ? 0.9f : (hot ? 0.6f : 0.18f)));
        g.drawRoundedRectangle (ir.reduced (0.5f), 4.0f, 1.0f);
        auto t = ir.reduced (9.0f, 4.0f);
        const auto col = locked ? Pal::silkLo : (on || hot ? Pal::accent : Pal::accent.withAlpha (0.85f));
        g.setFont (Fonts::led (12.5f, 0.05f));
        const auto nameRow = t.removeFromTop (16.0f);
        glowText (g, ps[(size_t) i].name, nameRow, juce::Justification::centredLeft, col);
        if (locked) padlock (g, { nameRow.getRight() - 9.0f, nameRow.getY() + 2.0f, 9.0f, 11.0f }, Pal::silkLo);
        else if (ps[(size_t) i].free && ! u) { g.setFont (Fonts::led (8.5f, 0.1f)); g.setColour (Pal::accent); g.drawText ("FREE", nameRow, juce::Justification::centredRight); }
        g.setFont (Fonts::silkMed (10.5f, 0.02f));
        g.setColour ((locked ? Pal::silkLo : Pal::silkMid).withAlpha (0.9f));
        g.drawFittedText (ps[(size_t) i].line, t.toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
    }

    // ── 1.5.1 MY PRESETS ──
    const auto a = mineArea();
    g.setFont (Fonts::silkBold (13.0f, 0.22f));
    g.setColour (Pal::accent.withAlpha (0.8f));
    g.drawText ("MY PRESETS", juce::Rectangle<float> (a.getX() + 2.0f, a.getY(), 200.0f, 16.0f), juce::Justification::centredLeft);
    g.setFont (Fonts::silkMed (10.5f, 0.04f));
    g.setColour (Pal::silkLo);
    g.drawText ("MUSIC / 99HERTZ / AUTOROLL / PRESETS", juce::Rectangle<float> (a.getX() + 130.0f, a.getY(), a.getWidth() - 130.0f, 16.0f), juce::Justification::centredRight);
    g.setColour (Pal::accent.withAlpha (0.18f));
    g.fillRect (a.getX(), a.getY() - 8.0f, a.getWidth(), 1.0f);
    if (pages() > 1)
        for (int dir : { -1, 1 })
        {
            const auto pr = pageRect (dir);
            const bool can = dir < 0 ? page > 0 : page < pages() - 1, hot = hover == (dir < 0 ? 3000 : 3001);
            g.setColour (Pal::accent.withAlpha (hot && can ? 0.16f : 0.06f));
            g.fillRoundedRectangle (pr, 4.0f);
            g.setColour (Pal::accent.withAlpha (can ? (hot ? 0.8f : 0.4f) : 0.12f));
            g.drawRoundedRectangle (pr.reduced (0.5f), 4.0f, 1.0f);
            juce::Path ch;
            const float cx = pr.getCentreX(), cy = pr.getCentreY(), w = 4.5f * (float) dir;
            ch.startNewSubPath (cx - w, cy - 7.0f); ch.lineTo (cx + w, cy); ch.lineTo (cx - w, cy + 7.0f);
            g.strokePath (ch, juce::PathStrokeType (2.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        }
    if (mine.isEmpty())
    {
        g.setFont (Fonts::led (12.0f, 0.06f));
        g.setColour (Pal::silkLo);
        g.drawText ("NOTHING SAVED YET", mineRect (0).withWidth (a.getWidth()), juce::Justification::centredLeft);
        return;
    }
    const auto curMine = ed.proc.currentUserPreset();
    for (int k = 0; k < perPage && page * perPage + k < mine.size(); ++k)
    {
        const auto ir = mineRect (k);
        const auto nm = mine[page * perPage + k].getFileNameWithoutExtension();
        const bool on = nm == curMine, hot = hover == 1000 + k || hover == 2000 + k;
        g.setColour (Pal::accent.withAlpha (on ? 0.22f : (hot ? 0.12f : 0.05f)));
        g.fillRoundedRectangle (ir, 4.0f);
        g.setColour (Pal::accent.withAlpha (on ? 0.9f : (hot ? 0.6f : 0.18f)));
        g.drawRoundedRectangle (ir.reduced (0.5f), 4.0f, 1.0f);
        const auto nr = ir.reduced (9.0f, 0.0f).withTrimmedRight (26.0f);
        float fs = 12.5f;   // long names shrink to fit (down to 9 pt), then cut
        while (fs > 9.0f && juce::GlyphArrangement::getStringWidth (Fonts::led (fs, 0.05f), nm) > nr.getWidth()) fs -= 0.5f;
        g.setFont (Fonts::led (fs, 0.05f));
        glowText (g, nm, nr, juce::Justification::centredLeft, on || hot ? Pal::accent : Pal::accent.withAlpha (0.85f));
        const auto dr = mineDelRect (k);   // × : always visible
        const bool dhot = hover == 2000 + k;
        g.setColour (juce::Colours::white.withAlpha (dhot ? 0.12f : 0.04f));
        g.fillRoundedRectangle (dr, 3.0f);
        g.setColour (dhot ? juce::Colour (0xffff6b6b) : Pal::silkLo);
        const auto c = dr.getCentre();
        g.drawLine (c.x - 4.0f, c.y - 4.0f, c.x + 4.0f, c.y + 4.0f, 1.6f);
        g.drawLine (c.x - 4.0f, c.y + 4.0f, c.x + 4.0f, c.y - 4.0f, 1.6f);
    }
}

void PresetBrowser::mouseMove (const juce::MouseEvent& e)
{
    const int h = itemAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= -1 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (h >= 2000 && h < 3000 ? juce::String ("Delete (moves it to the Trash)")
              : h >= 1000 && h < 2000 ? juce::String ("Load ") + mine[page * perPage + (h - 1000)].getFileNameWithoutExtension()
              : h >= 0 && h < numPresets() ? juce::String (presets()[(size_t) h].line) + " (" + juce::String (juce::roundToInt (presets()[(size_t) h].bpm)) + " BPM)" : juce::String());
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    const int h = itemAt (e.position);
    if (h == -1) { if (onClose) onClose(); return; }
    if (h == 3000 || h == 3001) { page = juce::jlimit (0, pages() - 1, page + (h == 3001 ? 1 : -1)); repaint(); return; }
    if (h >= 2000)
    {   // ×: to the Trash (it can come back from there)
        const auto f = mine[page * perPage + (h - 2000)];
        if (f.moveToTrash()) ed.flash ("MOVED " + f.getFileNameWithoutExtension() + " TO THE TRASH");
        refreshMine();
        return;
    }
    if (h >= 1000)
    {
        const auto f = mine[page * perPage + (h - 1000)];
        if (! ed.proc.loadUserPreset (f)) { ed.flash ("COULDN'T OPEN " + f.getFileNameWithoutExtension(), true); return; }
        ed.notes().clearSelection();
        ed.flash ("MY PRESET " + f.getFileNameWithoutExtension() + ". CMD+Z UNDOES");
        ed.notes().pulseLanes (0x3fu);
        ed.showPresets (false);
        ed.refreshAll();
        return;
    }
    if (h >= 0 && onPick) onPick (h);
}

// ── Slot strips ──────────────────────────────────────────────────────────────
SlotStrip::SlotStrip (AutoRollAudioProcessorEditor& e, int s) : slot (s), ed (e)
{
    for (auto* b : { &key, &modeKey, &prevKey, &nextKey, &similarKey, &muteKey, &soloKey }) addAndMakeVisible (b);
    addAndMakeVisible (soundDice); addAndMakeVisible (soundLock);
    addAndMakeVisible (powerKey);
    powerKey.onClick = [this]
    {
        auto& p = ed.proc;
        if (slot == snare) { p.previewSlot (snare); return; }   // the roll's own sound: always on
        if (! ar::gate::extras (ed.u())) { ed.openPro ("CLAP, CRASH, KICK AND FILLS ARE IN THE UPGRADE"); return; }
        if (slot == clap)  p.setParam ("clap", p.param ("clap") > 0.5f ? 0.0f : 1.0f);
        if (slot == crash) p.setParam ("crash", p.param ("crash") > 0.5f ? 0.0f : 1.0f);
        if (slot == kick)
        {
            const int k = (int) std::lround (p.param ("kick"));
            if (k != kickOff) { lastKick = k; p.setParam ("kick", (float) kickOff); } else p.setParam ("kick", (float) lastKick);
        }
        if (slot == fill)
        {
            const int f = (int) std::lround (p.param ("fill"));
            if (f != fillNone) { lastFill = f; p.setParam ("fill", (float) fillNone); } else p.setParam ("fill", (float) lastFill);
        }
        ed.refreshAll();
    };
    soundDice.setTooltip ("RANDOM sound for this slot, one that fits the style (SHIFT: one SIMILAR to this). Level-matched. Undo with CMD+Z");
    soundLock.setTooltip ("LOCK this sound: RANDOM SOUNDS and NEW ROLL keep it");
    soundDice.onClick = [this]
    {
        if (! ed.proc.canRandom()) { ed.openPro ("RANDOM SOUNDS ARE IN THE UPGRADE"); return; }
        if (ed.proc.isSoundLocked (slot)) { ed.flash (juce::String (slotNames[slot]) + " IS LOCKED: CLICK ITS PADLOCK TO UNLOCK", true); return; }
        ed.selectSlot (slot);
        const bool sim = juce::ModifierKeys::getCurrentModifiers().isShiftDown();
        if (ed.proc.randomSound (slot, sim))
        {
            ed.flash (juce::String (slotNames[slot]) + (sim ? ": A SIMILAR SOUND, " : ": ") + ed.proc.current (slot)->name.toUpperCase() + " (LEVEL-MATCHED)");
            if (! ed.proc.getEngine().uiActive.load()) ed.proc.previewSlot (slot);
        }
        ed.randomRow().pulse (roll::rnd::pSounds);
        ed.refreshAll();
    };
    soundLock.onClick = [this]
    {
        if (! ed.proc.canRandom()) { ed.openPro ("LOCKS AND RANDOM ARE IN THE UPGRADE"); return; }
        ed.proc.setSoundLocked (slot, ! ed.proc.isSoundLocked (slot));
        ed.flash (juce::String (slotNames[slot]) + (ed.proc.isSoundLocked (slot) ? " SOUND LOCKED: RANDOM SOUNDS + NEW ROLL KEEP IT" : " SOUND UNLOCKED"));
        ed.refreshAll();
    };
    addAndMakeVisible (level);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    muteKey.setTooltip ("MUTE this sound (CMD-click: unmute all). Undo with CMD+Z");
    soloKey.setTooltip ("SOLO (adds up; ALT-click: only this one; CMD-click: clear all). Undo with CMD+Z");
    for (auto* b : { &muteKey, &soloKey })
        b->onClick = [this, b]
        {
            const auto m = juce::ModifierKeys::getCurrentModifiers();
            ed.proc.muteSolo (slot, b == &soloKey, m.isAltDown() ? AutoRollAudioProcessor::msExclusive : m.isCommandDown() ? AutoRollAudioProcessor::msClearAll : AutoRollAudioProcessor::msToggle);
            ed.refreshAll();
        };
    key.setButtonText (slotNames[slot]);
    modeKey.setVisible (slot == fill || slot == snare || slot == kick || slot == crash);
    static const char* const tips[] = {
        "SNARE: the roll's main sound. Click to hear it.",
        "CLAP: layer a clap on every roll hit (on / off).",
        "CRASH: a crash on the drop (on / off). 1/4 adds a crash on every beat for the last bars.",
        "KICK: a kick roll near the end (1/8 then 1/16), a hard house build (kicks that come closer), or one hit on the drop. Never a 4/4 beat.",
        "END FILL: what happens just before the drop: a gap (silence), flams, a tom run or a reverse snare.",
    };
    key.setTooltip (tips[slot]);
    if (slot == snare) modeKey.setTooltip ("What plays the roll: the snare, the clap, or percussion (the FILL / TOM slot, e.g. congas)");
    if (slot == kick)  modeKey.setTooltip ("How long the kick roll is: it comes in this many bars before the drop at 1/8 notes, 1/16 for the last 2 beats");
    if (slot == crash) modeKey.setTooltip ("1/4: a crash on every beat for the last 1 or 2 bars (tech house)");
    if (slot == fill)  modeKey.setTooltip ("How long the end fill (or gap) is");
    prevKey.setTooltip ("Previous sound");
    nextKey.setTooltip ("Next sound (built-ins, then your DRUM FINDER sounds)");
    similarKey.setTooltip ("Only sounds like this one, nearest first");
    level.setTooltip ("Level");
    auto& p = ed.proc;
    auto lockedSounds = [this] { return ! ar::gate::sounds (ed.u()); };
    key.onClick = [this, &p]
    {
        ed.selectSlot (slot);
        if (slot == snare) { p.previewSlot (snare); return; }
        if (! ar::gate::extras (ed.u())) { ed.openPro ("CLAP, CRASH, KICK AND FILLS ARE IN THE UPGRADE"); return; }
        if (slot == clap) p.setParam ("clap", p.param ("clap") > 0.5f ? 0.0f : 1.0f);
        if (slot == crash) p.setParam ("crash", p.param ("crash") > 0.5f ? 0.0f : 1.0f);
        if (slot == kick || slot == fill)
        {
            juce::PopupMenu m;
            m.setLookAndFeel (&ed.getLookAndFeel());
            const int cur = (int) std::lround (p.param (slot == kick ? "kick" : "fill"));
            for (int i = 0; i < (slot == kick ? (int) numKickModes : 5); ++i) m.addItem (i + 1, slot == kick ? kickMenuNames[i] : fillNames[i], true, i == cur);
            if (slot == kick)
            {
                m.addSeparator();
                m.addItem (100, "Kick follows the whole roll (up to 1/16)", true, p.param ("kickRoll") > 0.5f);
            }
            juce::Component::SafePointer<SlotStrip> safe (this);   // (declared here: MSVC reads 'this' in a nested init-capture as the lambda)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&key), [safe, &p] (int r)
            {
                if (safe == nullptr) return;   // 1.5.2: the window closed while the menu was open
                if (r == 100) p.setParam ("kickRoll", p.param ("kickRoll") > 0.5f ? 0.0f : 1.0f);
                else if (r > 0) p.setParam (safe->slot == kick ? "kick" : "fill", (float) (r - 1));
                safe->ed.refreshAll();
            });
        }
        ed.refreshAll();
    };
    modeKey.onClick = [this, &p]
    {
        if (slot == kick || slot == crash)
        {
            if (! ar::gate::extras (ed.u())) { ed.openPro (slot == kick ? "THE KICK ROLL IS IN THE UPGRADE" : "1/4 CRASHES ARE IN THE UPGRADE"); return; }
            juce::PopupMenu m;
            m.setLookAndFeel (&ed.getLookAndFeel());
            const char* id = slot == kick ? "kickRollBars" : "crashBuild";
            const int cur = (int) std::lround (p.param (id));
            if (slot == kick) for (int i = 0; i < 3; ++i) m.addItem (i + 1, juce::String ("Kick roll: the last ") + kickRollNames[i], true, i == cur);
            else
            {
                m.addItem (1, "No 1/4 crashes (just the drop)", true, cur == 0);
                m.addItem (2, "Crash on every beat of the last bar", true, cur == 1);
                m.addItem (3, "Crash on every beat of the last 2 bars", true, cur == 2);
            }
            juce::Component::SafePointer<SlotStrip> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modeKey), [safe, &p, id] (int r)
            {
                if (safe == nullptr) return;
                if (r > 0) p.setParam (id, (float) (r - 1));
                if (r > 0 && safe->slot == crash && r > 1) p.setParam ("crash", 1.0f);
                safe->ed.refreshAll();
            });
            return;
        }
        if (slot == snare)
        {
            if (! ar::gate::extras (ed.u())) { ed.openPro ("ROLLING ON THE CLAP OR PERCUSSION IS IN THE UPGRADE"); return; }
            juce::PopupMenu m;
            m.setLookAndFeel (&ed.getLookAndFeel());
            const int cur = (int) std::lround (p.param ("voice"));
            m.addItem (1, "Roll on the SNARE", true, cur == 0);
            m.addItem (2, "Roll on the CLAP", true, cur == 1);
            m.addItem (3, "Roll on PERCUSSION (the FILL / TOM sound)", true, cur == 2);
            juce::Component::SafePointer<SlotStrip> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modeKey), [safe, &p] (int r)
            {
                if (safe == nullptr) return;
                if (r > 0) p.setParam ("voice", (float) (r - 1));
                safe->ed.refreshAll();
            });
            return;
        }
        if (! ar::gate::extras (ed.u())) { ed.openPro ("END FILLS ARE IN THE UPGRADE"); return; }
        juce::PopupMenu m;
        m.setLookAndFeel (&ed.getLookAndFeel());
        const int cur = (int) std::lround (p.param ("fillLength"));
        for (int i = 0; i < 4; ++i) m.addItem (i + 1, fillLenNames[i], true, i == cur);
        juce::Component::SafePointer<SlotStrip> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modeKey), [safe, &p] (int r)
        {
            if (safe == nullptr) return;
            if (r > 0) p.setParam ("fillLength", (float) (r - 1));
            safe->ed.refreshAll();
        });
    };
    prevKey.onClick = [this, &p] { ed.selectSlot (slot); if (! p.step (slot, -1)) ed.openPro ("MORE SOUNDS + DRUM FINDER ARE IN THE UPGRADE"); ed.refreshAll(); };
    nextKey.onClick = [this, &p] { ed.selectSlot (slot); if (! p.step (slot, 1)) ed.openPro ("MORE SOUNDS + DRUM FINDER ARE IN THE UPGRADE"); ed.refreshAll(); };
    similarKey.onClick = [this, &p]
    {
        ed.selectSlot (slot);
        if (! p.similar (slot)) ed.openPro ("SIMILAR (DRUM FINDER) IS IN THE UPGRADE");
        ed.refreshAll();
    };
    juce::ignoreUnused (lockedSounds);

    const char* lv[] = { "snareLevel", "clapLevel", "crashLevel", "kickLevel", "fillLevel" };
    level.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    level.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    level.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    level.setPopupDisplayEnabled (true, true, &ed);
    levelAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, lv[slot], level);
    level.isLocked = [this] { return slot != snare && ! ar::gate::extras (ed.u()); };
    level.onLockedClick = [this] { ed.openPro ("CLAP, CRASH, KICK AND FILLS ARE IN THE UPGRADE"); };
    ed.wireKnobRandom (level, lv[slot]);
}

void SlotStrip::resized()
{
    // 1.5.1: [POWER] NAME [mode keys], then the sound (name + waveform). Browse / SIMILAR / level: the edit row below.
    auto r = getLocalBounds().reduced (6, 6);
    auto top = r.removeFromTop (32);
    powerKey.setBounds (top.removeFromLeft (30).withSizeKeepingCentre (28, 28));
    top.removeFromLeft (6);
    nameR = top.removeFromLeft (slot == fill ? 46 : slot == snare || slot == crash ? 64 : 52);
    if (modeKey.isVisible()) { modeKey.setBounds (top.removeFromRight (slot == kick ? 62 : slot == crash ? 48 : slot == snare ? 84 : 64)); top.removeFromRight (4); }
    key.setVisible (slot == kick || slot == fill);
    if (key.isVisible()) key.setBounds (top);
    for (juce::Component* c : { (juce::Component*) &muteKey, (juce::Component*) &soloKey, (juce::Component*) &soundDice, (juce::Component*) &soundLock,
                                (juce::Component*) &prevKey, (juce::Component*) &nextKey, (juce::Component*) &similarKey, (juce::Component*) &level })
        c->setVisible (false);   // lock / dice / M / S on the lanes; browse + level in the edit row
}

void SlotStrip::refresh()
{
    auto& p = ed.proc;
    const bool u = ed.u();
    const bool ext = ar::gate::extras (u);
    juce::String text = slotNames[slot];
    bool on = true;
    const int voice = (int) std::lround (p.param ("voice"));
    if (slot == clap)  on = p.param ("clap") > 0.5f || voice == 1;
    if (slot == crash) on = p.param ("crash") > 0.5f;
    if (slot == kick)  { const int k = (int) std::lround (p.param ("kick")); on = k != kickOff; text = "KICK  " + juce::String (kickNames[k]); }
    if (slot == fill)  { const int f = (int) std::lround (p.param ("fill")); on = f != fillNone || voice == 2; text = "FILL  " + juce::String (fillNames[f]); }
    if (slot == kick) text = juce::String (kickNames[(int) std::lround (p.param ("kick"))]) + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe"));
    if (slot == fill) text = juce::String (fillNames[(int) std::lround (p.param ("fill"))]) + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe"));
    key.setButtonText (text);
    powerKey.on = on || slot == snare;
    powerKey.lockedUpgrade = slot != snare && ! ext;
    powerKey.setTooltip (slot == snare ? "THE ROLL'S SOUND (ALWAYS ON)" : on ? "ON: CLICK TO TURN IT OFF" : "OFF: CLICK TO TURN IT ON");
    powerKey.repaint();
    key.getProperties().set ("lampState", on && (slot == snare || ext));
    key.getProperties().set ("locked", slot != snare && ! ext);
    if (slot == fill)  modeKey.setButtonText (fillLenNames[juce::jlimit (0, 3, (int) std::lround (p.param ("fillLength")))]);
    if (slot == snare) modeKey.setButtonText (juce::String ("ON ") + (voice == 1 ? "CLAP" : voice == 2 ? "PERC" : "SNARE"));
    if (slot == kick)
    {
        const int k = (int) std::lround (p.param ("kick"));
        modeKey.setButtonText (kickRollNames[juce::jlimit (0, 2, (int) std::lround (p.param ("kickRollBars")))]);
        modeKey.getProperties().set ("lampState", (k == kickRollEnd || k == kickRollHit) && ext);
        modeKey.setEnabled (k == kickRollEnd || k == kickRollHit);
    }
    if (slot == crash)
    {
        const int cb = juce::jlimit (0, 2, (int) std::lround (p.param ("crashBuild")));
        modeKey.setButtonText ("1/4");
        modeKey.getProperties().set ("lampState", cb > 0 && p.param ("crash") > 0.5f && ext);
    }
    modeKey.getProperties().set ("locked", ! ext);
    for (auto* b : { &prevKey, &nextKey }) b->getProperties().set ("locked", ! ar::gate::sounds (u));
    const auto bi = p.browseInfo (slot);
    similarKey.getProperties().set ("locked", ! ar::gate::drumFinder (u));
    similarKey.getProperties().set ("lampState", bi.similar);
    level.getProperties().set ("locked", level.isLocked());
    muteKey.getProperties().set ("lampState", p.isMuted (slot));
    soloKey.getProperties().set ("lampState", p.isSoloed (slot));
    muteKey.setToggleState (p.isMuted (slot), juce::dontSendNotification);
    soloKey.setToggleState (p.isSoloed (slot), juce::dontSendNotification);
    soundLock.on = p.isSoundLocked (slot);
    soundDice.lockedUpgrade = soundLock.lockedUpgrade = ! p.canRandom();
    soundDice.repaint(); soundLock.repaint();
    repaint();
}

void SlotStrip::paint (juce::Graphics& g)
{
    auto& p = ed.proc;
    const bool selected = p.selectedSlot.load() == slot;
    auto r = getLocalBounds().toFloat();
    // 1.4: the selected sound is clearly lit (and its lane in the note editor); hovering glows
    if (selected) { g.setColour (Pal::accent.withAlpha (0.07f)); g.fillRoundedRectangle (r.reduced (1.0f), 7.0f); }
    // 1.5.1 (Sam): the outline is always there, so each sound reads as a box; brighter on hover, full when picked
    g.setColour (Pal::accent.withAlpha (selected ? 0.9f : hot ? 0.6f : 0.4f));
    g.drawRoundedRectangle (r.reduced (1.0f), 7.0f, selected ? 2.0f : 1.2f);
    auto scr = screenRect();
    drawScreen (g, scr, 4.0f);
    if (selected || hot)
    {
        g.setColour (Pal::accent.withAlpha (selected ? 0.55f : 0.3f));
        g.drawRoundedRectangle (scr.reduced (0.5f), 4.0f, 1.2f);
    }
    {   // 1.5.1: the sound's name beside its POWER button (dim when it's off)
        g.setFont (Fonts::silkBold (14.0f, 0.12f));
        const auto nc = slotColour (slot, roll::rollVoice (p.uiPlan().s));
        g.setColour (powerKey.on ? nc : Pal::silkLo);
        g.drawText (slot == fill ? juce::String ("PERC") : juce::String (slotNames[slot]), nameR, juce::Justification::centredLeft, false);
    }
    const auto smp = p.current (slot);
    const auto src = p.source (slot);
    const bool locked = ! p.soundAllowed (slot, src);
    const bool audible = p.isAudible (slot);
    juce::String name = smp != nullptr ? smp->name : "-";
    if (src.path.isNotEmpty() && smp != nullptr && smp->path != src.path) name = juce::File (src.path).getFileNameWithoutExtension() + " (MISSING)";
    g.setFont (Fonts::led (15.0f, 0.02f));
    const auto textR = scr.reduced (10.0f, 5.0f).withTrimmedRight (96.0f);   // 1.5.1: the right side shows the sound itself
    glowText (g, name.toUpperCase(), textR.withHeight (20.0f), juce::Justification::centredLeft,
              (locked ? Pal::silkLo : Pal::accent).withAlpha (audible ? 1.0f : 0.4f));
    if (smp != nullptr && smp->data.getNumSamples() > 0)   // 1.5.1: the sound itself, so you see what you hear (first 0.5 s)
    {
        const auto wr = scr.reduced (8.0f, 7.0f).removeFromRight (84.0f).withTrimmedBottom (18.0f);
        const auto& d = smp->data;
        const int n = juce::jmin (d.getNumSamples(), (int) (smp->rate * 0.5)), cols = (int) wr.getWidth() / 2;
        const auto col = slotColour (slot, roll::rollVoice (p.uiPlan().s)).withAlpha (audible && ! locked ? 0.85f : 0.3f);
        float peak = 1.0e-4f;
        std::vector<float> v ((size_t) cols, 0.0f);
        for (int c = 0; c < cols; ++c)
        {
            const int a = c * n / cols, b = juce::jmax (a + 1, (c + 1) * n / cols);
            float m = 0.0f;
            for (int ch = 0; ch < d.getNumChannels(); ++ch) { auto r = d.findMinMax (ch, a, b - a); m = juce::jmax (m, -r.getStart(), r.getEnd()); }
            v[(size_t) c] = m; peak = juce::jmax (peak, m);
        }
        g.setColour (col);
        for (int c = 0; c < cols; ++c)
        {
            const float h = juce::jmax (1.0f, wr.getHeight() * v[(size_t) c] / peak);
            g.fillRect (wr.getX() + c * 2.0f, wr.getCentreY() - h * 0.5f, 1.4f, h);
        }
    }
    const auto bi = p.browseInfo (slot);
    juce::String info = src.path.isNotEmpty() ? juce::String ("YOUR SAMPLE") : juce::String();
    if (locked) info = "UPGRADE TO PLAY THIS SOUND";
    else if (bi.pos >= 0) info = bi.label + "  " + juce::String (bi.pos + 1) + " / " + juce::String (bi.total);
    g.setFont (Fonts::silkMed (11.5f, 0.06f));
    g.setColour (hot || selected ? Pal::silk : Pal::silkMid);
    g.drawFittedText (info, scr.reduced (10.0f, 6.0f).removeFromBottom (16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
}

void SlotStrip::mouseDown (const juce::MouseEvent&)
{
    ed.selectSlot (slot);   // 1.4: click = edit this sound (its controls show in the SOUND strip)
    if (! ed.proc.getEngine().uiActive.load()) ed.proc.previewSlot (slot);
}

void SlotStrip::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (screenRect().contains (e.position)) ed.openFinder (slot);   // DRUM FINDER for this sound
}

void SlotStrip::filesDropped (const juce::StringArray& files, int, int)
{
    if (! ar::gate::sounds (ed.u())) { ed.openPro ("YOUR OWN SOUNDS ARE IN THE UPGRADE"); return; }
    if (files.isEmpty()) return;
    ed.selectSlot (slot);
    if (ed.proc.loadFile (slot, juce::File (files[0]))) ed.proc.previewSlot (slot);
    ed.refreshAll();
}

// ── Editor ───────────────────────────────────────────────────────────────────
static constexpr int ctlY = 374, soundsY = 592, bottomY = 816;   // 1.5: +44 (the RANDOM row)

AutoRollAudioProcessorEditor::AutoRollAudioProcessorEditor (AutoRollAudioProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), timeline (*this), proPanel (p), finderOverlay (*this)
{
    laf = std::make_unique<HardwareLookAndFeel>();
    setLookAndFeel (laf.get());
    for (auto* b : { &stylePrev, &styleNext, &licenceButton, &finderButton, &atBarKey, &midiKey, &barMinus, &barPlus,
                     &stepsKey, &smoothKey, &auditionKey, &tripletKey, &feelKey, &filterTypeKey })
        addAndMakeVisible (b);
    for (auto& k : lengthKeys) addAndMakeVisible (k);
    addAndMakeVisible (audioKey); addAndMakeVisible (midiOutKey);
    addAndMakeVisible (timeline);
    for (auto* b : { &rollChips, &riseChips, &soundChips }) addAndMakeVisible (*b);
    addAndMakeVisible (historyStrip);
    // 1.5.1 FILTER SCOPES: the selected sound's own filter (bottom) and the RISE filter (top right)
    auto liveX = [this] (const roll::Plan& pl) -> double
    {
        auto& eng = proc.getEngine();
        if (pl.len <= 0.0) return -1.0;
        // 1.5.1: the scope moves with the line: the playhead while playing, else the mouse over the lanes, else it rests at the start
        const double rel = eng.uiActive.load() ? eng.uiRel.load() : timeline.hoverRel();
        if (! eng.uiActive.load() && rel < 0.0) return -1.0;
        if (rel < 0.0) return 0.0;
        const double playLen = juce::jmax (1.0e-6, pl.markTo - pl.markFrom);
        return rel >= playLen ? 1.0 : juce::jlimit (0.0, 1.0, (pl.markFrom + rel) / pl.len);
    };
    soundScope.query = [this, liveX]
    {
        FilterScope::Info in;
        const int sel = juce::jlimit (0, numSlots - 1, proc.selectedSlot.load());
        const auto& pl = proc.uiPlan();
        const auto fx = proc.effectiveSettings (u()).fx[(size_t) sel];
        in.type = fx.filterType; in.moves = fx.filterBuild; in.stages = 2;
        in.colour = slotColour (sel, rollVoice (pl.s));
        in.title = juce::String (sel == fill ? "PERC" : slotNames[sel]) + " FILTER";
        const double c = juce::jlimit (20.0, 20000.0, (double) fx.cutoff);
        const bool lowPass = fx.filterType == 1, build = fx.filterBuild;
        in.hzAt = [c, lowPass, build] (double x) -> float   // the engine's curve (RollEngine::slotCutoff)
        {
            if (! build) return (float) c;
            return lowPass ? (float) (c * std::pow (20000.0 / c, std::pow (x, 1.15))) : (float) (20.0 * std::pow (c / 20.0, std::pow (x, 1.6)));
        };
        in.liveX = build ? liveX (pl) : -1.0;
        return in;
    };
    riseScope.query = [this, liveX]
    {
        FilterScope::Info in;
        const auto& pl = proc.uiPlan();
        const float amt = pl.s.filter;
        const bool lowPass = pl.s.filterMode == filterLowPass;
        in.type = amt <= 0.0f ? 0 : lowPass ? 1 : 2; in.moves = true; in.stages = 1;
        in.colour = Pal::accent; in.title = "RISE FILTER";
        in.hzAt = [amt, lowPass] (double x) -> float   // RollPlan lowPassHz / filterHz
        {
            if (lowPass) { const double f0 = 20000.0 * std::pow (150.0 / 20000.0, (double) amt); return (float) (f0 * std::pow (20000.0 / f0, std::pow (x, 1.15))); }
            const double maxHz = 20.0 * std::pow (60.0, (double) amt);
            return (float) (20.0 * std::pow (maxHz / 20.0, std::pow (x, 1.6)));
        };
        in.liveX = liveX (pl);
        return in;
    };
    addAndMakeVisible (soundScope);
    addAndMakeVisible (riseScope);
    addAndMakeVisible (rateScope);
    // 1.5.1 the edit row: browse / SIMILAR for the selected sound (moved off the five boxes)
    for (juce::Button* b : { (juce::Button*) &inspPrev, (juce::Button*) &inspNext, (juce::Button*) &inspSimilar }) addAndMakeVisible (b);
    inspPrev.onClick = [this] { if (! proc.step (proc.selectedSlot.load(), -1)) openPro ("MORE SOUNDS + DRUM FINDER ARE IN THE UPGRADE"); refreshAll(); };
    inspNext.onClick = [this] { if (! proc.step (proc.selectedSlot.load(), 1)) openPro ("MORE SOUNDS + DRUM FINDER ARE IN THE UPGRADE"); refreshAll(); };
    inspSimilar.onClick = [this] { if (! proc.similar (proc.selectedSlot.load())) openPro ("SIMILAR (DRUM FINDER) IS IN THE UPGRADE"); refreshAll(); };
    addAndMakeVisible (presetsKey); addAndMakeVisible (newRollKey);
    newRollKey.getProperties().set ("lit", true);
    newRollKey.setTooltip ("NEW ROLL: a complete pro roll for this style in one press (roll, bar fills, end fill, clap, perc, kick, crash, riser, rises, swing, sounds). "
                           "Locked parts and muted lanes stay; your edits win. One UNDO step");
    presetsKey.setTooltip ("PRESETS: steady rolls with bar fills for every genre, and your 6 reference rolls");
    newRollKey.onClick = [this] { doNewRoll (juce::ModifierKeys::getCurrentModifiers().isShiftDown()); };
    presetsKey.onClick = [this] { showPresets (! presetBrowser.isVisible()); };
    for (int s = 0; s < numSlots; ++s) addAndMakeVisible (strips.add (new SlotStrip (*this, s)));
    buildSoundControls();

    auto styleStep = [this] (int d)
    {
        int s = juce::jlimit (0, numStyles - 1, (int) std::lround (proc.param ("style")));
        s = (s + d + numStyles) % numStyles;
        if (! ar::gate::style (s, u())) { openPro ("13 MORE STYLES ARE IN THE UPGRADE"); return; }
        pickStyle (s);
    };
    stylePrev.onClick = [styleStep] { styleStep (-1); };
    styleNext.onClick = [styleStep] { styleStep (1); };
    licenceButton.onClick = [this] { openPro ({}); };
    finderButton.onClick = [this]
    {
        openFinder (proc.selectedSlot.load());
    };
    atBarKey.onClick = [this] { proc.setParam ("trigger", 0.0f); refreshAll(); };
    midiKey.onClick = [this] { proc.setParam ("trigger", 1.0f); refreshAll(); };
    barMinus.onClick = [this] { proc.setParam ("dropBar", juce::jmax (2.0f, proc.param ("dropBar") - 1.0f)); refreshAll(); };
    barPlus.onClick = [this] { proc.setParam ("dropBar", juce::jmin (999.0f, proc.param ("dropBar") + 1.0f)); refreshAll(); };
    barMinus.setRepeatSpeed (400, 60); barPlus.setRepeatSpeed (400, 60);
    stepsKey.onClick = [this] { proc.setParam ("curveType", 0.0f); refreshAll(); };
    smoothKey.onClick = [this] { proc.setParam ("curveType", 1.0f); refreshAll(); };
    for (int i = 0; i < 5; ++i) lengthKeys[(size_t) i].onClick = [this, i] { proc.setParam ("length", (float) i); refreshAll(); };
    auditionKey.onClick = [this] { proc.audition = ! proc.audition.load(); refreshAll(); };
    tripletKey.onClick = [this]
    {
        if (! ar::gate::swing (u())) { openPro ("TRIPLETS ARE IN THE UPGRADE"); return; }
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        const int cur = (int) std::lround (proc.param ("triplet"));
        m.addItem (1, "Off: straight 1/8, 1/16, 1/32", true, cur == 0);
        m.addItem (2, "End: the last speed is a triplet (speed garage, breaks)", true, cur == 1);
        m.addItem (3, "All: every speed from 1/8 up is a triplet", true, cur == 2);
        juce::Component::SafePointer<AutoRollAudioProcessorEditor> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&tripletKey), [safe] (int r)
        {
            if (safe == nullptr) return;   // 1.5.2: the window closed while the menu was open
            if (r > 0) safe->proc.setParam ("triplet", (float) (r - 1));
            safe->refreshAll();
        });
    };

    feelKey.onClick = [this]
    {
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        const int cur = (int) std::lround (proc.param ("velShape"));
        m.addItem (1, "Ramp: every hit a little louder than the last", true, cur == 0);
        m.addItem (2, "Accents: hits on the beat loud, the ones between softer (most builds)", true, cur == 1);
        m.addItem (3, "Wave: up and down every bar while it gets bigger (hard house)", true, cur == 2);
        juce::Component::SafePointer<AutoRollAudioProcessorEditor> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&feelKey), [safe] (int r)
        {
            if (safe == nullptr) return;
            if (r > 0) safe->proc.setParam ("velShape", (float) (r - 1));
            safe->refreshAll();
        });
    };
    filterTypeKey.onClick = [this]
    {
        if (! ar::gate::rise (u())) { openPro ("THE FILTER SWEEP IS IN THE UPGRADE"); return; }
        const int m = juce::roundToInt (proc.param ("filterMode"));   // OFF -> LOW-PASS -> LOW-CUT -> OFF
        proc.setParam ("filterMode", m == 2 ? 1.0f : m == 1 ? 0.0f : 2.0f);
        refreshAll();
    };

    // plain-English tooltips
    feelKey.setTooltip ("FEEL: how the hit levels move as the roll builds (ramp, accents on the beat, or an up-and-down wave)");
    filterTypeKey.setTooltip ("FILTER type: a low-cut sweeping up (thins it out), or a low-pass opening up (it builds out of a muffled filter)");
    stylePrev.setTooltip ("Previous style");
    styleNext.setTooltip ("Next style");
    licenceButton.setTooltip ("Upgrade, start the free trial or enter your key");
    finderButton.setTooltip ("DRUM FINDER: browse your own sample folders (and Splice) for the selected sound slot. Shared with AutoDrums");
    atBarKey.setTooltip ("The drop is at a bar of your song. The roll ends right on it");
    midiKey.setTooltip ("A MIDI note starts the roll; the drop is LENGTH bars later");
    barMinus.setTooltip ("Drop one bar earlier");
    barPlus.setTooltip ("Drop one bar later");
    stepsKey.setTooltip ("STEPS: the roll jumps up in speed (1/4, then 1/8, then 1/16...)");
    smoothKey.setTooltip ("SMOOTH: the roll speeds up gradually, like a trance build");
    tripletKey.setTooltip ("TRIPLETS: swap the roll's speeds for triplets (1/16 becomes 1/16T) at the end or all the way");
    auditionKey.setTooltip ("Loop the roll while your DAW is stopped");
    audioKey.setTooltip ("Drag the roll into your DAW as audio (or click to save it)");
    midiOutKey.setTooltip ("Drag the roll into your DAW as MIDI (or click to save it)");
    const char* lenTips[] = { "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" };
    for (int i = 0; i < 5; ++i) lengthKeys[(size_t) i].setTooltip (juce::String ("Roll length: ") + lenTips[i] + " before the drop");

    auto noLock = [] { return false; };
    auto riseLock = [this] { return ! ar::gate::rise (u()); };
    auto extLock = [this] { return ! ar::gate::extras (u()); };
    auto swingLock = [this] { return ! ar::gate::swing (u()); };
    configureKnob (startKnob, "startRate", noLock, {});
    configureKnob (endKnob, "endRate", noLock, {});
    configureKnob (curveKnob, "curve", noLock, {});
    configureKnob (velKnob, "velocity", noLock, {});
    configureKnob (swingKnob, "swing", swingLock, "SWING IS IN THE UPGRADE");
    configureKnob (pitchKnob, "pitch", riseLock, "THE PITCH RISE IS IN THE UPGRADE");
    configureKnob (filterKnob, "filter", riseLock, "THE FILTER SWEEP IS IN THE UPGRADE");
    filterKnob.textFromValueFunction = [this] (double v)   // 1.5.1: Hz, not % (RollPlan lowPassHz / filterHz)
    {
        const int m = juce::roundToInt (proc.param ("filterMode"));
        if (m == 2) return juce::String ("OFF");
        const double a = v / 100.0;
        if (a <= 0.0) return juce::String ("OPEN");
        const double f = m == 1 ? 20000.0 * std::pow (150.0 / 20000.0, a) : 20.0 * std::pow (60.0, a);
        return f >= 1000.0 ? juce::String (f / 1000.0, 1) + "K" : juce::String (juce::roundToInt (f)) + " HZ";
    };
    filterKnob.updateText();
    configureKnob (spaceKnob, "space", riseLock, "SPACE IS IN THE UPGRADE");
    configureKnob (widthKnob, "width", riseLock, "PAN IS IN THE UPGRADE");   // 1.5.1 shown as PAN: it IS the roll's auto-pan
    configureKnob (riserKnob, "riser", extLock, "THE RISER IS IN THE UPGRADE");
    configureKnob (outputKnob, "output", noLock, {});
    startKnob.setTooltip ("How fast the roll starts (1/2 to 1/16 notes)");
    endKnob.setTooltip ("How fast it ends, just before the drop (1/8 to 1/64 notes)");
    curveKnob.setTooltip ("How the time is shared: low = even, high = more time slow and a rush at the end");
    velKnob.setTooltip ("How quiet the first hit is; it rises to full level at the drop");
    swingKnob.setTooltip ("Shuffle on the 1/8 and 1/16 parts of the roll (garage, bassline)");
    pitchKnob.setTooltip ("How far the roll pitches up by the drop (semitones)");
    filterKnob.setTooltip ("How much filter sweep: a low-cut sweeping up, or (FILTER LOW-PASS) how closed it starts before opening");
    spaceKnob.setTooltip ("Reverb that grows towards the drop");
    widthKnob.setTooltip ("PAN: the roll's hits bounce left and right, wider as the build rises");
    riserKnob.setTooltip ("A white-noise riser under the roll");
    outputKnob.setTooltip ("Output level");
    startKnob.getProperties().set ("steps", 4);
    endKnob.getProperties().set ("steps", 4);

    audioKey.makeFile = [this] { return proc.renderAudio (AutoRollAudioProcessor::exportFolder()); };
    midiOutKey.makeFile = [this] { return proc.renderMidi (AutoRollAudioProcessor::exportFolder()); };
    for (auto* k : { &audioKey, &midiOutKey })
    {
        k->allowed = [this] { return ar::gate::drag (u()); };
        k->onClick = [this, k]
        {
            if (! ar::gate::drag (u())) { openPro ("DRAG-OUT (AUDIO + MIDI) IS IN THE UPGRADE"); return; }
            const auto f = k->makeFile();
            if (f.existsAsFile()) f.revealToUser();
        };
    }

    addChildComponent (presetBrowser);
    presetBrowser.onPick = [this] (int i) { pickPreset (i); };
    presetBrowser.onClose = [this] { showPresets (false); };
    addChildComponent (browser);
    browser.onPick = [this] (int st)
    {
        if (! ar::gate::style (st, u())) { openPro ("13 MORE STYLES ARE IN THE UPGRADE"); return; }
        pickStyle (st);
        showBrowser (false);
    };
    browser.onClose = [this] { showBrowser (false); };
    addChildComponent (proPanel);
    addChildComponent (finderOverlay);
    proPanel.onLicenceChanged = [this] { refreshAll(); };
    setWantsKeyboardFocus (true);
    setSize (W, H);
    refreshAll();
    for (auto* id : guardIds) proc.apvts.addParameterListener (id, this);
    startTimerHz (30);
}

AutoRollAudioProcessorEditor::~AutoRollAudioProcessorEditor()
{
    for (auto* id : guardIds) proc.apvts.removeParameterListener (id, this);
    stopTimer();
    setLookAndFeel (nullptr);
}

void AutoRollAudioProcessorEditor::configureKnob (LockSlider& s, const char* id, std::function<bool()> locked, const juce::String& why)
{
    addAndMakeVisible (s);
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 16);
    s.setColour (juce::Slider::textBoxTextColourId, Pal::silkMid);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s.isLocked = locked;
    s.onLockedClick = [this, why] { openPro (why); };
    atts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s));
    wireKnobRandom (s, id);
}

void AutoRollAudioProcessorEditor::wireKnobRandom (LockSlider& s, const juce::String& id)
{
    s.randomLocked = [this] { return ! proc.canRandom(); };
    auto prevLocked = s.onLockedClick;
    s.onLockedClick = [this, prevLocked, &s]
    {
        if (s.isLocked && s.isLocked()) { if (prevLocked) prevLocked(); return; }
        openPro ("THE KNOB DICE IS IN THE UPGRADE");
    };
    s.onRandom = [this, id, &s]
    {
        if (proc.randomKnob (id))
        {
            auto* prm = proc.apvts.getParameter (id);
            flash ("RANDOM " + (prm != nullptr ? prm->getName (40).toUpperCase() : id.toUpperCase()) + ": "
                   + (prm != nullptr ? prm->getCurrentValueAsText().toUpperCase() + " " + prm->getLabel().toUpperCase() : juce::String())
                   + "  (WITHIN THE STYLE'S REAL RANGE, CMD+Z UNDOES)");
            s.repaint();
            refreshAll();
        }
    };
}

// ── 1.5 RANDOM, NEW ROLL, locks, presets ─────────────────────────────────────
void AutoRollAudioProcessorEditor::doRandom (int part, bool gentle)
{
    using namespace roll::rnd;
    if (! proc.canRandom()) { openPro ("RANDOM IS IN THE UPGRADE"); return; }
    if (proc.isPartLocked (part)) { flash (juce::String (partNames[part]) + " IS LOCKED: CLICK ITS PADLOCK TO UNLOCK", true); return; }
    if (proc.randomPart (part, gentle))
    {
        flash (juce::String (partNames[part]) + (gentle ? " (GENTLER): " : ": ") + proc.describePart (part));
        pulsePart (part);
        const unsigned lanes = part == pRoll || part == pBarFills || part == pSwing ? (1u << rollVoice (proc.uiPlan().s)) | (1u << clap)
                             : part == pEndFill ? (1u << snare) | (1u << fill) : part == pClap ? 1u << clap : part == pPerc ? 1u << fill
                             : part == pKick ? 1u << kick : part == pCrash ? 1u << crash : part == pRiser ? 1u << AutoRollAudioProcessor::riserLane
                             : part == pRise ? 0x3fu : 0u;
        timeline.pulseLanes (lanes);
        if (part == pSounds && ! proc.getEngine().uiActive.load()) proc.previewSlot (snare);
    }
    refreshAll();
}

void AutoRollAudioProcessorEditor::doNewRoll (bool gentle)
{
    if (! proc.canRandom()) { openPro ("NEW ROLL IS IN THE UPGRADE"); return; }
    if (proc.newRoll (gentle))
    {
        const auto& pl = proc.uiPlan();
        flash (juce::String (gentle ? "NEW ROLL (GENTLER): " : "NEW ROLL: ") + juce::String (styles[juce::jlimit (0, numStyles - 1, (int) std::lround (proc.param ("style")))].name)
               + ", " + proc.describePart (roll::rnd::pRoll) + (pl.s.barFills > 0 ? ", BAR FILLS " + proc.describePart (roll::rnd::pBarFills) : juce::String())
               + ". CMD+Z UNDOES");
        for (int p = 0; p < roll::rnd::numParts; ++p) if (! proc.isPartLocked (p)) pulsePart (p);
        timeline.pulseLanes (0x3fu);
    }
    timeline.clearSelection();
    refreshAll();
}

void AutoRollAudioProcessorEditor::togglePartLock (int part)
{
    using namespace roll::rnd;
    if (! proc.canRandom()) { openPro ("LOCKS AND RANDOM ARE IN THE UPGRADE"); return; }
    proc.setPartLocked (part, ! proc.isPartLocked (part));
    flash (proc.isPartLocked (part) ? juce::String (partNames[part]) + " LOCKED: RANDOM AND NEW ROLL LEAVE IT ALONE" : juce::String (partNames[part]) + " UNLOCKED");
    refreshAll();
}

void AutoRollAudioProcessorEditor::pickPreset (int i)
{
    if (! proc.presetAllowed (i)) { openPro ("19 MORE PRESETS (AND YOUR 6 REFERENCE ROLLS) ARE IN THE UPGRADE"); return; }
    proc.loadPreset (i);
    timeline.clearSelection();
    flash ("PRESET " + juce::String (presets()[(size_t) i].name) + ". EVERYTHING STAYS EDITABLE; CMD+Z UNDOES");
    timeline.pulseLanes (0x3fu);
    showPresets (false);
    refreshAll();
}

void AutoRollAudioProcessorEditor::showPresets (bool show)
{
    if (show) showBrowser (false);
    if (show) presetBrowser.refreshMine();
    presetBrowser.setVisible (show);
    presetsKey.setToggleState (show, juce::dontSendNotification);
    if (show) presetBrowser.toFront (false);
    proPanel.toFront (false);
    repaint();
}

void AutoRollAudioProcessorEditor::pickStyle (int st)
{
    const bool hadEdits = proc.isEdited() && proc.canEdit();
    proc.applyStyle (st);
    timeline.clearSelection();
    if (hadEdits) timeline.flash ("NEW STYLE: EDITS CLEARED. UNDO BRINGS THEM BACK", true);
    refreshAll();
}

void AutoRollAudioProcessorEditor::showBrowser (bool show)
{
    if (show && presetBrowser.isVisible()) { presetBrowser.setVisible (false); presetsKey.setToggleState (false, juce::dontSendNotification); }
    browser.setVisible (show);
    if (show) browser.toFront (false);
    proPanel.toFront (false);   // the upgrade panel (if it opens) stays on top
    repaint();
}

juce::String AutoRollAudioProcessorEditor::getTooltip()
{
    const auto pos = getMouseXYRelative();
    if (styleArea.contains (pos)) return "Click to see every style, grouped by genre";
    if (barArea.contains (pos)) return "The drop bar: scroll or use - / + to move it";
    return {};
}

void AutoRollAudioProcessorEditor::openFinder (int slot)
{
    // the free version still opens it: DRUM FINDER shows its upgrade card over the browser (as in AutoDrums)
    selectSlot (slot);
    finderOverlay.show (slot);
    proPanel.toFront (false);
}

void AutoRollAudioProcessorEditor::selectSlot (int s)
{
    proc.selectedSlot = juce::jlimit (0, numSlots - 1, s);
    for (auto* st : strips) st->repaint();
    showSoundControls();
    timeline.repaint();
    repaint (soundArea);
}

// ── 1.4 SOUND strip: the selected sound's own controls ──────────────────────
void AutoRollAudioProcessorEditor::buildSoundControls()
{
    for (int slot = 0; slot < numSlots; ++slot)
    {
        auto sc = std::make_unique<SoundControls>();
        auto& c = *sc;
        auto id = [slot] (int k) { return AutoRollAudioProcessor::fxId (slot, k); };
        auto locked = [this] { return ! ar::gate::soundFx (u()); };
        const char* tips[] = { "CUTOFF: where this sound's own filter sits (BUILD: it sweeps there with the build)",
                               "PAN: this sound's hits bounce left and right, wider as the build rises",
                               "SPACE: more (or less) reverb on this sound than the build gives it",
                               "TUNE: semitones (BUILD: it rises to this by the drop)",
                               "DRIVE: light saturation on this sound" };
        const int ks[] = { 2, 0, 4, 5, 7 };   // Cutoff, Pan, Space, Tune, Drive
        const double defs[] = { 1000.0, 0.0, 0.0, 0.0, 0.0 };
        for (int i = 0; i < 5; ++i)
        {
            auto& k = *c.knobs[i];
            addChildComponent (k);
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            k.inverted = ks[i] == 2;   // CUTOFF turns the other way: right = more filter
            k.setPopupDisplayEnabled (true, true, this);
            k.isLocked = locked;
            k.onLockedClick = [this] { openPro ("PER-SOUND CONTROLS ARE IN THE UPGRADE"); };
            k.setTooltip (juce::String (tips[i]) + ". Double-click: back to 0");
            c.atts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id (ks[i]), k));
            k.setDoubleClickReturnValue (true, defs[i]);
            k.onValueChange = [this] { timeline.repaint(); repaint (soundArea); };
            wireKnobRandom (k, id (ks[i]));
        }
        auto key = [this, slot, locked] (juce::TextButton& b, int k, const juce::String& tip)
        {
            addChildComponent (b);
            b.setTooltip (tip);
            b.onClick = [this, slot, k, locked]
            {
                if (locked()) { openPro ("PER-SOUND CONTROLS ARE IN THE UPGRADE"); return; }
                const auto pid = AutoRollAudioProcessor::fxId (slot, k);
                const float cur = proc.param (pid.toRawUTF8());
                proc.setParam (pid.toRawUTF8(), k == 1 ? (float) (((int) std::lround (cur) + 1) % 3) : (cur > 0.5f ? 0.0f : 1.0f));
                refreshAll();
            };
        };
        {   // 1.5.1 LEVEL (was the small knob on the box)
            static const char* const lv[] = { "snareLevel", "clapLevel", "crashLevel", "kickLevel", "fillLevel" };
            auto& k = c.level;
            addChildComponent (k);
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            k.setPopupDisplayEnabled (true, true, this);
            k.isLocked = [this, slot] { return slot != snare && ! ar::gate::extras (u()); };
            k.onLockedClick = [this] { openPro ("CLAP, CRASH, KICK AND FILLS ARE IN THE UPGRADE"); };
            c.atts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, lv[slot], k));
            k.onValueChange = [this] { repaint (soundArea); };
            wireKnobRandom (k, lv[slot]);
        }
        key (c.filterKey, 1, "This sound's FILTER: off, low-pass or high-pass");
        key (c.filterBuildKey, 3, "FILTER BUILD: the filter sweeps with the build (low-pass opens, high-pass rises) instead of staying put");
        key (c.tuneBuildKey, 6, "TUNE BUILD: rise to the TUNE by the drop instead of a fixed tuning");
        sound[(size_t) slot] = std::move (sc);
    }
}

void AutoRollAudioProcessorEditor::showSoundControls()
{
    const int sel = proc.selectedSlot.load();
    const bool lk = ! ar::gate::soundFx (u());
    for (int slot = 0; slot < numSlots; ++slot)
    {
        auto& c = *sound[(size_t) slot];
        const bool on = slot == sel;
        for (auto* k : c.knobs) { k->setVisible (on); k->getProperties().set ("locked", lk); }
        c.level.setVisible (on);
        c.level.getProperties().set ("locked", c.level.isLocked());
        for (auto* b : { &c.filterKey, &c.filterBuildKey, &c.tuneBuildKey }) { b->setVisible (on); b->getProperties().set ("locked", lk); }
        const int ft = (int) std::lround (proc.param (AutoRollAudioProcessor::fxId (slot, 1).toRawUTF8()));
        c.filterKey.setButtonText (ft == 1 ? "LOW-PASS" : ft == 2 ? "LOW-CUT" : "FILTER OFF");
        c.filterKey.setToggleState (ft != 0, juce::dontSendNotification);
        c.filterBuildKey.setToggleState (proc.param (AutoRollAudioProcessor::fxId (slot, 3).toRawUTF8()) > 0.5f, juce::dontSendNotification);
        c.filterBuildKey.getProperties().set ("lampState", c.filterBuildKey.getToggleState());
        c.tuneBuildKey.setToggleState (proc.param (AutoRollAudioProcessor::fxId (slot, 6).toRawUTF8()) > 0.5f, juce::dontSendNotification);
        c.tuneBuildKey.getProperties().set ("lampState", c.tuneBuildKey.getToggleState());
        c.filterKey.getProperties().set ("lampState", ft != 0);
        c.cutoff.setEnabled (ft != 0); c.filterBuildKey.setEnabled (ft != 0);
    }
}

void AutoRollAudioProcessorEditor::updateKeys()
{
    {   // 1.5.1 edit row
        const int sel = proc.selectedSlot.load();
        for (auto* b : { &inspPrev, &inspNext }) { b->lockedUpgrade = ! ar::gate::sounds (u()); b->repaint(); }
        inspSimilar.getProperties().set ("locked", ! ar::gate::drumFinder (u()));
        inspSimilar.getProperties().set ("lampState", proc.browseInfo (sel).similar);
    }
    const int trig = (int) std::lround (proc.param ("trigger"));
    atBarKey.setToggleState (trig == atBar, juce::dontSendNotification);
    midiKey.setToggleState (trig == midiNote, juce::dontSendNotification);
    barMinus.setEnabled (trig == atBar); barPlus.setEnabled (trig == atBar);
    const int ct = (int) std::lround (proc.param ("curveType"));
    stepsKey.setToggleState (ct == steps, juce::dontSendNotification);
    smoothKey.setToggleState (ct == smooth, juce::dontSendNotification);
    const int len = (int) std::lround (proc.param ("length"));
    for (int i = 0; i < 5; ++i) lengthKeys[(size_t) i].setToggleState (i == len, juce::dontSendNotification);
    auditionKey.setToggleState (proc.audition.load(), juce::dontSendNotification);
    const int trip = juce::jlimit (0, 2, (int) std::lround (proc.param ("triplet")));
    tripletKey.setButtonText (juce::String ("TRIPLETS ") + tripletNames[trip]);
    tripletKey.setToggleState (trip != tripletOff, juce::dontSendNotification);
    tripletKey.getProperties().set ("locked", ! ar::gate::swing (u()));
    feelKey.setButtonText (juce::String ("FEEL ") + feelNames[juce::jlimit (0, 2, (int) std::lround (proc.param ("velShape")))]);
    const int fMode = juce::roundToInt (proc.param ("filterMode"));
    filterTypeKey.setButtonText (fMode == 2 ? "FILTER OFF" : fMode == 1 ? "FILTER LOW-PASS" : "FILTER LOW-CUT");
    filterTypeKey.setToggleState (fMode != 2, juce::dontSendNotification);
    filterKnob.setEnabled (fMode != 2);
    filterKnob.updateText();   // its Hz depends on the type
    filterTypeKey.getProperties().set ("locked", ! ar::gate::rise (u()));
    newRollKey.getProperties().set ("locked", ! proc.canRandom());
    presetsKey.setToggleState (presetBrowser.isVisible(), juce::dontSendNotification);
    licenceButton.setButtonText (proc.licenceInfo.buttonText());
    licenceButton.getProperties().set ("lit", ! proc.licenceInfo.unlocked());
    for (auto* k : { &audioKey, &midiOutKey }) k->getProperties().set ("locked", ! ar::gate::drag (u()));
    finderButton.getProperties().set ("locked", ! ar::gate::drumFinder (u()));
    for (auto* s : { &startKnob, &endKnob, &curveKnob, &velKnob, &swingKnob, &pitchKnob, &filterKnob, &spaceKnob, &widthKnob, &riserKnob, &outputKnob })
        s->getProperties().set ("locked", s->isLocked && s->isLocked());
}

void AutoRollAudioProcessorEditor::refreshAll()
{
    updateKeys();
    showSoundControls();
    for (auto* s : strips) s->refresh();
    repaint();
}

void AutoRollAudioProcessorEditor::parameterChanged (const juce::String&, float)
{
    guardDue = juce::Time::getMillisecondCounterHiRes() + 300.0;   // any thread: the timer does the work
}

void AutoRollAudioProcessorEditor::timerCallback()
{
    if (const double due = guardDue.load(); due > 0.0 && juce::Time::getMillisecondCounterHiRes() >= due)
    {
        guardDue = 0.0;
        // NEW ROLL / presets / dice already checked after their own changes: skip if a check ran since this change
        if (proc.lastGuardMs.load() < due - 300.0)
        {
            const float before = proc.param ("output");
            proc.peakGuard();
            const float after = proc.param ("output");
            if (after < before - 0.05f)
            {
                flash ("OUTPUT DOWN " + juce::String (before - after, 1) + " DB SO THE DROP DOESN'T CLIP");
                refreshAll();
            }
        }
    }
    if (seenLicence != proc.licenceVersion.load())
    {
        seenLicence = proc.licenceVersion.load();
        proPanel.licenceChanged();
        renderBackground();
        refreshAll();
    }
    static int tick = 0;
    if (++tick % 6 == 0) { updateKeys(); for (auto* s : strips) s->refresh(); repaint (styleArea); repaint (barArea); }
    timeline.tick();
    timeline.repaint();
    for (auto* b : { &rollChips, &riseChips, &soundChips }) if (b->animating() || tick % 6 == 0) b->repaint();
    if (tick % 6 == 0) historyStrip.repaint();
    for (auto* sc : { &soundScope, &riseScope }) if (sc->animating() || tick % 6 == 0) sc->repaint();
    if (tick % 6 == 0) rateScope.repaint();
}

void AutoRollAudioProcessorEditor::resized()
{
    // 1.5 top row: STYLE, PRESETS, the big NEW ROLL key, the licence
    stylePrev.setBounds (268, 36, 40, 50);
    styleArea = { 314, 30, 344, 62 };
    styleNext.setBounds (664, 36, 40, 50);
    presetsKey.setBounds (716, 38, 108, 46);
    newRollKey.setBounds (834, 34, 148, 54);
    licenceButton.setBounds (W - padX - 150, 38, 150, 46);
    timeline.setBounds (padX, 112, W - 2 * padX, 244);   // 1.5.1: the HISTORY strip's room goes to the editor (UNDO / REDO are in its toolbar)
    historyStrip.setVisible (false);   // 1.5.1: Sam: takes too much room; UNDO / REDO cover it
    rollChips.setBounds (750 - rollChips.preferredWidth(), ctlY - 12, rollChips.preferredWidth(), 22);
    riseChips.setBounds (W - padX - riseChips.preferredWidth(), ctlY - 12, riseChips.preferredWidth(), 22);
    soundChips.setBounds (padX + 96, soundsY - 4, soundChips.preferredWidth(), 22);

    // TRIGGER
    atBarKey.setBounds (padX, ctlY + 10, 128, 32);
    midiKey.setBounds (padX + 134, ctlY + 10, 128, 32);
    barArea = { padX, ctlY + 80, 110, 46 };
    barMinus.setBounds (padX + 118, ctlY + 80, 46, 46);
    barPlus.setBounds (padX + 168, ctlY + 80, 46, 46);
    for (int i = 0; i < 5; ++i) lengthKeys[(size_t) i].setBounds (padX + i * 52, ctlY + 154, 48, 40);

    // ROLL
    const int rollX = 346;
    stepsKey.setBounds (rollX, ctlY + 10, 82, 32);
    smoothKey.setBounds (rollX + 86, ctlY + 10, 82, 32);
    tripletKey.setBounds (rollX + 172, ctlY + 10, 116, 32);
    feelKey.setBounds (rollX + 292, ctlY + 10, 112, 32);
    rateScope.setBounds (rollX, ctlY + 48, 404, 44);   // 1.5.1: the roll's speed, drawn
    LockSlider* roll[] = { &startKnob, &endKnob, &curveKnob, &velKnob, &swingKnob };
    for (int i = 0; i < 5; ++i) roll[i]->setBounds (rollX + 6 + i * 80, ctlY + 110, 72, 80);

    // RISE
    const int riseX = 776;
    filterTypeKey.setBounds (riseX, ctlY + 10, W - padX - riseX - 104, 32);
    riseScope.setBounds (riseX, ctlY + 48, W - padX - riseX, 44);
    LockSlider* rise[] = { &pitchKnob, &filterKnob, &spaceKnob, &widthKnob, &riserKnob };
    for (int i = 0; i < 5; ++i) rise[i]->setBounds (riseX + 2 + i * 73, ctlY + 110, 70, 80);

    // SOUNDS
    const int sw = (W - 2 * padX - 4 * 10) / 5;
    for (int s = 0; s < numSlots; ++s) strips[s]->setBounds (padX + s * (sw + 10), soundsY + 26, sw, 108);
    // 1.5.1 EDIT ROW for the selected sound: name, < > SIMILAR, DRUM FINDER, then its filter + knobs + LEVEL
    const int iy = soundsY + 144;
    soundArea = { padX, iy, 840, H - iy - 10 };
    inspPrev.setBounds (padX + 104, iy, 56, 36);
    inspNext.setBounds (padX + 164, iy, 56, 36);
    inspSimilar.setBounds (padX + 230, iy + 4, 96, 28);
    finderButton.setBounds (padX + 332, iy + 4, 138, 28);
    soundScope.setBounds (padX + 92, iy + 42, 140, 86);
    for (auto& sc : sound)
    {
        sc->filterKey.setBounds (padX, iy + 50, 84, 28);
        sc->filterBuildKey.setBounds (padX, iy + 86, 84, 26);
        const int k0 = soundScope.getRight() + 14;
        LockSlider* order[] = { &sc->cutoff, &sc->pan, &sc->space, &sc->tune };
        for (int i = 0; i < 4; ++i) order[i]->setBounds (k0 + i * 62, iy + 62, 52, 52);
        sc->tuneBuildKey.setBounds (k0 + 4 * 62 - 4, iy + 76, 50, 24);
        sc->drive.setBounds (k0 + 4 * 62 + 52, iy + 62, 52, 52);
        sc->level.setBounds (k0 + 5 * 62 + 52, iy + 62, 52, 52);
    }
    // right column: AUDITION, drag out, output
    const int rx = W - padX - 236;
    auditionKey.setBounds (rx, iy + 6, 150, 46);
    audioKey.setBounds (rx, iy + 82, 114, 42);
    midiOutKey.setBounds (rx + 122, iy + 82, 114, 42);
    outputKnob.setBounds (W - padX - 74, iy - 2, 70, 62);
    outputKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    outputKnob.setPopupDisplayEnabled (true, true, this);

    browser.setBounds (padX - 6, 104, W - 2 * padX + 12, 260);   // over the timeline
    presetBrowser.setBounds (padX - 6, 104, W - 2 * padX + 12, 430);
    proPanel.setBounds (getLocalBounds());
    finderOverlay.setBounds (getLocalBounds());
    renderBackground();
}

void AutoRollAudioProcessorEditor::renderBackground()
{
    const float sc = 2.0f;
    background = juce::Image (juce::Image::ARGB, (int) (W * sc), (int) (H * sc), true);
    juce::Graphics g (background);
    g.addTransform (juce::AffineTransform::scale (sc));
    g.setColour (juce::Colour (0xff0a0a0b)); g.fillAll();
    g.setGradientFill (juce::ColourGradient (Pal::panelTop, 0, 0, Pal::panelBot, 0, (float) H, false));
    g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, (float) W, (float) H), 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.022f));
    for (int x = 0; x < W; x += 3) g.fillRect ((float) x, 0.0f, 1.0f, (float) H);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawLine (10.0f, 0.5f, W - 10.0f, 0.5f, 1.0f);
    drawScrew (g, { 19.0f, 19.0f }, 0.49f);
    drawScrew (g, { W - 19.0f, 19.0f }, -0.91f);
    drawScrew (g, { 19.0f, H - 19.0f }, 1.29f);
    drawScrew (g, { W - 19.0f, H - 19.0f }, -0.21f);

    g.setFont (Fonts::silkSemi (12.0f, 0.34f));
    g.setColour (juce::Colour (0xffa9adb3));
    g.drawText ("99HERTZ", padX, 34, 240, 16, juce::Justification::centredLeft);
    const auto logo = Fonts::silkBold (31.0f, 0.06f);
    g.setFont (logo);
    g.setColour (Pal::silk);
    g.drawText ("AUTO", padX, 50, 240, 36, juce::Justification::centredLeft);
    g.setColour (Pal::accent);
    g.drawText ("ROLL", padX + (int) textWidth (logo, "AUTO") - 2, 50, 160, 36, juce::Justification::centredLeft);
    g.setFont (Fonts::led (10.5f, 0.08f));
    g.setColour (Pal::silkLo);
    g.drawText ("v" JucePlugin_VersionString, padX + 150, 36, 60, 14, juce::Justification::centredLeft);

    // section titles + dial labels
    auto section = [&] (const juce::String& t, int x, int y, int w)
    {
        g.setFont (Fonts::silkBold (13.0f, 0.26f));
        g.setColour (Pal::silkMid);
        g.drawText (t, x, y, w, 14, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect ((float) x + textWidth (Fonts::silkBold (13.0f, 0.26f), t) + 10.0f, (float) y + 7.0f, (float) w - textWidth (Fonts::silkBold (13.0f, 0.26f), t) - 10.0f, 1.0f);
    };
    section ("DROP", padX, ctlY - 8, 262);
    section ("ROLL", 346, ctlY - 8, 404 - 306);          // 1.5.1: the line stops before the RANDOM chips
    section ("RISE", 776, ctlY - 8, W - padX - 776 - 104);
    section ("SOUNDS", padX, soundsY, 90);

    g.setFont (Fonts::silkSemi (11.0f, 0.24f));
    g.setColour (Pal::silkLo);
    auto label = [&] (const juce::String& t, const juce::Component& c, int dy = -14) { g.drawText (t, c.getX() - 10, c.getY() + dy, c.getWidth() + 20, 14, juce::Justification::centred); };
    label ("START", startKnob); label ("END", endKnob); label ("CURVE", curveKnob); label ("VELOCITY", velKnob); label ("SWING", swingKnob);
    label ("PITCH", pitchKnob); label ("FILTER", filterKnob); label ("SPACE", spaceKnob); label ("PAN", widthKnob); label ("RISER", riserKnob);
    g.drawText ("LENGTH (BARS)", padX, ctlY + 138, 260, 14, juce::Justification::centredLeft);
    g.drawText ("DROP BAR", padX, ctlY + 64, 160, 14, juce::Justification::centredLeft);
    g.drawText ("OUTPUT", outputKnob.getX() - 10, outputKnob.getY() - 14, outputKnob.getWidth() + 20, 14, juce::Justification::centred);
    g.drawText ("DRAG INTO YOUR DAW", audioKey.getX(), audioKey.getY() - 16, midiOutKey.getRight() - audioKey.getX(), 14, juce::Justification::centred);
    g.drawText ("STYLE", styleArea.getX(), 14, styleArea.getWidth(), 14, juce::Justification::centred);

    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.fillRect ((float) padX, 104.0f, (float) (W - 2 * padX), 1.0f);
    drawScreen (g, styleArea.toFloat());
    drawScreen (g, barArea.toFloat());
}

void AutoRollAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.drawImage (background, getLocalBounds().toFloat());

    // style screen
    const int st = juce::jlimit (0, numStyles - 1, (int) std::lround (proc.param ("style")));
    const auto sa = styleArea.toFloat().reduced (16.0f, 8.0f);
    g.setFont (Fonts::silkBold (24.0f, 0.12f));
    const bool styleLocked = ! ar::gate::style (st, u());
    glowText (g, styles[st].name, sa.withHeight (28.0f), juce::Justification::centredLeft, styleLocked ? Pal::silkLo : Pal::accent);
    if (styleLocked) padlock (g, { sa.getX() + textWidth (Fonts::silkBold (24.0f, 0.12f), styles[st].name) + 10.0f, sa.getY() + 8.0f, 11.0f, 14.0f }, Pal::silkLo);
    g.setFont (Fonts::led (12.0f, 0.03f));
    g.setColour (Pal::silkMid);
    if (proc.currentPreset() >= 0)   // 1.5: the preset it came from
    {
        g.setColour (Pal::accent.withAlpha (0.85f));
        g.drawFittedText ("PRESET: " + juce::String (presets()[(size_t) proc.currentPreset()].name), sa.withTrimmedTop (30.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
    else g.drawFittedText (styles[st].line, sa.withTrimmedTop (30.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    g.setFont (Fonts::led (10.5f, 0.06f));
    g.setColour (Pal::silkLo);
    g.drawText (juce::String (st + 1) + "/" + juce::String (numStyles), sa.withWidth (sa.getWidth()).toNearestInt(), juce::Justification::topRight);

    // drop bar screen
    const int trig = (int) std::lround (proc.param ("trigger"));
    g.setFont (Fonts::led (trig == atBar ? 26.0f : 14.0f, 0.06f));
    glowText (g, trig == atBar ? juce::String ((int) std::lround (proc.param ("dropBar"))) : juce::String ("NOTE"),
              barArea.toFloat().reduced (12.0f, 4.0f), juce::Justification::centredLeft, trig == atBar ? Pal::accent : Pal::silkLo);
    {
        g.setFont (Fonts::silkMed (12.0f, 0.04f));
        g.setColour (Pal::silkLo);
        const auto plan = proc.uiPlan();
        juce::String hint;
        // 1.3.1: follows the crop (its length and where its bar 1 is in the song)
        const double bpbH = plan.s.beatsPerBar, rollBeats = plan.cropLen();
        const juce::String lenT = Timeline::lengthText (rollBeats, bpbH);
        if (trig == atBar)
        {
            const double startQ = ((int) std::lround (proc.param ("dropBar")) - 1) * bpbH - rollBeats;   // song quarter notes from bar 1
            const int startBar = (int) std::floor (startQ / bpbH + 1.0e-9) + 1;
            const int beat = (int) std::lround (startQ - (startBar - 1) * bpbH) + 1;
            hint = startQ >= -1.0e-9 ? "Roll starts bar " + juce::String (startBar) + (beat > 1 ? " beat " + juce::String (beat) : juce::String())
                                       + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) + lenT
                                     : "Roll starts before bar 1 " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7 ")) + lenT;
        }
        else hint = "A note starts the roll, the drop is " + lenT + " later";
        g.drawFittedText (hint, juce::Rectangle<int> (padX + 220, ctlY + 76, 80, 54), juce::Justification::centredLeft, 3, 0.8f);
    }

    if (proc.licenceInfo.kind == hz::LicenceInfo::pro && proc.licenceInfo.email.isNotEmpty())
    {
        g.setFont (Fonts::silkMed (12.0f, 0.04f));
        g.setColour (Pal::silkMid);
        g.drawFittedText (proc.licenceInfo.ownerText(), { licenceButton.getX(), licenceButton.getBottom() + 2, licenceButton.getWidth(), 16 }, juce::Justification::centred, 1, 0.8f);
    }

    g.setFont (Fonts::silkMed (12.0f, 0.06f));
    g.setColour (Pal::silkLo);
    juce::String foot;
    if (! u() && proc.usesUpgradeSettings())
    {
        g.setColour (Pal::warn);
        foot = "This session uses upgrade settings. They're saved and play again after UPGRADE.";
    }
    else if (u()) foot = {};   // 1.5.1: no how-to lines (Sam: everything in your face, no tutorial)
    else foot = "Free: the tech house roll, 3 presets, built-in snare, length, rates and velocity. UPGRADE for NEW ROLL, RANDOM, styles, presets and DRUM FINDER.";
    g.drawFittedText (foot, juce::Rectangle<int> (padX + 470, soundsY - 2, W - 2 * padX - 176 - 480, 18), juce::Justification::centredLeft, 1, 0.7f);

    // 1.4 SOUND strip: the selected sound's name, its controls' names and values
    {
        const int sel = proc.selectedSlot.load();
        auto& c = *sound[(size_t) sel];
        const juce::String nm = sel == fill ? juce::String ("PERC / FILL") : juce::String (slotNames[sel]);
        g.setFont (Fonts::silkBold (17.0f, 0.12f));
        const auto selCol = slotColour (sel, rollVoice (proc.uiPlan().s));
        glowText (g, nm == "PERC / FILL" ? juce::String ("PERC") : nm, { (float) soundArea.getX(), (float) soundArea.getY() + 8.0f, 100.0f, 22.0f }, juce::Justification::centredLeft, selCol);
        {   // a line from the edit row's name across, in the sound's colour: this row belongs to that box
            g.setColour (selCol.withAlpha (0.35f));
            g.fillRect ((float) finderButton.getRight() + 10.0f, (float) soundArea.getY() + 18.0f, (float) (soundArea.getRight() - finderButton.getRight() - 10), 1.0f);
        }
        g.setFont (Fonts::silkMed (10.5f, 0.14f));
        g.setColour (Pal::silkLo);
        if (! ar::gate::soundFx (u())) g.drawText ("UPGRADE", soundArea.getX(), soundArea.getY() + 120, 92, 14, juce::Justification::centredLeft);
        {   // LEVEL
            const auto b = c.level.getBounds();
            g.setFont (Fonts::silkSemi (10.5f, 0.2f));
            g.setColour (Pal::silkLo);
            g.drawText ("LEVEL", b.getX() - 8, b.getY() - 13, b.getWidth() + 16, 12, juce::Justification::centred);
            g.setFont (Fonts::led (10.0f, 0.02f));
            g.setColour (Pal::silkMid);
            const double v = c.level.getValue();
            g.drawFittedText ((v > 0.05 ? "+" : "") + juce::String (v, 1) + " DB", b.getX() - 16, b.getBottom() - 2, b.getWidth() + 32, 12, juce::Justification::centred, 1, 0.8f);
        }
        const char* names[] = { "CUTOFF", "PAN", "SPACE", "TUNE", "DRIVE" };
        g.setFont (Fonts::silkSemi (10.5f, 0.2f));
        for (int i = 0; i < 5; ++i)
        {
            const auto b = c.knobs[i]->getBounds();
            g.setColour (Pal::silkLo);
            g.drawText (names[i], b.getX() - 8, b.getY() - 13, b.getWidth() + 16, 12, juce::Justification::centred);
            const double v = c.knobs[i]->getValue();
            juce::String t;
            switch (i)
            {
                case 0:
                {
                    const juce::String hz = v >= 1000.0 ? juce::String (v / 1000.0, 1) + "K" : juce::String (juce::roundToInt (v));
                    const int ft = (int) std::lround (proc.param (AutoRollAudioProcessor::fxId (sel, 1).toRawUTF8()));
                    const bool build = proc.param (AutoRollAudioProcessor::fxId (sel, 3).toRawUTF8()) > 0.5f;
                    // 1.5.1: say what the filter DOES: where it starts and where it ends up at the drop
                    t = ft == 0 ? juce::String ("OFF") : ! build ? hz
                      : ft == 1 ? hz + juce::String (juce::CharPointer_UTF8 (" \xe2\x86\x92 OPEN")) : juce::String (juce::CharPointer_UTF8 ("OPEN \xe2\x86\x92 ")) + hz;
                    break;
                }
                case 1: t = v < 0.5 ? juce::String ("OFF") : juce::String (juce::roundToInt (v)) + "%"; break;   // AUTO-PAN amount
                case 2: t = (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + "%"; break;
                case 3: t = (v > 0 ? "+" : "") + juce::String (v, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " ST"; break;
                default: t = juce::String (juce::roundToInt (v)) + "%"; break;
            }
            g.setFont (Fonts::led (10.0f, 0.02f));
            g.setColour (Pal::silkMid);
            g.drawFittedText (t, b.getX() - 16, b.getBottom() - 2, b.getWidth() + 32, 12, juce::Justification::centred, 1, 0.8f);
            g.setFont (Fonts::silkSemi (10.5f, 0.2f));
        }
    }
}

// ── Style browser ────────────────────────────────────────────────────────────
juce::Rectangle<float> StyleBrowser::itemRect (int style) const
{
    const float pad = 16.0f, gap = 10.0f, top = 58.0f, rowH = 34.0f;
    const float colW = ((float) getWidth() - 2 * pad - gap * (numGroups - 1)) / numGroups;
    const int c = styles[style].group;
    int row = 0;
    for (int s = 0; s < style; ++s) if (styles[s].group == c) ++row;
    return { pad + c * (colW + gap), top + row * (rowH + 3.0f), colW, rowH };
}

int StyleBrowser::itemAt (juce::Point<float> p) const
{
    if (closeRect().contains (p)) return -1;
    for (int s = 0; s < numStyles; ++s) if (itemRect (s).contains (p)) return s;
    return -2;
}

void StyleBrowser::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0, 4.0f), 6.0f);
    drawScreen (g, r);
    g.setColour (Pal::accent.withAlpha (0.4f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    const bool u = ed.u();
    const int cur = juce::jlimit (0, numStyles - 1, (int) std::lround (ed.proc.param ("style")));
    g.setFont (Fonts::led (13.0f, 0.14f));
    glowText (g, "PICK A STYLE", { 16.0f, 12.0f, 300.0f, 18.0f }, juce::Justification::centredLeft, Pal::accent);
    if (! u)
    {
        g.setFont (Fonts::silkMed (12.0f, 0.06f));
        g.setColour (Pal::silkLo);
        g.drawText ("Free: TECH HOUSE. The other 13 are in the upgrade.", juce::Rectangle<float> (150.0f, 12.0f, 400.0f, 18.0f), juce::Justification::centredLeft);
    }
    {
        const auto cr = closeRect();
        const bool hot = hover == -1;
        g.setColour (Pal::accent.withAlpha (hot ? 0.16f : 0.06f));
        g.fillRoundedRectangle (cr, cr.getHeight() * 0.5f);
        g.setColour (Pal::accent.withAlpha (hot ? 0.8f : 0.35f));
        g.drawRoundedRectangle (cr.reduced (0.5f), cr.getHeight() * 0.5f, 1.0f);
        g.setFont (Fonts::silkBold (12.0f, 0.2f));
        g.setColour (hot ? Pal::accent : Pal::silkMid);
        g.drawText ("CLOSE", cr, juce::Justification::centred);
    }
    for (int c = 0; c < numGroups; ++c)
    {
        int first = 0;
        while (first < numStyles && styles[first].group != c) ++first;
        if (first >= numStyles) continue;
        const auto ir = itemRect (first);
        g.setFont (Fonts::silkBold (13.0f, 0.22f));
        g.setColour (Pal::silkMid);
        g.drawText (groupNames[c], juce::Rectangle<float> (ir.getX() + 2.0f, 38.0f, ir.getWidth(), 16.0f), juce::Justification::centredLeft);
    }
    for (int s = 0; s < numStyles; ++s)
    {
        const auto ir = itemRect (s);
        const bool on = s == cur, hot = s == hover, locked = ! ar::gate::style (s, u);
        g.setColour (Pal::accent.withAlpha (on ? 0.22f : (hot ? 0.12f : 0.05f)));
        g.fillRoundedRectangle (ir, 4.0f);
        g.setColour (Pal::accent.withAlpha (on ? 0.9f : (hot ? 0.6f : 0.18f)));
        g.drawRoundedRectangle (ir.reduced (0.5f), 4.0f, 1.0f);
        auto t = ir.reduced (10.0f, 3.0f);
        const auto col = locked ? Pal::silkLo : (on || hot ? Pal::accent : Pal::accent.withAlpha (0.85f));
        g.setFont (Fonts::led (13.5f, 0.06f));
        const auto nameRow = t.removeFromTop (t.getHeight() * 0.55f);
        glowText (g, styles[s].name, nameRow, juce::Justification::bottomLeft, col);
        if (locked) padlock (g, { nameRow.getRight() - 10.0f, nameRow.getY() + 3.0f, 9.0f, 11.0f }, Pal::silkLo);
        g.setFont (Fonts::led (9.5f, 0.08f));
        g.setColour ((locked ? Pal::silkLo : Pal::accent).withAlpha (0.6f));
        g.drawText (styles[s].note + juce::String ("  ") + juce::String (juce::roundToInt (styles[s].bpm)), t, juce::Justification::centredLeft, false);
    }
}

void StyleBrowser::mouseMove (const juce::MouseEvent& e)
{
    const int h = itemAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= -1 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (h >= 0 ? juce::String (styles[h].line) + " (" + juce::String (juce::roundToInt (styles[h].bpm)) + " BPM)" : juce::String());
}

void StyleBrowser::mouseDown (const juce::MouseEvent& e)
{
    const int h = itemAt (e.position);
    if (h == -1) { if (onClose) onClose(); return; }
    if (h >= 0 && onPick) onPick (h);
}

void AutoRollAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (styleArea.contains (e.getPosition())) showBrowser (! browser.isVisible());
    else if (browser.isVisible()) showBrowser (false);
    else if (presetBrowser.isVisible()) showPresets (false);
    grabKeyboardFocus();
}

void AutoRollAudioProcessorEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (barArea.contains (e.getPosition()) && (int) std::lround (proc.param ("trigger")) == atBar)
    {
        const float d = w.deltaY > 0 ? 1.0f : w.deltaY < 0 ? -1.0f : 0.0f;
        proc.setParam ("dropBar", juce::jlimit (2.0f, 999.0f, proc.param ("dropBar") + d));
        repaint();
    }
}

bool AutoRollAudioProcessorEditor::keyPressed (const juce::KeyPress& k)
{
    const int s = proc.selectedSlot.load();
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) return timeline.keyPressed (k);   // 1.3: UNDO / REDO edits
    if (k == juce::KeyPress::rightKey || k == juce::KeyPress::leftKey)
    {
        if (! proc.step (s, k == juce::KeyPress::rightKey ? 1 : -1)) openPro ("MORE SOUNDS + DRUM FINDER ARE IN THE UPGRADE");
        refreshAll();
        return true;
    }
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey)
    {
        selectSlot ((s + (k == juce::KeyPress::downKey ? 1 : numSlots - 1)) % numSlots);
        return true;
    }
    return false;
}

juce::AudioProcessorEditor* AutoRollAudioProcessor::createEditor() { return new AutoRollAudioProcessorEditor (*this); }
