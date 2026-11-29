# Sorato

A sampler plugin for FL Studio (Windows and macOS). Open a sound, Sorato finds the best places to chop it,
and you play the chops on 16 pads, with the mouse, the computer keyboard, or the piano roll.

A product in development. Built with C++20, JUCE 9 and a React interface shown in the plugin's web view.

**Status: phase 0-3.** Open an old song and Sorato suggests its best 2- or 4-bar loops (ranked, with a preview on loop); choose one and it is chopped automatically onto 16 pads (Hit / Hold / Loop,
pitch, volume), drag chop lines, save with the FL project. Not built yet: stem separation, loop builder, export.
See `reports/` and `docs/PLANO-TECNICO.md` for the plan.

## What you get

| Format | Windows | macOS |
|---|---|---|
| VST3 | `Sorato.vst3` | `Sorato.vst3` (universal: Apple Silicon + Intel, macOS 11+) |
| Standalone | `Sorato.exe` | `Sorato.app` |

In FL Studio the plugin is an instrument. Pads 1-16 answer MIDI notes **36-51** (C3 to D#4 in FL's naming).

## Build

You need CMake 3.22+, Node.js 20+ and a C++ compiler:

* **Windows:** *Build Tools for Visual Studio 2022* (only the "Desktop development with C++" workload,
  no IDE needed) and Ninja or the Visual Studio generator. Open a *Developer PowerShell* so `cl.exe` is on the path.
* **macOS:** Xcode command line tools (`xcode-select --install`).

```sh
cmake --preset release          # downloads JUCE 9.0.6 (and WebView2 on Windows), builds the UI with npm
cmake --build --preset release
```

The plugin appears in `build/Sorato_artefacts/Release/VST3/` and `.../Standalone/`.
`-DSORATO_COPY_PLUGIN=ON` also copies the VST3 to the system VST3 folder.

### Install in FL Studio

* **Windows:** copy `Sorato.vst3` to `C:\Program Files\Common Files\VST3`, then in FL Studio:
  *Options > Manage plugins > Find installed plugins*. In the plugin's wrapper menu, turn on
  *Allow FL Studio to process keyboard presses* if you want Space to still start playback.
* **macOS:** copy `Sorato.vst3` to `~/Library/Audio/Plug-Ins/VST3`. Unsigned builds are blocked by Gatekeeper until you run
  `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Sorato.vst3`.

### Working on the interface

```sh
cd ui
npm install
npm run dev        # http://localhost:5173, a fake backend answers, no plugin needed
```

To see the dev server inside the real plugin: configure with `cmake --preset ui-dev`, set the environment variable
`SORATO_UI_DEV_URL=http://localhost:5173/` and start the Standalone app.

## Layout

```
source/       C++: PluginProcessor (state, jobs), Sampler (voices), Analysis (chops, tempo), SampleLoader, PluginEditor (web view bridge)
ui/           React + TypeScript + Vite
docs/         technical plan
reports/      research on competitors, stem separation, DSP, FL Studio quirks
```

## Rules for the audio thread

`Sampler::process` never allocates, locks or waits. The UI talks to it through a lock-free queue (`postTrigger`) and atomics;
new sounds are swapped in as a raw pointer and the old one is freed on the message thread a few seconds later.

## Digging in a song

Open a song longer than 20 seconds and Sorato does not chop it all. It finds the tempo, lines a bar grid up with the
beat, and ranks bar-aligned loops by groove, volume, how steadily they repeat and how clean the loop seam is.
Click a numbered part to hear it on loop (or drag on the waveform for your own), nudge it by one beat if the "one" is
somewhere else, then **Chop this part**. *Back to the song* returns to the suggestions. Saved with the FL project
(the song's path plus the chosen time range). Assumes a steady tempo; live bands that drift get less accurate parts.

## Tests

```sh
cmake -B build -DSORATO_BUILD_TESTS=ON && cmake --build build --target SoratoTests SoratoFlowTests
build/SoratoTests_artefacts/Release/SoratoTests          # engine: chops, tempo, song suggestions, pads, modes
build/SoratoFlowTests_artefacts/Release/SoratoFlowTests  # whole flow through the real processor, incl. save/restore
```
