# StageWide

A bass-safe stereo widener and pseudo-surround enhancer (VST3), made for music
beds under mono dialogue: the music gets wide and enveloping, the bass stays
centred, and the middle of the mix can be gently cleared for the voice.

## Controls

| Control | What it does |
|---|---|
| **Width** (0 - 200 %) | Scales the side signal above the crossover. 100 % = original, 0 % = mono. |
| **Frequency** (40 - 500 Hz, default 210) | Crossover point. Below it the signal is folded to mono ("Safe Bass"); above it the widening applies. Drag the amber marker in the display or turn the knob. Double-click resets. |
| **Safe Bass** | On: everything below the crossover is mono. Off: the bass is left untouched. |
| **Surround** (0 - 100 %) | Adds a decorrelated copy of the mid signal to the side channel for an enveloping, diffuse field. The mono sum is not changed, so it folds down cleanly. Works on mono music too. |
| **Dialogue Space** (0 - 100 %) | Dips the *centre* of the music by up to 8 dB around 2.2 kHz (broad), so a centred voice sits on top without ducking the wide parts of the music. |
| **Headphones / Speakers** | Headphones allows a stronger Surround effect (max 0.8 side/mid). Speakers caps it lower (0.5) because loudspeaker crosstalk makes heavy decorrelation sound phasey. |
| **Mono Check** | Folds the output to mono so you can hear what phones, TVs and laptops will hear. |
| **Input / Output** | +/-24 dB trim. Widening can raise the level slightly, so use Output to compensate. |
| **Bypass** | Click-free bypass. |

Meters: input/output peak meters, a goniometer (vectorscope, mono = vertical line),
and a phase-correlation bar (aim to stay above 0; below 0 means mono playback will lose level).

## Install (Windows)

1. Get `StageWide.vst3` (a folder) - see the build options below.
2. Copy the whole `StageWide.vst3` folder to `C:\Program Files\Common Files\VST3\`.
3. Re-scan plug-ins in your host (Wavelab, VEGAS Pro, DaVinci Resolve / Fairlight).

## Build

### Option A - GitHub Actions (no compiler needed)

1. Create a free GitHub repository and upload this folder's contents.
2. Open the **Actions** tab, choose **Build StageWide (Windows VST3)**, click **Run workflow**.
3. When it finishes, download the **StageWide-VST3-Windows** artifact.

### Option B - build locally

Install Visual Studio 2022 (Community, "Desktop development with C++"), CMake and Git, then:

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target StageWide_VST3
```

The plug-in appears in `build\StageWide_artefacts\Release\VST3\StageWide.vst3`.
JUCE 8.0.6 is downloaded automatically by CMake the first time.

## VST2 (64-bit) - optional

JUCE 8 can build a VST2 `.dll`, but only with Steinberg's VST2 SDK headers, which
Steinberg stopped distributing and no longer licenses to new developers, so they
cannot be bundled here. If you already have them (older VST3 SDK <= 3.6.10, or JUCE 5.3.2):

```
cmake -B build -G "Visual Studio 17 2022" -A x64 -DSTAGEWIDE_VST2_SDK="C:/path/to/vstsdk"
cmake --build build --config Release --target StageWide_VST2
```

`STAGEWIDE_VST2_SDK` must be the folder containing `pluginterfaces/vst2.x/aeffect.h`.
The result is `build\StageWide_artefacts\Release\VST2\StageWide.dll` (x64). Put it in the
VST plug-ins folder your host scans. Note that Audacity 3.2 and later load VST3 directly.

## Signal flow

```
input gain -> Linkwitz-Riley 24 dB/oct crossover (sums back flat)
    LOW  : optional mono fold
    HIGH : mid/side  ->  side += Surround * allpass(mid)  ->  side *= Width ; mid *= dialogue dip
-> low + high -> output gain -> mono check -> bypass crossfade
```

Zero latency. Stereo in / stereo out.

## Developer checks

`cmake -B build-dev -DSTAGEWIDE_BUILD_DEV_TOOL=ON && cmake --build build-dev --target StageWideDev`
then `StageWideDev tests` runs numerical tests of the DSP (crossover flatness, bass-mono
attenuation, width accuracy, mono-sum preservation, bypass) and `StageWideDev shot out.png`
renders the GUI to an image.

## Licence note

Built with JUCE (AGPLv3 / commercial). Using the plug-in yourself is unaffected;
if you distribute the binary to others, the AGPL source-availability terms apply
unless you hold a JUCE commercial licence.
