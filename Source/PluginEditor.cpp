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

// ── DRUM FINDER folders ──────────────────────────────────────────────────────
FinderPanel::FinderPanel (AutoRollAudioProcessor& p) : proc (p)
{
    for (auto* b : { &addButton, &spliceButton, &diskButton, &rescanButton, &closeButton }) addAndMakeVisible (b);
    addButton.getProperties().set ("lit", true);
    closeButton.onClick = [this] { setVisible (false); };
    addButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Add a sample folder", juce::File::getSpecialLocation (juce::File::userMusicDirectory));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult().isDirectory()) proc.library->addFolder (fc.getResult());
            refresh();
        });
    };
    spliceButton.onClick = [this] { if (auto f = df::DrumLibrary::spliceFolder(); f.isDirectory()) proc.library->addFolder (f); refresh(); };
    diskButton.setClickingTogglesState (false);
    diskButton.onClick = [this] { proc.library->setDiskScan (! proc.library->diskScan()); refresh(); };
    rescanButton.onClick = [this] { proc.library->rescan(); refresh(); };
    proc.library->addChangeListener (this);
    startTimerHz (4);
}

FinderPanel::~FinderPanel() { proc.library->removeChangeListener (this); }

void FinderPanel::show() { refresh(); setVisible (true); toFront (true); }

juce::Rectangle<int> FinderPanel::card() const { return getLocalBounds().withSizeKeepingCentre (660, 470); }

void FinderPanel::refresh()
{
    shown = proc.library->folders();
    removeButtons.clear();
    for (int i = 0; i < juce::jmin (7, shown.size()); ++i)
    {
        auto* b = removeButtons.add (new juce::TextButton ("REMOVE"));
        b->getProperties().set ("pill", true);
        b->getProperties().set ("warn", true);
        const auto path = shown[i];
        b->onClick = [this, path] { proc.library->removeFolder (path); refresh(); };
        addAndMakeVisible (b);
    }
    diskButton.getProperties().set ("lampState", proc.library->diskScan());
    spliceButton.setVisible (df::DrumLibrary::spliceFolder().isDirectory() && ! shown.contains (df::DrumLibrary::spliceFolder().getFullPathName()));
    resized();
    repaint();
}

void FinderPanel::resized()
{
    const auto c = card();
    const int x = c.getX() + 32;
    for (int i = 0; i < removeButtons.size(); ++i) removeButtons[i]->setBounds (c.getRight() - 32 - 84, c.getY() + 132 + i * 30, 84, 22);
    addButton.setBounds (x, c.getBottom() - 66, 150, 46);
    spliceButton.setBounds (x + 160, c.getBottom() - 66, 130, 46);
    diskButton.setBounds (x + 300, c.getBottom() - 66, 140, 46);
    rescanButton.setBounds (x + 450, c.getBottom() - 66, 100, 46);
    closeButton.setBounds (c.getRight() - 32 - 0, c.getY() + 22, 0, 0);
    closeButton.setBounds (c.getRight() - 120, c.getY() + 24, 90, 40);
}

void FinderPanel::mouseDown (const juce::MouseEvent& e) { if (! card().contains (e.getPosition())) setVisible (false); }

void FinderPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));
    const auto c = card().toFloat();
    paintCard (g, c);
    const float x = c.getX() + 32.0f, w = c.getWidth() - 64.0f;
    g.setFont (Fonts::silkSemi (12.0f, 0.34f));
    g.setColour (juce::Colour (0xffa9adb3));
    g.drawText ("99HERTZ", juce::Rectangle<float> (x, c.getY() + 24.0f, w, 14.0f), juce::Justification::centredLeft);
    g.setFont (Fonts::silkBold (28.0f, 0.06f));
    g.setColour (Pal::silk);
    g.drawText ("DRUM FINDER", juce::Rectangle<float> (x, c.getY() + 38.0f, w, 34.0f), juce::Justification::centredLeft);
    g.setFont (Fonts::silkMed (14.0f, 0.03f));
    g.setColour (Pal::silkMid);
    g.drawText ("Add your sample folders once. The same index works in AutoDrums.", juce::Rectangle<float> (x, c.getY() + 76.0f, w, 18.0f),
                juce::Justification::centredLeft);

    const auto st = proc.library->status();
    juce::String line = juce::String (st.sounds) + " SOUNDS INDEXED";
    if (st.scanning) line = "SCANNING  " + juce::String (st.analysed) + " / " + juce::String (juce::jmax (st.toAnalyse, st.found)) + "  (KEEP WORKING, IT RUNS IN THE BACKGROUND)";
    g.setFont (Fonts::led (13.0f, 0.06f));
    glowText (g, line, { x, c.getY() + 100.0f, w, 18.0f }, juce::Justification::centredLeft, Pal::accent);

    auto rows = juce::Rectangle<float> (x - 8.0f, c.getY() + 126.0f, w + 16.0f, 7 * 30.0f + 4.0f);
    drawScreen (g, rows);
    g.setFont (Fonts::led (12.5f, 0.02f));
    if (shown.isEmpty())
    {
        g.setColour (Pal::silkLo);
        g.drawText ("NO FOLDERS YET. ADD YOUR SAMPLES FOLDER (OR SPLICE).", rows.reduced (14.0f, 0.0f).withHeight (34.0f), juce::Justification::centredLeft);
    }
    for (int i = 0; i < juce::jmin (7, shown.size()); ++i)
    {
        g.setColour (Pal::silk);
        g.drawFittedText (shown[i], juce::Rectangle<int> ((int) x + 6, (int) c.getY() + 130 + i * 30, (int) w - 110, 24), juce::Justification::centredLeft, 1, 0.7f);
    }
    if (proc.library->diskScan())
    {
        g.setColour (Pal::silkMid);
        g.drawText ("+ YOUR WHOLE HOME FOLDER (SCAN MY DISK)", juce::Rectangle<float> (x, rows.getBottom() + 6.0f, w, 16.0f), juce::Justification::centredLeft);
    }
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

