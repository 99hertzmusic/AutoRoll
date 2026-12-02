// AutoRoll 1.0 – UI (99Hertz family look: brushed panel, knurled dials, lit keys, LED screens)
#include "PluginEditor.h"
#include "UI/Look.h"

using namespace roll;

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
    const auto f = makeFile();
    if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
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

juce::String Timeline::rateName (int div)
{
    switch (div)
    {
        case 2: return "1/2"; case 4: return "1/4"; case 8: return "1/8"; case 16: return "1/16"; case 32: return "1/32"; case 64: return "1/64";
        case 12: return "1/8T"; case 24: return "1/16T"; case 48: return "1/32T"; default: return "1/" + juce::String (div);
    }
}

Timeline::Timeline (AutoRollAudioProcessorEditor& e) : ed (e) { setWantsKeyboardFocus (true); }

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
    from = 0.0; to = len + 0.5 * bpb;
    inner = getLocalBounds().toFloat().reduced (16.0f, 10.0f);
    headR = inner.withHeight (16.0f);
    toolsR = inner.withTrimmedTop (19.0f).withHeight (14.0f);
    rulerR = inner.withTrimmedTop (36.0f).withHeight (13.0f).withTrimmedLeft (54.0f);
    lanesR = inner.withTrimmedTop (51.0f);
    resetR = { headR.getRight() - 56.0f, headR.getY(), 56.0f, 16.0f };
    redoR = resetR.translated (-52.0f, 0.0f).withWidth (48.0f);
    undoR = redoR.translated (-52.0f, 0.0f);
    gridR = { undoR.getX() - 86.0f, headR.getY(), 82.0f, 16.0f };
    // the roll lane is twice as tall as the others
    const int rollSlot = rollVoice (plan.s);
    float unit = lanesR.getHeight() / (float) (numSlots + 1), y = lanesR.getY();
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
}

float Timeline::xAt (double ppq) const
{
    const float x0 = lanesR.getX() + 54.0f, w = lanesR.getRight() - x0;
    return x0 + (float) ((ppq - from) / juce::jmax (1.0e-9, to - from)) * w;
}

double Timeline::ppqAt (float x) const
{
    const float x0 = lanesR.getX() + 54.0f, w = lanesR.getRight() - x0;
    return from + (double) (x - x0) / juce::jmax (1.0f, w) * (to - from);
}

