# ShiverMill: granular mangler (VST3 / AU / Standalone)

An instrument plugin: load a sound, pick a region, play it from MIDI (or press DRONE).
The grain cloud is split at a crossover. The low band stays solid; the high band goes through
twin tuned combs, a frequency shifter, drive, wavefold, bit crush, downsample and a synced gate.

## What's new in v4

All new controls start switched off or neutral, so every older sound and preset renders exactly as it did in v3 (checked bit for bit).

- **Glitch** (bottom-left panel): tempo-synced stutter and buffer repeat on the mangled bands only. The low end is never glitched. `STEP` is how often it decides whether to start a repeat, `SIZE` is the length of the slice that repeats, `CHANCE` is how likely each step is to repeat, `REVERSE` and `PITCH` add backwards and pitched repeats, `MIX` is how completely a repeat replaces the live sound. The choices depend only on the Seed and the song position, so a bounce repeats exactly.
- **Bed split**: splits the mangled band at `SPLIT` so the lower part (the bed) can differ from the top. `BED CHOP` sets how much of the gates and pattern cuts also reach the bed. `CARVE` ducks the bed whenever the top hits.
- **Separation row**: `BED LEVEL`, `BED WIDTH` and `TOP WIDTH` set the bed and the top apart in volume and stereo width (needs `BED SPLIT` on).
- **Sub Follow**: makes the Sub knob's sine move with the sound. `Rhythm` gates it with the pattern and gates, `Level` rides the grain loudness, `Pitch` follows the comb's pitch movement (LFO sweeps and hit bends). `FOLLOW AMT` sets how strongly.
- **Gate B**: a second gate with its own rate that stacks on the first, for layered rhythms (for example 1/16 with 1/32).
- **Starting points**: Glitch Bed, Stutter Rain, and three gated, separated layers named by what they do: Gate Weave (120 BPM), Loose Grid (87 BPM) and Held Wash (92 BPM). Gate Weave and Loose Grid were tuned against measurements of dense gated mixes (band balance, stereo width per band, how hard each band is gated, gate rates).

### Quality-of-life
- **`?` button** (top left) turns the hover help on or off and remembers it.
- **Undo and redo arrows** with Ctrl+Z, Ctrl+Shift+Z and Ctrl+Y. Knob moves, Randomize, Nudge and presets are all steps.
- **Presets**: the `...` button next to Starting points saves, imports and exports `.smpreset` files (parameters only, never your sound). Presets saved in `Documents/ShiverMill/Presets` appear under "My presets". Dropping `.smpreset` files on the window imports them.
- On/off switches are now proper Off/On parameters (this fixes saved-state restore checks in some hosts). Saved projects still load.
- Downloads carry a version number (`ShiverMill-Windows-VST3_4.0.N`) and the plugin reports the same number to your DAW.
- The window is taller (the shape is still locked, everything scales together).

## Build it

### Option A: let GitHub build it (nothing to install)
1. Create a private GitHub repository and upload the contents of this folder, **including the hidden `.github` folder**.
2. Open the **Actions** tab, choose **build**, then **Run workflow** (it also runs on every push).
3. After it finishes, download **ShiverMill-Windows** or **ShiverMill-macOS** from the run page.

### Option B: build on your computer
Needs CMake 3.22+, Git, and Visual Studio 2022 with "Desktop development with C++" (Windows) or Xcode (macOS).
JUCE 8.0.15 is downloaded automatically.

    cmake -S . -B build
    cmake --build build --config Release --parallel

Results are in `build/ShiverMill_artefacts/` (inside a `Release` folder).

## Install
| | Copy | To |
|-|-|-|
| Windows | `VST3/ShiverMill.vst3` (the whole folder) | `C:\Program Files\Common Files\VST3\` |
| macOS VST3 | `VST3/ShiverMill.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| macOS AU (Logic) | `AU/ShiverMill.component` | `~/Library/Audio/Plug-Ins/Components/` |

On macOS, a downloaded unsigned plugin is blocked until you clear the quarantine flag:
`xattr -cr ~/Library/Audio/Plug-Ins/VST3/ShiverMill.vst3` (same for the `.component`).
Then rescan plugins in your DAW. It appears under **instruments**.