// ── Timeline ─────────────────────────────────────────────────────────────────
void Timeline::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    drawScreen (g, r);
    auto& proc = ed.proc;
    const auto& plan = proc.uiPlan();
    const double bpb = plan.s.beatsPerBar;
    const double from = plan.s.kick == kickAround ? -2.0 * bpb : -1.0 * bpb, to = plan.len + 2.0 * bpb;
    const auto in = r.reduced (16.0f, 12.0f);
    const float top = in.getY() + 24.0f, bottom = in.getBottom() - 36.0f, hitsH = bottom - top;
    auto X = [&] (double rel) { return in.getX() + (float) ((rel - from) / (to - from)) * in.getWidth(); };
    const bool atBarMode = (int) std::lround (proc.param ("trigger")) == atBar;
    const int dropBar = (int) std::lround (proc.param ("dropBar"));

    // roll + fill regions
    g.setColour (Pal::accent.withAlpha (0.05f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (X (0.0), top, X (plan.len), bottom));
    if (plan.fillStart < plan.len)
    {
        const auto fr = juce::Rectangle<float>::leftTopRightBottom (X (plan.fillStart), top, X (plan.len), bottom);
        if (plan.s.fill == fillGap)
        {
            g.setColour (Pal::screen); g.fillRect (fr);
            g.setColour (Pal::warn.withAlpha (0.35f));
            for (float hx = fr.getX() - fr.getHeight(); hx < fr.getRight(); hx += 7.0f)
                g.drawLine (juce::jmax (fr.getX(), hx), juce::jmin (fr.getBottom(), fr.getBottom() - (fr.getX() - hx)), juce::jmin (fr.getRight(), hx + fr.getHeight()),
                            juce::jmax (fr.getY(), fr.getBottom() - (juce::jmin (fr.getRight(), hx + fr.getHeight()) - hx)), 1.0f);
        }
        else { g.setColour (Pal::warn.withAlpha (0.08f)); g.fillRect (fr); }
        g.setFont (Fonts::led (11.0f, 0.06f));
        g.setColour (Pal::warn);
        g.drawText (fillNames[juce::jlimit (0, 4, plan.s.fill)], juce::Rectangle<float> (fr.getX() - 40.0f, top - 18.0f, fr.getWidth() + 80.0f, 14.0f), juce::Justification::centred);
    }

    // bars
    g.setFont (Fonts::led (10.5f, 0.04f));
    for (int b = (int) std::ceil (from / bpb); b * bpb <= to + 1.0e-6; ++b)
    {
        const float x = X (b * bpb);
        const bool drop = std::abs (b * bpb - plan.len) < 1.0e-6;
        g.setColour (juce::Colours::white.withAlpha (drop ? 0.0f : (b == 0 ? 0.22f : 0.08f)));
        g.drawVerticalLine ((int) x, top, bottom);
        const int span = (int) ((to - from) / bpb);
        const int every = span > 20 ? 4 : span > 10 ? 2 : 1;
        if (((b % every) + every) % every != 0 && ! drop) continue;
        juce::String label = atBarMode ? juce::String (dropBar - plan.s.lengthBars + b) : (b >= 0 ? "+" + juce::String (b) : juce::String (b));
        g.setColour (Pal::silkLo);
        g.drawText (label, juce::Rectangle<float> (x - 20.0f, bottom + 18.0f, 40.0f, 14.0f), juce::Justification::centred);
    }

    // curves: filter (accent) and pitch (silk), drawn over the roll
    juce::Path filt, pit;
    for (int i = 0; i <= 120; ++i)
    {
        const double rel = plan.len * i / 120.0 - (i == 120 ? 1.0e-6 : 0.0);
        const float fx = X (rel);
        const float fy = bottom - hitsH * (float) (std::log (plan.filterHz (rel) / 20.0f) / std::log (60.0f));
        const float py = bottom - hitsH * (float) (plan.s.pitch * std::pow (rel / plan.len, 2.0) / 24.0);
        if (i == 0) { filt.startNewSubPath (fx, fy); pit.startNewSubPath (fx, py); } else { filt.lineTo (fx, fy); pit.lineTo (fx, py); }
    }
    if (plan.s.filter > 0.0f) { g.setColour (Pal::accent.withAlpha (0.35f)); g.strokePath (filt, juce::PathStrokeType (1.4f)); }
    if (plan.s.pitch > 0.0f)
    {
        juce::Path dashed; const float dl[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, pit, dl, 2);
        g.setColour (Pal::silk.withAlpha (0.45f)); g.fillPath (dashed);
    }

    // hits
    const float kickY = bottom + 9.0f;
    for (const auto& e : plan.events)
    {
        if (e.ppq < from || e.ppq > to) continue;
        const float x = X (e.ppq);
        const float db = juce::jlimit (-30.0f, 0.0f, juce::Decibels::gainToDecibels (e.gain, -30.0f));
        const float h = hitsH * (0.12f + 0.88f * (1.0f + db / 30.0f));
        switch (e.slot)
        {
            case kick: if (x > in.getX() + 34.0f) { g.setColour (Pal::silkMid); g.fillEllipse (x - 2.5f, kickY - 2.5f, 5.0f, 5.0f); } break;
            case crash:
                g.setColour (Pal::silk); g.drawLine (x, top - 4.0f, x, bottom, 2.0f);
                break;
            case clap: break;
            case fill: g.setColour (Pal::warn); g.drawLine (x, bottom, x, bottom - h * 0.9f, 2.0f); break;
            default:
                if (e.flags & evReverse)
                {
                    juce::Path ramp; ramp.startNewSubPath (x, bottom); ramp.lineTo (X (plan.len), top + 4.0f); ramp.lineTo (X (plan.len), bottom); ramp.closeSubPath();
                    g.setColour (Pal::warn.withAlpha (0.45f)); g.fillPath (ramp);
                }
                else if (e.flags & evGrace) { g.setColour (Pal::accent.withAlpha (0.5f)); g.drawLine (x, bottom, x, bottom - h * 0.4f, 1.0f); }
                else { g.setColour (Pal::accent.withAlpha (plan.s.fill == fillFlam && e.ppq >= plan.fillStart ? 1.0f : 0.9f)); g.drawLine (x, bottom, x, bottom - h, 1.3f); }
                break;
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawHorizontalLine ((int) bottom, in.getX(), in.getRight());

    // drop marker
    {
        const float x = X (plan.len);
        g.setColour (Pal::accent);
        g.drawLine (x, top - 6.0f, x, bottom + 14.0f, 1.0f);
        g.setFont (Fonts::silkBold (14.0f, 0.12f));
        juce::String dropText = atBarMode ? "DROP  BAR " + juce::String (dropBar) : "DROP";
        glowText (g, dropText, { x + 6.0f, in.getY() - 2.0f, 200.0f, 18.0f }, juce::Justification::centredLeft, Pal::accent);
        if (plan.s.crash) { g.setFont (Fonts::led (10.5f, 0.06f)); g.setColour (Pal::silk); g.drawText ("CRASH", juce::Rectangle<float> (x + 6.0f, top + 2.0f, 60.0f, 12.0f), juce::Justification::centredLeft); }
    }

    // header line
    g.setFont (Fonts::led (12.0f, 0.06f));
    g.setColour (Pal::silkMid);
    const char* rateNames[] = { "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };
    auto rn = [&] (int div) { for (int i = 0, d = 2; i < 6; ++i, d *= 2) if (d == div) return rateNames[i]; return "?"; };
    juce::String head = "ROLL " + juce::String (plan.s.lengthBars) + (plan.s.lengthBars == 1 ? " BAR  " : " BARS  ")
                      + rn (plan.s.startDiv) + " > " + rn (plan.s.endDiv) + (plan.s.curveType == smooth ? "  SMOOTH  " : "  STEPS  ")
                      + juce::String (plan.rollHits) + " HITS";
    if (! atBarMode) head = "MIDI NOTE STARTS THE ROLL  " + head.fromFirstOccurrenceOf ("ROLL ", false, false);
    g.drawText (head, juce::Rectangle<float> (in.getX(), in.getY() - 2.0f, in.getWidth() * 0.55f, 16.0f), juce::Justification::centredLeft);
    g.setFont (Fonts::led (10.5f, 0.06f));
    g.setColour (Pal::silkLo);
    g.drawText ("KICK", juce::Rectangle<float> (in.getX() - 2.0f, kickY - 6.0f, 40.0f, 12.0f), juce::Justification::centredLeft);
    juce::String legend;
    if (plan.s.filter > 0.0f) legend << "FILTER  ";
    if (plan.s.pitch > 0.0f) legend << "- - PITCH +" << juce::String (plan.s.pitch, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") << " ST";
    g.drawText (legend, juce::Rectangle<float> (in.getX(), in.getY() + 14.0f, 300.0f, 12.0f), juce::Justification::centredLeft);

    // playhead
    auto& eng = proc.getEngine();
    if (eng.uiActive.load())
    {
        const double rel = eng.uiRel.load();
        if (rel >= from && rel <= to)
        {
            const float x = X (rel);
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.drawLine (x, top - 6.0f, x, bottom + 14.0f, 1.5f);
        }
    }
}

// ── Slot strips ──────────────────────────────────────────────────────────────
SlotStrip::SlotStrip (AutoRollAudioProcessorEditor& e, int s) : slot (s), ed (e)
{
    for (auto* b : { &key, &modeKey, &prevKey, &nextKey, &similarKey }) addAndMakeVisible (b);
    addAndMakeVisible (level);
    key.setButtonText (slotNames[slot]);
    modeKey.setVisible (slot == fill);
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
            const int cur = (int) std::lround (p.param (slot == kick ? "kick" : "fill"));
            for (int i = 0; i < (slot == kick ? 4 : 5); ++i) m.addItem (i + 1, slot == kick ? kickNames[i] : fillNames[i], true, i == cur);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&key), [this, &p] (int r)
            {
                if (r > 0) p.setParam (slot == kick ? "kick" : "fill", (float) (r - 1));
                ed.refreshAll();
            });
        }
        ed.refreshAll();
    };
    modeKey.onClick = [this, &p]
    {
        if (! ar::gate::extras (ed.u())) { ed.openPro ("END FILLS ARE IN THE UPGRADE"); return; }
        juce::PopupMenu m;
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
    if (slot == fill) { modeKey.setBounds (top.removeFromRight (78)); top.removeFromRight (6); }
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
    if (slot == clap)  on = p.param ("clap") > 0.5f;
    if (slot == crash) on = p.param ("crash") > 0.5f;
    if (slot == kick)  { const int k = (int) std::lround (p.param ("kick")); on = k != kickOff; text = "KICK  " + juce::String (kickNames[k]); }
    if (slot == fill)  { const int f = (int) std::lround (p.param ("fill")); on = f != fillNone; text = "FILL  " + juce::String (fillNames[f]); }
    key.setButtonText (text);
    key.getProperties().set ("lampState", on && (slot == snare || ext));
    key.getProperties().set ("locked", slot != snare && ! ext);
    modeKey.setButtonText (fillLenNames[juce::jlimit (0, 3, (int) std::lround (p.param ("fillLength")))]);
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
    juce::String info = bi.label + (bi.pos >= 0 ? "  " + juce::String (bi.pos + 1) + " / " + juce::String (bi.total) : juce::String());
    if (locked) info = "UPGRADE TO PLAY THIS SOUND";
    g.setFont (Fonts::silkMed (11.5f, 0.06f));
    g.setColour (Pal::silkLo);
    g.drawFittedText (info, scr.reduced (10.0f, 6.0f).removeFromBottom (16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
}

void SlotStrip::mouseDown (const juce::MouseEvent&) { ed.selectSlot (slot); ed.proc.previewSlot (slot); }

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
    : juce::AudioProcessorEditor (p), proc (p), timeline (*this), proPanel (p), finderPanel (p)
{
    laf = std::make_unique<HardwareLookAndFeel>();
    setLookAndFeel (laf.get());
    for (auto* b : { &stylePrev, &styleNext, &licenceButton, &finderButton, &atBarKey, &midiKey, &barMinus, &barPlus,
                     &stepsKey, &smoothKey, &auditionKey })
        addAndMakeVisible (b);
    for (auto& k : lengthKeys) addAndMakeVisible (k);
    addAndMakeVisible (audioKey); addAndMakeVisible (midiOutKey);
    addAndMakeVisible (timeline);
    timeline.setInterceptsMouseClicks (false, false);
    for (int s = 0; s < numSlots; ++s) addAndMakeVisible (strips.add (new SlotStrip (*this, s)));

    auto styleStep = [this] (int d)
    {
        int s = juce::jlimit (0, numStyles - 1, (int) std::lround (proc.param ("style")));
        s = (s + d + numStyles) % numStyles;
        if (! ar::gate::style (s, u())) { openPro ("ALL 5 STYLES ARE IN THE UPGRADE"); return; }
        proc.applyStyle (s);
        refreshAll();
    };
    stylePrev.onClick = [styleStep] { styleStep (-1); };
    styleNext.onClick = [styleStep] { styleStep (1); };
    licenceButton.onClick = [this] { openPro ({}); };
    finderButton.onClick = [this]
    {
        if (! ar::gate::drumFinder (u())) { openPro ("DRUM FINDER IS IN THE UPGRADE"); return; }
        finderPanel.show();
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

    addChildComponent (proPanel);
    addChildComponent (finderPanel);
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
    stepsKey.setBounds (rollX, ctlY + 14, 100, 42);
    smoothKey.setBounds (rollX + 106, ctlY + 14, 100, 42);
    LockSlider* roll[] = { &startKnob, &endKnob, &curveKnob, &velKnob, &swingKnob };
    for (int i = 0; i < 5; ++i) roll[i]->setBounds (rollX + i * 78, ctlY + 92, 76, 96);

    // RISE
    const int riseX = 776;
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

    proPanel.setBounds (getLocalBounds());
    finderPanel.setBounds (getLocalBounds());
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

void AutoRollAudioProcessorEditor::styleMenu()
{
    juce::PopupMenu m;
    const int cur = (int) std::lround (proc.param ("style"));
    for (int i = 0; i < numStyles; ++i)
        m.addItem (i + 1, juce::String (styles[i].name) + (ar::gate::style (i, u()) ? "" : "  (UPGRADE)"), true, i == cur);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (styleArea)), [this] (int r)
    {
        if (r <= 0) return;
        if (! ar::gate::style (r - 1, u())) { openPro ("ALL 5 STYLES ARE IN THE UPGRADE"); return; }
        proc.applyStyle (r - 1);
        refreshAll();
    });
}

void AutoRollAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (styleArea.contains (e.getPosition())) styleMenu();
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
