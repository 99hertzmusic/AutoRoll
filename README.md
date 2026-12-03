# AutoRoll

AutoRoll is a host-synced instrument that plays snare rolls and build-ups. Set where the drop is, either a bar ("drop at bar 33") or a MIDI note that starts the roll. Pick a style and it plays the roll: snares that speed up, rise in velocity, pitch, filter, space and width, then the end fill (gap, flam, tom run or reverse snare), a kick roll and crashes on every beat near the end, and a crash on the drop. It never plays a 4/4 kick: the roll ends where your track drops.

AutoRoll is an audio plugin (AU instrument + VST3 on macOS, VST3 on Windows) built with [JUCE](https://juce.com) 8.

Copyright (c) 2026 99 Hertz Limited

## Status (1.4.0)

- 1.4 (3 Dec 2026): per-sound controls and MUTE / SOLO. Click a sound (its box, or its lane's name in the note editor) and its own strip opens: FILTER (off / low-pass / high-pass, CUTOFF, BUILD = sweeps with the build), PAN, SPACE (more or less reverb than the build gives it), TUNE (+ BUILD = rises to it), DRIVE. They run before the global RISE (in series); every change shows on that lane (a curve and a tag). Defaults = the 1.3 sound bit for bit. M / S on every lane and sound box (solo adds up, mute beats solo, ALT = only this, CMD = clear), in the same UNDO history as note edits, 10 ms ramps; they follow playback, AUDITION and both drag-outs. Per-sound controls are the upgrade; MUTE / SOLO are free. CPU with every chain on: 0.63 % vs 0.22 % (trance 16 bars to 1/64).
- 1.3.1 (3 Dec 2026): the START / END markers are a CROP: the stretch between them becomes the roll (START = its bar 1, it plays into the drop; an early END moves it later so it ends on the drop; the drop's crash / kick stay). Non-destructive: the bars outside stay (dimmed, editable) and come back when the markers go back. Zoom: CMD + scroll / pinch around the mouse, scroll to pan, - / + / FIT, auto-scroll while dragging; saved with the session.
- 1.3 (2 Dec 2026): NOTE EDITOR. The screen shows the roll as lanes (CRASH, SNARE, CLAP, PERC, KICK) on a bar / beat grid, each hit's height = its level. Click to add a hit (on the GRID, 1/4 to 1/64 + triplets), drag to move, drag up / down for level, double-click or DELETE to remove, drag a box to select a stretch and STEP it at a new rate (1/4 ... 1/64, 1/8T, 1/16T, 1/32T; levels keep their shape), UNDO / REDO, RESET back to the style. START / END markers on the bar ruler: only the hits between them play, render and drag out. Edits are a layer on the style (`Source/RollEdit.h`): untouched lanes follow the dials; edited lanes keep their hits, lined up to the drop when LENGTH changes; the rises and sounds still apply; a new STYLE clears them (UNDO brings them back). Editing is in the upgrade. Edits save with the session (1.1 / 1.2 sessions load unchanged).
- 1.2 (2 Dec 2026): every style re-made from measurements of real builds (Splice + producer project files, see the review notes). No 4/4 kick in any mode (KICK is now OFF / DROP HIT / BUILD / ROLL / ROLL + HIT). New: KICK ROLL lane (1/8, then 1/16 for the last 2 beats), 1/4 CRASHES before the drop, FEEL (ramp / accents / wave), FILTER LOW-PASS OPENS, and DRUM FINDER's full browser from AutoDrums for every slot. 1.1 sessions load with 1.1's settings, minus the 4/4 kick. Golden renders now pin 1.2.
- 1.1 (2 Dec 2026): 14 styles (9 new: speed garage, bassline, hard dance, techno, jungle / DnB, breaks, afro house, deep / minimal, big room), measured from build/roll loops. New: TRIPLETS (off / end / all), the roll on SNARE / CLAP / PERC, KICK ROLL, kick IN TILL FILL, a style browser (click the STYLE screen), tooltips. The original 5 styles render bit-identically to 1.0 (golden-hash test); styles are append-only.

- Licence id `autoroll`. **It is NOT yet in the server's `LICENCE_PRODUCTS` allowlist.** Add it (and a product row, the plugin_licence_map entry and the sales page `/autoroll`) before launch, or trials and activations will fail.
- AU `aumu ARol Hz99`, bundle id `com.99hertz.autoroll`, accent acid chartreuse `#D4F23C`.
- Windows: `.github/workflows/windows.yml` builds the VST3 and an NSIS installer (`scripts/installer.nsi`) on every push to master.

## Licence

AutoRoll is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License version 3 (AGPLv3). See [LICENSE](LICENSE).

Third-party parts:

- **JUCE** 8.0.13, used under its AGPLv3 open-source licence. Not included in this repo; CMake downloads it at build time (locally `./JUCE` is a symlink).
- **TweetNaCl** (`Source/Licence/tweetnacl.c`, `tweetnacl.h`), public domain.
- **Barlow Condensed** and **Share Tech Mono** fonts (`Resources/Fonts/`), SIL Open Font License 1.1.
- Built-in sounds (`Resources/Sounds/`): 99Hertz's own one-shots only (UK Deep Minimal Tech House Sample Pack, House Drums Volume 1, Tech House Pack, Video Game Jungle Drum Kit; the Hard clap is from the Hard Groove & Rave Drums draft, layered from Sam's own claps). No third-party audio.

## Where things are

- `Source/Features.h`: the free / upgrade split (one table) and the licence id.
- `Source/RollPlan.h`: the roll maths: rate curves (STEPS / SMOOTH), velocity, pitch, filter, space, width, fills, gap, the drop. Pure, unit-tested.
- `Source/RollEdit.h`: 1.3 NOTE EDITOR model: the edit layer, START / END markers (1.3.1: a crop) and every edit operation (add, move, delete, level, SET STEP, reset). Pure, unit-tested.
- `Source/Styles.h`: the 14 styles (what each one sets, its sounds, browser group and note). Append only.
- `Source/RollEngine.h/.cpp`: plays the plan against the host timeline, sample-accurately; cycle loops, jumps, voices, high-pass sweep, reverb, riser, gap.
- `Source/Finder/`: DRUM FINDER. `DrumAnalysis`, `DrumLibrary` and `Centroids` are **byte-identical copies of AutoDrums' module** (keep it that way). `FinderPanel` is AutoDrums' browser with its processor calls routed through `FinderHost.h` (a lane = an AutoRoll slot); keep it in step with AutoDrums' `Source/FinderPanel.cpp`. It uses the same index and folders as AutoDrums: `~/Library/Application Support/99Hertz/AutoDrums/` (`index.bin`, `settings.xml`), so a scan in either plugin works in both. AutoRoll's `Features.h` maps `ad::gate` onto its own gate.
- `Source/Licence/`: the shared 99Hertz licence code (byte-identical to the other plugins).
- `Test/Main.cpp`: offline tests and the demo / screenshot renders.

## Building

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target AutoRoll_VST3      # build the targets one at a time (parallel targets race on lipo)
cmake --build build-release --target AutoRoll_AU
cmake --build build-release --target AutoRoll_Standalone
```

Local installs must be Developer ID signed (ad-hoc builds don't show in Logic):

```sh
codesign --force --deep --options runtime --timestamp -s FA8125446E6A62E807E910BAE5B4463857733BE2 <bundle>
codesign --verify --strict <bundle>
```

Installer: `~/tools/99hertz-toolkit/release-mac.sh AutoRoll com.99hertz.autoroll 1.4.0 build-release/AutoRoll_artefacts/Release dist/AutoRoll-1.4.0-macos.pkg`

Tests:

```sh
cmake -S . -B build-test -DCMAKE_BUILD_TYPE=Release -DAUTOROLL_BUILD_TEST=ON -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build-test --target AutoRollTest
build-test/AutoRollTest_artefacts/Release/AutoRollTest <out-dir> [quick]
build-test/AutoRollTest_artefacts/Release/AutoRollTest styles <out-dir>   # every style as a WAV (8-bar build + drop)
```

The tests use a scratch DRUM FINDER index (`AUTODRUMS_DATA_DIR`), never the real one. The shared licence tests (`Test/LicenceTests.h`) run only when the `HZ_KEY_*` test keys and `HZ_TEST_SERVER` are in the environment.

## Known limits (1.0)

- The drop bar assumes one time signature from bar 1 (tempo changes are fine: the roll is timed in beats).
- MIDI NOTE: the note's start is the roll start; LENGTH sets where the drop is. Note length and pitch are ignored.