int Timeline::laneAt (float y) const
{
    for (int s = 0; s < numSlots; ++s) if (y >= laneR[(size_t) s].getY() && y < laneR[(size_t) s].getBottom()) return s;
    return -1;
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

Timeline::Hit Timeline::hitTest (juce::Point<float> pt) const
{
    Hit h;
    if (gridR.contains (pt)) { h.zone = pillGrid; return h; }
    if (undoR.contains (pt)) { h.zone = pillUndo; return h; }
    if (redoR.contains (pt)) { h.zone = pillRedo; return h; }
    if (resetR.contains (pt)) { h.zone = pillReset; return h; }
    for (int i = 0; i < numRates; ++i) if (rateR[(size_t) i].contains (pt)) { h.zone = pillRate; h.index = i; return h; }
    const auto& plan = ed.proc.uiPlan();
    if (rulerR.expanded (0.0f, 3.0f).contains (pt))
    {
        const float xs = xAt (plan.markFrom), xe = xAt (plan.markTo);
        if (std::abs (pt.x - xe) <= 7.0f) { h.zone = markerEnd; return h; }
        if (std::abs (pt.x - xs) <= 7.0f) { h.zone = markerStart; return h; }
        h.zone = ruler; h.ppq = ppqAt (pt.x);
        return h;
    }
    const int slot = laneAt (pt.y);
    if (slot < 0 || pt.x < xAt (from) - 4.0f) return h;
    h.slot = slot; h.ppq = juce::jlimit (0.0, len, ppqAt (pt.x));
    float best = 5.0f;
    for (auto& e : plan.events)
    {
        if (e.slot != slot) continue;
        const float d = std::abs (xAt (e.ppq) - pt.x);
        if (d <= best) { best = d; h.zone = hit; h.ppq = e.ppq; }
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

void Timeline::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    layout();
    press = hitTest (e.position);
    drag = dragNone; gesturePushed = false; movedBy = 0.0;
    auto& proc = ed.proc;
    const bool right = e.mods.isPopupMenu();
    const bool needsEdit = press.zone != none && press.zone != pillGrid;
    if (needsEdit && locked()) { openPro(); press = {}; return; }
    switch (press.zone)
    {
        case pillGrid: showGridMenu(); break;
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
            const double b0 = std::floor (juce::jlimit (0.0, len - 1.0e-6, press.ppq) / bpb) * bpb;
            selectRange (1u << rollVoice (proc.uiPlan().s), b0, juce::jmin (len, b0 + bpb));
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
            boxA = boxB = e.position;
            break;
        case none: clearSelection(); break;
        default: break;
    }
    repaint();
}

void Timeline::mouseDrag (const juce::MouseEvent& e)
{
    auto& proc = ed.proc;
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
    if (drag == dragMove && ! selected.empty())
    {
        double target = pressPpq + (ppqAt (e.position.x) - ppqAt (e.mouseDownPosition.x));
        if (! e.mods.isShiftDown()) target = snap (target, gridQ());   // SHIFT: off the grid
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
        const float dDb = (lastY - e.position.y) * 0.25f;   // 0.25 dB a pixel: the whole range in 120 px
        lastY = e.position.y;
        auto keys = selected;
        if (std::abs (dDb) > 1.0e-4f && proc.edit ([keys, dDb] (Edits& x, const Plan& g) { return changeLevel (x, g, keys, dDb); }, ! gesturePushed))
            gesturePushed = true;
    }
    else if (drag == dragBox)
    {
        boxB = e.position;
        const auto box = juce::Rectangle<float> (boxA, boxB);
        unsigned lanes = 0;
        for (int s = 0; s < numSlots; ++s) if (laneR[(size_t) s].intersects (box) || laneR[(size_t) s].contains (box.getCentre())) lanes |= 1u << s;
        double a = juce::jlimit (0.0, len, ppqAt (box.getX())), b = juce::jlimit (0.0, len, ppqAt (box.getRight()));
        if (! e.mods.isShiftDown()) { a = snap (a, gridQ()); b = snap (b, gridQ()); }
        if (b >= len - gridQ() * 0.5) b = len + 1.0e-3;   // to the drop: the drop hits too
        if (b - a > 1.0e-6) selectRange (lanes, a, b);
        else { selected.clear(); selFrom = selTo = -1.0; }
    }
    else if (drag == dragMarker)
    {
        const auto& plan = proc.uiPlan();
        double t = juce::jlimit (0.0, len, ppqAt (e.position.x));
        const double q = e.mods.isCommandDown() ? gridQ() : e.mods.isShiftDown() ? 1.0 : bpb;   // bars; SHIFT beats; CMD the grid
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
        message (plan.trimmed() ? "PLAYS " + juce::String (plan.markTo - plan.markFrom, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " BEATS BETWEEN THE MARKERS"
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
        if (proc.edit ([] (Edits& x, const Plan& g) { return setMarkers (x, g.len, 0.0, g.len); })) message ("MARKERS RESET: THE WHOLE BUILD PLAYS");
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
    const float gx0 = xAt (0.0), gx1 = lanesR.getRight();
    const float laneTop = lanesR.getY(), laneBot = lanesR.getBottom();
    auto& eng = proc.getEngine();
    const bool live = eng.uiActive.load();
    const double rel = live ? eng.uiRel.load() : -1.0e9;

    // ── header: what the roll is + EDITED, then GRID / UNDO / REDO / RESET
    {
        const char* rn[] = { "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };
        auto rname = [&] (int div, bool trip) { for (int i = 0, d = 2; i < 6; ++i, d *= 2) if (d == div) return juce::String (rn[i]) + (trip && div >= 8 ? "T" : ""); return juce::String ("?"); };
        const int endDiv = juce::jmax (plan.s.startDiv, plan.s.endDiv);
        juce::String head = "ROLL " + juce::String (plan.s.lengthBars) + (plan.s.lengthBars == 1 ? " BAR  " : " BARS  ")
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
        if (isLocked) padlock (g, { gridR.getX() - 16.0f, headR.getY() + 2.0f, 9.0f, 12.0f }, Pal::silkLo);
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
            if (plan.s.filter > 0.0f) legend << (plan.s.filterMode == filterLowPass ? "LOW-PASS OPENS  " : "HIGH-PASS UP  ");
            if (plan.s.pitch > 0.0f) legend << "- - PITCH +" << juce::String (plan.s.pitch, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") << " ST";
            if (plan.s.crash && plan.s.crashBuild > 0) legend << "  1/4 CRASH";
            if (plan.s.kick == kickRollEnd || plan.s.kick == kickRollHit) legend << "  KICK ROLL " << plan.s.kickRollBars << (plan.s.kickRollBars == 1 ? " BAR" : " BARS");
            else if (plan.s.kick == kickBuild) legend << "  KICK BUILD";
            g.setColour (Pal::silkLo);
            g.drawText (legend, toolsR.withWidth (440.0f), juce::Justification::centredLeft);
        }
        juce::String right;
        bool hot = false;
        if (juce::Time::getMillisecondCounterHiRes() < flashUntil) { right = flashText; hot = true; }
        else
        {
            const juce::String sn = hover.slot >= 0 ? juce::String (laneNames[hover.slot]) : juce::String();
            switch (hover.zone)
            {
                case lane:   right = isLocked ? "EDITING IS IN THE UPGRADE" : "CLICK: ADD A " + sn + "   DRAG: SELECT A STRETCH"; break;
                case hit:    right = isLocked ? "EDITING IS IN THE UPGRADE" : "DRAG: MOVE   UP / DOWN: LEVEL   DOUBLE-CLICK: REMOVE"; break;
                case ruler:  right = "CLICK: SELECT THE BAR   DOUBLE-CLICK: RESET THE MARKERS"; break;
                case markerStart: right = "DRAG: WHERE IT STARTS (SHIFT: BEATS)"; break;
                case markerEnd:   right = "DRAG: WHERE IT ENDS (SHIFT: BEATS)"; break;
                case pillGrid: right = "WHERE NEW HITS LAND"; break;
                case pillReset: right = "BACK TO THE STYLE"; break;
                case pillRate: right = "RE-FILL THE STRETCH AT " + rateName (rateDiv (hover.index)); break;
                default: break;
            }
        }
        if (right.isNotEmpty() && selFrom < selTo && ! hot) right = {};   // the step pills need the room
        if (right.isNotEmpty())
        {
            const auto room = toolsR.withLeft (selFrom < selTo ? rateR[numRates - 1].getRight() + 10.0f : toolsR.getX() + 300.0f);
            float f = 10.5f;
            while (f > 8.5f && textWidth (Fonts::led (f, 0.06f), right) > room.getWidth()) f -= 0.5f;
            g.setFont (Fonts::led (f, 0.06f));
            if (hot) glowText (g, right, room, juce::Justification::centredRight, flashWarn ? Pal::warn : Pal::accent);
            else { g.setColour (Pal::silkMid); g.drawText (right, room, juce::Justification::centredRight); }
        }
    }

    // ── lanes: backgrounds + names
    for (int s : laneOrder)
    {
        const auto lr = laneR[(size_t) s];
        g.setColour (juce::Colours::white.withAlpha (s == rollSlot ? 0.035f : 0.018f));
        g.fillRect (lr.withLeft (gx0).reduced (0.0f, 0.5f));
        const bool laneEdited = edits != nullptr && edits->edited[(size_t) s];
        g.setFont (Fonts::led (s == rollSlot ? 10.5f : 9.5f, 0.06f));
        g.setColour (slotColour (s, rollSlot).withAlpha (hover.slot == s ? 1.0f : 0.75f));
        g.drawText (laneNames[s], juce::Rectangle<float> (lr.getX(), lr.getY(), 50.0f, juce::jmin (lr.getHeight(), 14.0f)).withY (lr.getCentreY() - 7.0f), juce::Justification::centredLeft);
        if (laneEdited)
        {
            g.setColour (Pal::accent);
            g.fillEllipse (lr.getX() + 44.0f, lr.getCentreY() - 2.0f, 4.0f, 4.0f);
        }
    }

    // ── grid: bars, beats and (if there's room) the GRID
    {
        const double gq = gridQ();
        const float pxPerQ = (xAt (1.0) - xAt (0.0));
        if (pxPerQ * gq >= 5.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.035f));
            for (double t = 0.0; t <= len + 1.0e-6; t += gq) g.fillRect (xAt (t), laneTop, 1.0f, laneBot - laneTop);
        }
        if (pxPerQ >= 6.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            for (double t = 0.0; t <= len + 1.0e-6; t += 1.0) g.fillRect (xAt (t), laneTop, 1.0f, laneBot - laneTop);
        }
        const int nb = (int) std::round (len / bpb);
        const int every = nb > 12 ? 2 : 1;
        g.setFont (Fonts::led (10.0f, 0.04f));
        for (int b = 0; b <= nb; ++b)
        {
            const float x = xAt (b * bpb);
            g.setColour (juce::Colours::white.withAlpha (b == 0 || b == nb ? 0.22f : 0.12f));
            g.fillRect (x, laneTop, 1.0f, laneBot - laneTop);
            g.fillRect (x, rulerR.getBottom() - 4.0f, 1.0f, 4.0f);
            if (b % every != 0 || b == nb) continue;
            const juce::String label = atBarMode ? juce::String (dropBar - plan.s.lengthBars + b) : juce::String (b + 1);
            g.setColour (Pal::silkLo);
            const bool flag = std::abs (b * bpb - plan.markFrom) < 1.0e-6;   // clear of the START marker's flag
            g.drawText (label, juce::Rectangle<float> (x + (flag ? 10.0f : 3.0f), rulerR.getY() - 1.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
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

    // ── the drop
    {
        const float x = xAt (plan.len);
        g.setColour (Pal::accent);
        g.fillRect (x - 0.5f, rulerR.getY() - 2.0f, 1.5f, laneBot - rulerR.getY() + 2.0f);
        g.setFont (Fonts::silkBold (12.0f, 0.12f));
        glowText (g, atBarMode ? "DROP " + juce::String (dropBar) : juce::String ("DROP"), { x + 5.0f, rulerR.getY() - 2.0f, 80.0f, 14.0f }, juce::Justification::centredLeft, Pal::accent);
    }

    // ── hits: height = level; brightness too. They light up as the playhead passes (smooth decay).
    {
        const float pxPerQ = xAt (1.0) - xAt (0.0);
        for (const auto& e : plan.events)
        {
            if (e.ppq < from - 1.0e-6 || e.ppq > to) continue;
            const auto lr = laneR[(size_t) juce::jlimit (0, numSlots - 1, e.slot)];
            const float x = xAt (e.ppq);
            const float lv = levelOf (e.gain);
            const float maxH = lr.getHeight() - 4.0f;
            const float h = juce::jmax (2.0f, maxH * (0.12f + 0.88f * lv));
            const bool plays = plan.plays (e.ppq);
            const bool sel = isSelected (e.slot, e.ppq);
            float glow = 0.0f;
            if (live && rel >= e.ppq && rel < e.ppq + 0.6) { const float u = (float) ((rel - e.ppq) / 0.6); glow = (1.0f - u) * (1.0f - u); }
            auto c = slotColour (e.slot, rollSlot);
            float alpha = (0.45f + 0.55f * lv) * (plays ? 1.0f : 0.28f);
            if (e.flags & evGrace) alpha *= 0.6f;
            const float bottom = lr.getBottom() - 2.0f;
            if (e.flags & evReverse)
            {
                juce::Path ramp; ramp.startNewSubPath (x, bottom); ramp.lineTo (xAt (plan.len), lr.getY() + 3.0f); ramp.lineTo (xAt (plan.len), bottom); ramp.closeSubPath();
                g.setColour (c.withAlpha (0.35f * alpha)); g.fillPath (ramp);
            }
            const float w = juce::jlimit (1.2f, 4.0f, pxPerQ * 0.0625f * 0.8f) + glow * 1.5f;
            const bool dense = selected.size() > 6;   // many selected: tint them (outlines would merge into a block)
            g.setColour (c.interpolatedWith (juce::Colours::white, juce::jmax (glow * 0.7f, sel && dense ? 0.75f : 0.0f)).withAlpha (juce::jmin (1.0f, alpha + glow * 0.5f + (sel ? 0.3f : 0.0f))));
            g.fillRect (juce::Rectangle<float> (x - w * 0.5f, bottom - h, w, h));
            if (sel && ! dense)
            {
                g.setColour (juce::Colours::white);
                g.drawRect (juce::Rectangle<float> (x - w * 0.5f - 1.5f, bottom - h - 1.5f, w + 3.0f, h + 3.0f), 1.0f);
            }
            else if (hover.zone == hit && hover.slot == e.slot && std::abs (hover.ppq - e.ppq) < keyTol)
            {
                g.setColour (juce::Colours::white.withAlpha (0.5f));
                g.drawRect (juce::Rectangle<float> (x - w * 0.5f - 1.5f, bottom - h - 1.5f, w + 3.0f, h + 3.0f), 1.0f);
            }
        }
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
                          { xAt (e.ppq) + 6.0f, lr.getY() - 2.0f, 70.0f, 13.0f }, juce::Justification::centredLeft, Pal::accent);
            }

    // ── START / END markers: outside them is dimmed (it doesn't play)
    {
        const float xs = xAt (plan.markFrom), xe = xAt (plan.markTo);
        g.setColour (Pal::screen.withAlpha (0.62f));
        if (xs > gx0 + 0.5f) g.fillRect (juce::Rectangle<float>::leftTopRightBottom (gx0, rulerR.getY(), xs, laneBot));
        if (plan.markTo < plan.len - 1.0e-9) g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xe, rulerR.getY(), gx1, laneBot));
        auto marker = [&] (float x, bool start, bool hot)
        {
            const auto c = (hot ? Pal::silk : Pal::accent).withAlpha (isLocked ? 0.5f : 1.0f);
            g.setColour (c.withAlpha (0.55f));
            g.fillRect (x - 0.5f, rulerR.getBottom(), 1.0f, laneBot - rulerR.getBottom());
            juce::Path p;
            const float y0 = rulerR.getY() - 1.0f, y1 = rulerR.getBottom();
            if (start) { p.startNewSubPath (x, y0); p.lineTo (x + 7.0f, y0); p.lineTo (x + 7.0f, y1 - 5.0f); p.lineTo (x, y1); }
            else       { p.startNewSubPath (x, y0); p.lineTo (x - 7.0f, y0); p.lineTo (x - 7.0f, y1 - 5.0f); p.lineTo (x, y1); }
            p.closeSubPath();
            g.setColour (c); g.fillPath (p);
        };
        marker (xs, true, hover.zone == markerStart || (drag == dragMarker && press.zone == markerStart));
        marker (xe, false, hover.zone == markerEnd || (drag == dragMarker && press.zone == markerEnd));
    }

    // ── a box being dragged
    if (drag == dragBox)
    {
        const auto box = juce::Rectangle<float> (boxA, boxB);
        g.setColour (Pal::accent.withAlpha (0.08f)); g.fillRect (box);
        g.setColour (Pal::accent.withAlpha (0.6f)); g.drawRect (box, 1.0f);
    }

    // ── the playhead
    if (live && rel >= from && rel <= to)
    {
        const float x = xAt (rel);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (x - 0.75f, rulerR.getY(), 1.5f, laneBot - rulerR.getY());
    }
}

// ── Slot strips ──────────────────────────────────────────────────────────────
SlotStrip::SlotStrip (AutoRollAudioProcessorEditor& e, int s) : slot (s), ed (e)
{
    for (auto* b : { &key, &modeKey, &prevKey, &nextKey, &similarKey }) addAndMakeVisible (b);
    addAndMakeVisible (level);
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
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&key), [this, &p] (int r)
            {
                if (r == 100) p.setParam ("kickRoll", p.param ("kickRoll") > 0.5f ? 0.0f : 1.0f);
                else if (r > 0) p.setParam (slot == kick ? "kick" : "fill", (float) (r - 1));
                ed.refreshAll();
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
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modeKey), [this, &p, id] (int r)
            {
                if (r > 0) p.setParam (id, (float) (r - 1));
                if (r > 0 && slot == crash && r > 1) p.setParam ("crash", 1.0f);
                ed.refreshAll();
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
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modeKey), [this, &p] (int r)
            {
                if (r > 0) p.setParam ("voice", (float) (r - 1));
                ed.refreshAll();
            });
            return;
        }
        if (! ar::gate::extras (ed.u())) { ed.openPro ("END FILLS ARE IN THE UPGRADE"); return; }
        juce::PopupMenu m;
        m.setLookAndFeel (&ed.getLookAndFeel());
        const int cur = (int) std::lround (p.param ("fillLength"));
        for (int i = 0; i < 4; ++i) m.addItem (i + 1, fillLenNames[i], true, i == cur);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modeKey), [this, &p] (int r)
        {
            if (r > 0) p.setParam ("fillLength", (float) (r - 1));
            ed.refreshAll();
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
}

void SlotStrip::resized()
{
    auto r = getLocalBounds().reduced (6, 6);
    auto top = r.removeFromTop (42);
    if (slot == fill || slot == snare || slot == kick || slot == crash) { modeKey.setBounds (top.removeFromRight (slot == kick ? 70 : slot == crash ? 56 : 78)); top.removeFromRight (6); }
    key.setBounds (top);
    r.removeFromTop (56);
    auto row = r.removeFromTop (38);
    level.setBounds (row.removeFromRight (40).withSizeKeepingCentre (38, 38));
    row.removeFromRight (6);
    prevKey.setBounds (row.removeFromLeft (38));
    row.removeFromLeft (4);
    nextKey.setBounds (row.removeFromLeft (38));
    row.removeFromLeft (4);
    similarKey.setBounds (row);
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
    key.setButtonText (text);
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
    repaint();
}

void SlotStrip::paint (juce::Graphics& g)
{
    auto& p = ed.proc;
    const bool selected = p.selectedSlot.load() == slot;
    auto r = getLocalBounds().toFloat();
    if (selected) { g.setColour (Pal::accent.withAlpha (0.55f)); g.drawRoundedRectangle (r.reduced (1.0f), 7.0f, 1.2f); }
    auto scr = juce::Rectangle<float> (6.0f, 52.0f, r.getWidth() - 12.0f, 50.0f);
    drawScreen (g, scr, 4.0f);
    const auto smp = p.current (slot);
    const auto src = p.source (slot);
    const bool locked = ! p.soundAllowed (slot, src);
    juce::String name = smp != nullptr ? smp->name : "-";
    if (src.path.isNotEmpty() && smp != nullptr && smp->path != src.path) name = juce::File (src.path).getFileNameWithoutExtension() + " (MISSING)";
    g.setFont (Fonts::led (13.5f, 0.02f));
    g.setColour (locked ? Pal::silkLo : Pal::accent);
    g.drawFittedText (name.toUpperCase(), scr.reduced (10.0f, 6.0f).removeFromTop (18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    const auto bi = p.browseInfo (slot);
    juce::String info = bi.label + (bi.pos >= 0 ? "  " + juce::String (bi.pos + 1) + " / " + juce::String (bi.total) : juce::String()) + "   CLICK = FIND";
    if (locked) info = "UPGRADE TO PLAY THIS SOUND";
    g.setFont (Fonts::silkMed (11.5f, 0.06f));
    g.setColour (Pal::silkLo);
    g.drawFittedText (info, scr.reduced (10.0f, 6.0f).removeFromBottom (16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
}

void SlotStrip::mouseDown (const juce::MouseEvent& e)
{
    ed.selectSlot (slot);
    if (e.y >= 52 && e.y <= 102) { ed.openFinder (slot); return; }   // the sound's screen opens DRUM FINDER for this slot
    ed.proc.previewSlot (slot);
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
static constexpr int ctlY = 330, soundsY = 548, bottomY = 772;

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
    for (int s = 0; s < numSlots; ++s) addAndMakeVisible (strips.add (new SlotStrip (*this, s)));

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
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&tripletKey), [this] (int r)
        {
            if (r > 0) proc.setParam ("triplet", (float) (r - 1));
            refreshAll();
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
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&feelKey), [this] (int r)
        {
            if (r > 0) proc.setParam ("velShape", (float) (r - 1));
            refreshAll();
        });
    };
    filterTypeKey.onClick = [this]
    {
        if (! ar::gate::rise (u())) { openPro ("THE FILTER SWEEP IS IN THE UPGRADE"); return; }
        proc.setParam ("filterMode", proc.param ("filterMode") > 0.5f ? 0.0f : 1.0f);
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
    configureKnob (spaceKnob, "space", riseLock, "SPACE IS IN THE UPGRADE");
    configureKnob (widthKnob, "width", riseLock, "WIDTH IS IN THE UPGRADE");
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
    widthKnob.setTooltip ("Hits spread left and right more and more");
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
    startTimerHz (30);
}

AutoRollAudioProcessorEditor::~AutoRollAudioProcessorEditor()
{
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
}

void AutoRollAudioProcessorEditor::updateKeys()
{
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
    const bool lowPass = proc.param ("filterMode") > 0.5f;
    filterTypeKey.setButtonText (lowPass ? "FILTER LOW-PASS OPENS" : "FILTER HIGH-PASS UP");
    filterTypeKey.setToggleState (lowPass, juce::dontSendNotification);
    filterTypeKey.getProperties().set ("locked", ! ar::gate::rise (u()));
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
    for (auto* s : strips) s->refresh();
    repaint();
}

void AutoRollAudioProcessorEditor::timerCallback()
{
    if (seenLicence != proc.licenceVersion.load())
    {
        seenLicence = proc.licenceVersion.load();
        proPanel.licenceChanged();
        renderBackground();
        refreshAll();
    }
    static int tick = 0;
    if (++tick % 6 == 0) { updateKeys(); for (auto* s : strips) s->refresh(); repaint (styleArea); repaint (barArea); }
    timeline.repaint();
}

void AutoRollAudioProcessorEditor::resized()
{
    stylePrev.setBounds (300, 36, 44, 50);
    styleArea = { 352, 30, 420, 62 };
    styleNext.setBounds (780, 36, 44, 50);
    licenceButton.setBounds (W - padX - 260, 38, 260, 46);
    timeline.setBounds (padX, 112, W - 2 * padX, 196);

    // TRIGGER
    atBarKey.setBounds (padX, ctlY + 14, 128, 42);
    midiKey.setBounds (padX + 134, ctlY + 14, 128, 42);
    barArea = { padX, ctlY + 80, 110, 46 };
    barMinus.setBounds (padX + 118, ctlY + 80, 46, 46);
    barPlus.setBounds (padX + 168, ctlY + 80, 46, 46);
    for (int i = 0; i < 5; ++i) lengthKeys[(size_t) i].setBounds (padX + i * 52, ctlY + 154, 48, 40);

    // ROLL
    const int rollX = 346;
    stepsKey.setBounds (rollX, ctlY + 14, 82, 42);
    smoothKey.setBounds (rollX + 86, ctlY + 14, 82, 42);
    tripletKey.setBounds (rollX + 178, ctlY + 14, 112, 42);
    feelKey.setBounds (rollX + 296, ctlY + 14, 108, 42);
    LockSlider* roll[] = { &startKnob, &endKnob, &curveKnob, &velKnob, &swingKnob };
    for (int i = 0; i < 5; ++i) roll[i]->setBounds (rollX + i * 78, ctlY + 92, 76, 96);

    // RISE
    const int riseX = 776;
    filterTypeKey.setBounds (riseX, ctlY + 14, 230, 42);
    LockSlider* rise[] = { &pitchKnob, &filterKnob, &spaceKnob, &widthKnob, &riserKnob };
    for (int i = 0; i < 5; ++i) rise[i]->setBounds (riseX + i * 74, ctlY + 92, 72, 96);

    // SOUNDS
    finderButton.setBounds (W - padX - 160, soundsY - 10, 160, 38);
    const int sw = (W - 2 * padX - 4 * 10) / 5;
    for (int s = 0; s < numSlots; ++s) strips[s]->setBounds (padX + s * (sw + 10), soundsY + 32, sw, 146);

    // BOTTOM
    auditionKey.setBounds (padX, bottomY, 150, 46);
    audioKey.setBounds (W - padX - 320, bottomY, 100, 46);
    midiOutKey.setBounds (W - padX - 214, bottomY, 100, 46);
    outputKnob.setBounds (W - padX - 80, bottomY - 20, 70, 66);
    outputKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    outputKnob.setPopupDisplayEnabled (true, true, this);

    browser.setBounds (padX - 6, 104, W - 2 * padX + 12, 212);   // over the timeline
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
    section ("ROLL", 346, ctlY - 8, 404);
    section ("RISE", 776, ctlY - 8, W - padX - 776);
    section ("SOUNDS", padX, soundsY, W - 2 * padX - 176);

    g.setFont (Fonts::silkSemi (11.0f, 0.24f));
    g.setColour (Pal::silkLo);
    auto label = [&] (const juce::String& t, const juce::Component& c, int dy = -14) { g.drawText (t, c.getX() - 10, c.getY() + dy, c.getWidth() + 20, 14, juce::Justification::centred); };
    label ("START", startKnob); label ("END", endKnob); label ("CURVE", curveKnob); label ("VELOCITY", velKnob); label ("SWING", swingKnob);
    label ("PITCH", pitchKnob); label ("FILTER", filterKnob); label ("SPACE", spaceKnob); label ("WIDTH", widthKnob); label ("RISER", riserKnob);
    g.drawText ("LENGTH (BARS)", padX, ctlY + 138, 260, 14, juce::Justification::centredLeft);
    g.drawText ("DROP BAR", padX, ctlY + 64, 160, 14, juce::Justification::centredLeft);
    g.drawText ("OUTPUT", outputKnob.getX(), bottomY - 36, outputKnob.getWidth(), 14, juce::Justification::centred);
    g.drawText ("DRAG INTO YOUR DAW", audioKey.getX(), bottomY - 18, 206, 14, juce::Justification::centred);
    g.drawText ("STYLE", styleArea.getX(), 14, styleArea.getWidth(), 14, juce::Justification::centred);
    g.setFont (Fonts::silkMed (11.5f, 0.06f));
    g.drawText (juce::CharPointer_UTF8 ("\xe2\x86\x90 \xe2\x86\x92  NEXT / PREV SOUND     \xe2\x86\x91 \xe2\x86\x93  PICK A SLOT"), padX + 110, soundsY, 360, 14, juce::Justification::centredLeft);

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
    g.drawFittedText (styles[st].line, sa.withTrimmedTop (30.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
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
        if (trig == atBar)
        {
            const int startBar = (int) std::lround (proc.param ("dropBar")) - plan.s.lengthBars;
            hint = startBar >= 1 ? "Roll starts bar " + juce::String (startBar) : "Roll starts before bar 1";
        }
        else hint = "A note starts the roll, the drop is " + juce::String (plan.s.lengthBars) + (plan.s.lengthBars == 1 ? " bar" : " bars") + " later";
        g.drawFittedText (hint, juce::Rectangle<int> (padX + 220, ctlY + 80, 100, 46), juce::Justification::centredLeft, 3, 0.8f);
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
    else if (proc.audition.load()) foot = "AUDITION loops the roll while your DAW is stopped. Press play in the DAW to hear it at the drop bar.";
    else if (u()) foot = "Click NEXT while it plays to swap the sound in time. Drop a sample on a slot to use your own.";
    else foot = "Free: the tech house roll, built-in snare, length, rates and velocity. UPGRADE for styles, rises, kick, crash, fills and DRUM FINDER.";
    g.drawFittedText (foot, juce::Rectangle<int> (padX + 166, bottomY + 4, W - 2 * padX - 166 - 336, 38), juce::Justification::centredLeft, 2, 0.8f);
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
