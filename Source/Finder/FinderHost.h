#pragma once
// What DRUM FINDER's browser (FinderPanel, ported from AutoDrums) needs from the plugin around it. In AutoDrums a "lane"
// is a drum lane; in AutoRoll it is a sound slot (snare, clap, crash, kick, fill). Each plugin's processor implements
// this, so FinderPanel.cpp stays the same code in both (only `proc.` calls go through here).
#include <juce_gui_basics/juce_gui_basics.h>
#include "DrumLibrary.h"

struct FinderHost
{
    virtual ~FinderHost() = default;
    juce::SharedResourcePointer<df::DrumLibrary> library;   // one index + folder list per process, shared with AutoDrums

    virtual bool finderUnlocked() const = 0;
    virtual int finderCategory (int lane) const = 0;                    // the df:: category a lane browses
    virtual juce::String finderPath (int lane) const = 0;               // the lane's current file ("" = built-in)
    virtual juce::String finderName (int lane) const = 0;
    virtual df::Features finderFeatures (int lane) const = 0;           // for SIMILAR on a built-in sound
    virtual bool finderLoad (int lane, const juce::File&) = 0;          // swap it into the lane
    virtual void finderPreview (const juce::File&) = 0;                 // hear it once, now
    virtual bool finderPlaying() const = 0;                             // the beat / roll is running
    virtual bool finderLocked (int lane) const = 0;                     // this lane can't take new sounds (free)
    virtual juce::String finderLockedReason() const { return "MORE SOUNDS ARE IN THE UPGRADE"; }
    virtual bool finderCanShuffle() const { return false; }             // SHUFFLE KIT (AutoDrums only)
    virtual void finderShuffle (juce::Random&, std::function<bool (int)>) {}
    virtual juce::String finderVeilText() const
    {
        return "Point it at your sample folders (Splice too). It sorts every sound into kicks, snares, claps, hats and more, "
               "so you can click through them while it plays. Plus SIMILAR.";
    }
};