## Using it
**Sample:** LOAD SOUND or drag a file onto the window (WAV, AIFF, FLAC, OGG, MP3; first 10 minutes).
Drag the handles to set start/end, drag inside to slide the region, drag outside it to draw a new one.
Scroll to zoom, Shift+scroll to pan, double-click to zoom to selection. Right-click sets the grain Position.

**Window:** drag the bottom-right corner, or use SIZE. Everything scales together; the size is saved with the project.

**RANDOMIZE** changes grain, mangle and LFO settings. It leaves your selection, low-end split, post controls and
LFO on/off switches alone. **NUDGE** is a small variation. **UNDO** steps back.

**LFOs:** COMB LFO sweeps comb pitch (semitones). SCAN LFO moves the read point around the selection.
Both lock to the DAW's tempo and song position; when stopped they run freely at that tempo.
"Steps (S&H)" on the comb gives jumping metallic pitches.

**Too harsh / not harsh enough:** HARSHNESS first. BITE FREQ moves where it acts, TAME catches only loud peaks,
HIGH CUT and AIR set brightness, HIGH LEVEL balances mangle against low end.

## Pattern, ring and thump (bottom strip)
Added after measuring reference material. Everything here is off or at zero unless a starting point turns it on.
* **PATTERN** chops the high band on an uneven 16-step grid *before* the resonators, so they ring through the gaps.
  The little bar display shows hits, accents and (green) low hits. **From Seed** changes with each Randomize.
* **HIT BEND** kicks the comb pitch on each hit. **NOISE WASH** adds broadband grit on top.
* **RING** is a pair of fixed-pitch metallic resonators with their own tune, interval and decay time.
* **THUMP** is a pitch-dropping low hit that follows the pattern.

The four **Study** starting points were fitted by measurement (band balance, width, chop depth and speed,
resonant peaks, dynamics) with the built-in source. Set your DAW to the tempo in the name. They contain no audio
from any reference, and your own source will change the result.
RANDOMIZE also varies the pattern and ring settings, but only you switch PATTERN on or off.

## Starting recipes
| Goal | Moves |
|-|-|
| Shivering metal stabs | Softness low, Size 20-50 ms, Feedback beyond 90% either direction, Shiver 80%+, gate 1/16 or 1/32 |
| Stretched, tense strings | Scan near 0, Size 150-300 ms, Softness high, Attack and Release long, Space 40% |
| Machine / press | Size under 20 ms, Chaos 0, Comb Tune low, Crush and Downsample up, Sub up |
| Screech | Fold and Drive up, Shift Mix 50%, Comb LFO on Saw Up |

## DAW notes
* Every control is automatable. Pitch bend (+/-2 st) and sustain pedal work.
* Random grains are seeded per note, so a pattern repeats consistently when you bounce.
* Samples up to 2 minutes are stored inside the project. Longer files are referenced by path, so keep them in place.
* DRONE is saved with the project. Turn it off if you don't want sound without MIDI.
* The output has a safety limiter at -0.3 dBFS. Randomizing can still jump in loudness, and a few results are very quiet.

## If it crashes
Run `Standalone/ShiverMill.exe` from the Windows download and click around.
If that also crashes, the fault is in the plugin; if only the DAW crashes, it is in how the two interact.
Windows records details under Event Viewer, Windows Logs, Application (faulting module and exception code).

## Tests
    cmake -S . -B build -DSM_BUILD_TESTS=ON && cmake --build build --config Release
    g++ -std=c++17 -O3 tests/engine_test.cpp -o engine_test && ./engine_test

Verified so far on Linux only: engine tests, VST3 build, loading and playing it in a JUCE VST3 host, state recall
and editor scaling. Windows/macOS builds, the AU, and behaviour inside specific commercial DAWs are untested.

JUCE has its own licence (AGPLv3 or JUCE's commercial/starter terms); check it before distributing the plugin.

## Checks that run on every push
- Engine tests, VST3 host test and a click storm (real mouse events with audio running) on Linux
- pluginval at strictness 10 with seeds 1, 42 and 9001 on Linux and Windows
- The Steinberg VST3 validator on Linux
- Windows and macOS builds (macOS is ad-hoc signed)

Starting points is now a menu grouped as Original, Studies and Gated and glitchy, plus My presets.
