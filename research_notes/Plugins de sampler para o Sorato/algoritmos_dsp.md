# DSP algorithms and C/C++ libraries for the Sorato sampler (time-stretch, onsets, tempo, key, sampler DSP), state 2025-2026

Context: Sorato is a personal-study VST3 sampler in C++/JUCE 8 on Windows x64. Each section separates facts checked this session (cited) from inferences. Items marked "[background knowledge, not re-verified]" come from prior knowledge and were not confirmed against a source this session.

## Time-stretch / pitch-shift: which library, licence, quality, real-time vs offline, formants

### Takeaway
For a personal or closed-source build, **Signalsmith Stretch (MIT)** is the best default. It is high quality, header-only C++, has formant control and works in real time, though it is CPU-heavy. **Bungee (MPL-2.0)** is a permissive alternative that is cheaper on CPU and good for varispeed, scratch or reverse playback. **Rubber Band v4 (R3 "Finer" engine)** probably has the best open-source quality and formant preservation, but it is GPL unless you buy a commercial licence. That is fine for personal study and a blocker for closed distribution. **zplane élastique** is the industry standard, but it is SDK-only with negotiated fees, so it is not realistic for a hobby project. Run expensive engines as offline pre-render (or a background thread) and keep a lighter real-time path per voice.

### Cited Findings
**Signalsmith Stretch**
- MIT licence; the repo is a GitHub mirror — [signalsmith-stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch)
- API: `presetDefault(channels, sampleRate)`, `presetCheaper(...)`, `configure(channels, blockSamples, intervalSamples)`, `setTransposeSemitones(semis, tonalityLimit)`, `setFormantFactor()`, a `compensatePitch` flag and `setFormantBase()`, so formant shifting and preservation is built in — [repo README](https://github.com/Signalsmith-Audio/signalsmith-stretch)
- Latency is reported in two halves, `inputLatency()` and `outputLatency()`. Input must be fed slightly ahead, and output arrives slightly behind — [repo README](https://github.com/Signalsmith-Audio/signalsmith-stretch)
- Real-time: without `splitComputation` the library "can occasionally do a large amount of computation at once". That is OK for DAW-style buffering. `splitComputation=true` spreads the work evenly at the cost of one extra interval of output latency — [repo README](https://github.com/Signalsmith-Audio/signalsmith-stretch)
- The algorithm is "computationally heavy". Debug builds are up to 10x slower. Time-stretch sounds best between 0.75x and 1.5x, and pitch shifting handles multiple octaves — [repo README](https://github.com/Signalsmith-Audio/signalsmith-stretch)

**Rubber Band Library**
- v4.0.0 was released on 25 Oct 2024 as "a major release with a new simplified pitch-shifting API". It is licensed under GPL, and distribution in a proprietary app requires a commercial licence (no price listed) — [breakfastquay.com/rubberband](https://breakfastquay.com/rubberband/)
- R3 ("Finer") was introduced in v3.0.0. It gives higher quality than R2 for most material (complex mixes, vocals, soft onsets, bass-heavy music) but uses "much more CPU than the R2 engine" — [Breakfast Quay news 2022](https://breakfastquay.com/news/20220707.html), [CHANGELOG](https://raw.githubusercontent.com/breakfastquay/rubberband/default/CHANGELOG)
- Independent formant shifting is R3 only — [CHANGELOG](https://raw.githubusercontent.com/breakfastquay/rubberband/default/CHANGELOG)
- Start delay at 44.1/48 kHz: R2 Short 512, Default 1024, Long 2048 samples; R3 Short 1280, Default 2048 samples — [Integration FAQ](https://www.breakfastquay.com/rubberband/integration.html)
- Real-time mode is described as "real-time safe". The first calls and the `final` call take longer, so prime and pad outside the audio callback. A "pull" architecture (`available()`, `getSamplesRequired()`) is recommended. The app must handle `getPreferredStartPad` and `getStartDelay` itself in real-time mode — [Integration FAQ](https://www.breakfastquay.com/rubberband/integration.html)
- Recommended flag sets:
  - Vocals in real time: `OptionProcessRealTime | OptionEngineFiner | OptionWindowShort | OptionFormantPreserved | OptionPitchHighConsistency`
  - CPU-limited percussive material (drum loops): `OptionEngineFaster`
  - No CPU limit: `OptionEngineFiner | OptionChannelsTogether`

  Source: [Integration FAQ](https://www.breakfastquay.com/rubberband/integration.html)
- The vendor says commercial licensing is "transparent and affordable even for smaller developers". Apple App Store distribution needs a commercial licence — [search summary of README/why page](https://breakfastquay.com/rubberband/why.html)

**Bungee**
- Licensed under MPL-2.0. Bungee Pro is a commercial upgrade with proprietary algorithms and SIMD optimisations (x86-64, NEON, WASM). The Pro quality claims ("subjective transparency up to infinite time stretch") are vendor claims — [bungee repo](https://github.com/bungee-audio-stretch/bungee)
- Open Bungee is a "simple, fast phase-vocoder-based algorithm with good quality audio output". It processes about 100 grains/s, with parameters updated per grain. It supports continuously changing tempo and pitch, including zero and negative speed (reverse), in real time or offline. There are no published CPU or latency numbers — [bungee repo](https://github.com/bungee-audio-stretch/bungee)
- APIs: granular (`Bungee.h`: `specifyGrain` → `analyseGrain` → `synthesiseGrain` → `next`, with `preroll`) and streaming (`Stream.h`, forward only). Dependencies are Eigen and PFFFT. It expects float audio in [-1, 1], and NaN or Inf values can break the output — [bungee repo](https://github.com/bungee-audio-stretch/bungee)

**SoundTouch**
- Licensed under LGPL v2.1, with a commercial non-LGPL licence on request. Maximum stream latency is about 100 ms. It is real-time capable (historically on a 133 MHz Pentium) — [surina.net/soundtouch](https://www.surina.net/soundtouch/)

**zplane élastique**
- Licensed as an SDK (static libs, C/C++ headers, examples, docs, 3-week evaluation). Fees depend on the licensing model and product, with commercial, server, in-house and academic options — [licensing.zplane.de](https://licensing.zplane.de/licensing)
- Known licensees include PreSonus (élastique Pro in Studio One since v1.5, 2010) and SoundBridge. zplane says it is in "many popular DAWs" without listing them — [zplane search results](https://licensing.zplane.de/news), [SoundBridge listing](https://www.pluginboutique.com/products/17404-SoundBridge-DAW-Lifetime-License)

### Inferences
- Per-voice real-time stretching in a polyphonic sampler is expensive with Signalsmith or Rubber Band R3. A practical design:
  1. Pre-render the stretched or pitched buffer on a background thread whenever BPM or pitch settings change ("warp" mode).
  2. Use classic resampling (pitch and speed linked) for per-note transposition across keys.
  3. Optionally run one real-time stretcher per active voice with a voice limit.

  Bungee's grain model and reverse/zero-speed support suit scratch and scrub features.
- Formant preservation: Rubber Band R3 (`OptionFormantPreserved`) and Signalsmith (`setFormantFactor` with `compensatePitch`) both offer it. Bungee and SoundTouch do not appear to (no formant API was seen in their docs).
- Report latency to the host only if stretching is in the real-time path. For pre-rendered buffers, latency is zero.
- [background knowledge, not re-verified] JUCE 8 has no built-in time-stretcher. Its interpolators (Lagrange, CatmullRom, WindowedSinc) only do linked pitch and speed resampling. PaulStretch (Nasca Octavian Paul's extreme-stretch algorithm, GPL in its original form) is only useful as an offline "ambient freeze" effect. The algorithm (large-window FFT with randomised phases) is simple enough to reimplement yourself.

### Gaps
- Rubber Band commercial licence price: not listed on the pages fetched.
- zplane per-unit or royalty terms: not public.
- No independent, recent (2025-26) blind listening comparison of Signalsmith vs Rubber Band R3 vs Bungee vs élastique was found.
- No CPU benchmark numbers (per voice) were found for any library.

## Onset / transient detection (auto-chopping) and picking "N best slices"

### Takeaway
Implement it yourself in C++. Use log-magnitude spectral flux, or **SuperFlux** (spectral flux with a frequency-axis maximum filter, which cuts vibrato false positives), plus adaptive-threshold peak picking with a minimum inter-onset distance. That is small, permissively ownable code. Use **aubio** (GPL) or **librosa** and **madmom** (Python) only for prototyping or reference. madmom's neural models are CC BY-NC-SA, and Essentia is AGPL.

### Cited Findings
- SuperFlux (Böck & Widmer, DAFx-13, pp. 55-61) is enhanced spectral flux. It applies a maximum filter along frequency to track spectral trajectories and suppress vibrato false positives. It compares each bin against the max-filtered frame from about 2 frames earlier, at 200 fps — [DAFx archive](https://dafx.de/paper-archive/details/0oee-99Z88WL7pSo749gcA), [CPJKU/SuperFlux](https://github.com/CPJKU/SuperFlux), [ISMIR 2013 paper](https://archives.ismir.net/ismir2013/paper/000175.pdf)
- SuperFlux cut false positives by up to 60% on vibrato-heavy material without extra missed onsets. It was evaluated on a mixed set (25,927 onsets), violin (7,677) and solo voice (1,448) — [PHENICX abstract](https://phenicx.upf.edu/node/88.html)
- Reference implementations exist in Python (CPJKU/SuperFlux), librosa (example `plot_superflux.py`) and Essentia (`SuperFluxExtractor`) — [CPJKU/SuperFlux](https://github.com/CPJKU/SuperFlux), [librosa example](https://librosa.org/doc/dev/_downloads/fe9af5e678c8e09462845fbe1c6602cc/plot_superflux.py), [Essentia SuperFluxExtractor](https://essentia.upf.edu/reference/std_SuperFluxExtractor.html)
- aubio is a GPL C library with onset detection ("several methods"), beat/tempo and pitch tracking. It has no required dependencies since v0.4.0, and the copyright line ends at 2018. Commercial use means contacting the author — [aubio.org](https://aubio.org/)
- madmom's source code is BSD, but "all model and data files are distributed under the Creative Commons Attribution-NonCommercial-ShareAlike 4.0 license". Commercial use requires contacting Gerhard Widmer — [madmom repo](https://github.com/CPJKU/madmom)
- Essentia is AGPLv3 for non-commercial use, with a commercial licence from UPF MTG. Some third-party dependencies (GPL/LGPL) cannot be sublicensed — [Essentia licensing](https://essentia.upf.edu/licensing_information.html)

### Inferences
- Recommended slicing pipeline:
  1. Mono mixdown, STFT (about 2048 window, hop of 441 at 44.1 kHz ≈ 100 fps, or 220 for 200 fps).
  2. Log-compressed magnitudes (log(1 + γ|X|)), optionally mapped to about 24 bands per octave.
  3. Positive spectral flux, or SuperFlux with a 3-bin max filter.
  4. Adaptive threshold: local mean or median over a window plus delta, and local maximum over ±w frames.
  5. Enforce a minimum distance (for example 30-50 ms, or a user "sensitivity" in ms).
  6. For "N best slices", sort peaks by ODF height (or by height above the threshold) and greedily take the top N that respect the minimum distance, then sort by time.
  7. Refine each slice start by backtracking to the preceding local energy minimum (librosa's `onset_backtrack` idea), then snap to the nearest zero-crossing within ±1-2 ms.
  8. Apply a short (1-5 ms) fade-in and fade-out at slice boundaries.
- High-frequency content (HFC) is good for percussive material. The complex-domain method is better for soft or pitched onsets. Exposing a "Drums / Tonal" mode switch is cheap.
- Neural onset detectors (Böck's CNN/RNN in madmom) are more accurate, but the model licence is non-commercial. For a personal study build that is acceptable. Run them offline via ONNX Runtime if desired.
- [background knowledge, not re-verified] The canonical survey is Bello, Daudet, Abdallah, Duxbury, Davies & Sandler, "A Tutorial on Onset Detection in Music Signals" (IEEE TSAP 2005). Dixon's "Onset Detection Revisited" (DAFx 2006) found that spectral flux performs as well as or better than more complex functions.

### Gaps
- SuperFlux F-measure figures were not retrieved (they are in the paper PDF).
- No documentation was found on how specific commercial samplers (Ableton Simpler/Slice, Serato Sample, FL Slicex) pick "N best" slices. The pipeline above is an informed inference, not a documented vendor method.
- The aubio onset method list (hfc, complex, specflux, energy, phase, kl, mkl, specdiff) was not confirmed on the fetched page.

## Tempo / beat tracking

### Takeaway
For offline BPM detection on loaded samples, a self-written onset-strength autocorrelation or comb-filter tempo estimator is enough for loops and is licence-free. For state-of-the-art accuracy, **Beat This!** (MIT code and weights, about 20M or 2M params) can be exported to ONNX and run offline. Note that ONNX export is not documented upstream. BTrack is a real-time causal tracker but is GPLv3.

### Cited Findings
- Beat This! (Foscarin, Schlüter, Widmer, ISMIR 2024). "The code and the published model weights are released under the MIT license". Some training data is copyrighted or under CC terms — [CPJKU/beat_this](https://github.com/CPJKU/beat_this)
- Model sizes: final/fold models about 78 MB each, small models about 8.1 MB. It needs PyTorch 2.0+, einops, soxr and rotary-embedding-torch. DBN post-processing is optional (`--dbn`, needs madmom). The README does not mention ONNX — [CPJKU/beat_this](https://github.com/CPJKU/beat_this)
- GTZAN results:

  | Model | Beat F1 | Downbeat F1 |
  |---|---|---|
  | Beat This, no DBN | 89.1 ± 0.3 | 78.3 ± 0.4 |
  | Small model | 88.8 | 77.2 |
  | Beat This with DBN | 88.1 | 77.4 |
  | Prior SOTA (Hung et al., with DBN) | 88.7 | 75.6 |

  Source: [arXiv 2407.21658](https://arxiv.org/html/2407.21658v1)
- Model details: the main model has about 20M params, the small one about 2M. Input is a 128-bin mel spectrogram (30 Hz-10 kHz) at 22.05 kHz mono, hop 441 (50 fps). It processes 30 s excerpts, and longer audio is split and concatenated. The architecture alternates convolutions and transformers — [arXiv 2407.21658](https://arxiv.org/html/2407.21658v1)
- Dropping the DBN hurts the continuity metrics CMLt and AMLt — [JKU research page](https://research.jku.at/en/publications/beat-this-accurate-beat-tracking-without-dbn-postprocessing/)
- BTrack is a GPLv3 "causal beat tracking algorithm intended for real-time use". It is C++ and processes audio frame by frame (`processAudioFrame`, `beatDueInCurrentFrame`). It depends on libsamplerate plus FFTW or the bundled Kiss FFT. No accuracy figures are in the README — [BTrack](https://github.com/adamstark/BTrack)
- madmom's DBN beat tracker has BSD code, but its models are CC BY-NC-SA 4.0 — [madmom](https://github.com/CPJKU/madmom)
- Essentia (which includes `RhythmExtractor2013`) is AGPLv3 or commercial — [Essentia licensing](https://essentia.upf.edu/licensing_information.html)

### Inferences
- A sampler mostly needs the BPM of a loop plus a downbeat or first-beat offset, not full beat tracking.
- Cheap method:
  1. Compute the onset strength envelope (reuse the ODF from slicing).
  2. Autocorrelate it, or run a comb-filter bank over 60-200 BPM.
  3. Weight with a log-Gaussian tempo prior centred about 120 BPM.
  4. Prefer candidates where loop length / beat period is near an integer power of 2 bars.
  5. Resolve octave errors (half or double) with a user "x2 / ÷2" button.
- Loop-length heuristic: if the sample is a trimmed loop, BPM = 60 × beats / duration for beats in {4, 8, 16, 32}. Choosing the candidate closest to the ACF estimate is very robust.
- Beat This in C++: export the PyTorch model to ONNX (the transformer with rotary embeddings may need opset ≥ 17 and some tweaks), compute the mel front-end in C++, and run ONNX Runtime on a background thread. Never run it on the audio thread. The small 2M model is more than enough for samples.

### Gaps
- No upstream ONNX export of Beat This was found. Feasibility is an inference.
- No accuracy figures were found for BTrack, Essentia RhythmExtractor2013 or plain ACF tempo on a common dataset during this session.

## Musical key detection

### Takeaway
A self-implemented chroma (HPCP or constant-Q) plus key-profile correlation is simple and licence-free. Use EDM-derived profiles (edma, edmm, bgate) for electronic or loop material, and Krumhansl or Temperley as alternatives. Expect about 58-64% exact accuracy on EDM (GiantSteps). A CNN (Korzeniowski) reaches about 68% exact and 74.3 weighted MIREX. libKeyFinder is GPLv3, and Essentia is AGPL.

### Cited Findings
- Essentia's `KeyExtractor` `profileType` options: diatonic, krumhansl, temperley, weichai, tonictriad, temperley2005, thpcp, shaath, gomez, noland, faraldo, pentatonic, edmm, edma, bgate (default) and braw — [Essentia KeyExtractor](https://essentia.upf.edu/reference/std_KeyExtractor.html)
- Essentia's edma and bgate profiles are derived from electronic dance music, Temperley's from classical scores. Essentia also outputs the strength gap between the best and second-best key, which serves as a confidence signal — [arXiv 2501.12907 (search summary)](https://export.arxiv.org/pdf/2501.12907)
- GiantSteps key results (604 Beatport 2-minute previews):

  | System | Weighted MIREX | Exact accuracy |
  |---|---|---|
  | Korzeniowski & Widmer CNN | 74.3 | 67.9% |
  | Faraldo EDMM (hand-tuned) | 70.1 | 63.7% |
  | EDMA | 65.6 | 57.8% |
  | QM (Bach profiles) | 50.4 | 39.6% |
  | EDMT (classical profiles) | 44.6 | 33.6% |

  The authors note they used a stricter "fifth" criterion than Faraldo — [End-to-End Musical Key Estimation Using a CNN](https://ar5iv.arxiv.org/html/1706.02921)
- MIREX weighted score: 1.0 for the correct key, 0.5 for a fifth away, 0.3 for relative major/minor, 0.2 for parallel — [arXiv 2501.12907](https://export.arxiv.org/pdf/2501.12907)
- A recent self-supervised key model reaches a 73.2% MIREX score, on par with the supervised SOTA of 73.1% — [arXiv 2501.12907](https://export.arxiv.org/pdf/2501.12907)
- Faraldo's EDM key experiments (source of the edma/edmm profiles) are available as Python scripts — [angelfaraldo/edmkey](https://www.github.com/angelfaraldo/edmkey)
- libKeyFinder is a small C++11 library, GPL-3.0-or-later. It needs FFTW3. Maintenance passed to Mixxx in 2020 (used since Mixxx 2.3). No accuracy figures are in the README — [mixxxdj/libkeyfinder](https://github.com/mixxxdj/libkeyfinder)

### Inferences
- Implementation for Sorato:
  1. Downmix and resample to about 11-22 kHz.
  2. Compute a constant-Q or STFT-peak chroma over 50 Hz-5 kHz with tuning estimation.
  3. Average or median chroma over the sample.
  4. Correlate with 24 rotated major and minor profiles (edma for EDM, Temperley for others).
  5. Report the top key plus confidence, and show "ambiguous" for short one-shots.
- For one-shots (single notes or chords), pitch or chord detection (YIN/pYIN or chroma template) is more useful than key detection.
- FFTW (needed by libKeyFinder) is GPL unless you buy a commercial licence. For a self-contained Windows build, JUCE's `dsp::FFT` or PFFFT avoids that dependency [background knowledge, not re-verified].

### Gaps
- No head-to-head GiantSteps accuracy for libKeyFinder vs Essentia bgate was found.
- No 2025-26 neural key detector with permissive weights and a C++ or ONNX path was confirmed.

## Other sampler DSP needs (resampling, click-free slicing, colour FX, reverb, oversampling)

### Takeaway
Use **r8brain-free-src (MIT)** for high-quality offline sample-rate conversion at load time. Per-voice playback uses cubic Hermite or JUCE's interpolators (windowed-sinc or polyphase for a "HQ" mode). Click-free slicing needs zero-crossing snap plus short fades and voice-steal fades. JUCE 8's `dsp` module covers reverb (Freeverb-style), convolution and oversampling.

### Cited Findings
- r8brain-free-src:
  - MIT licence, with an attribution request ("Sample rate converter designed by Aleksey Vaneev of Voxengo").
  - Header-only `r8b::CDSPResampler`.
  - 2x oversampling plus a bank of 8-30-tap sinc fractional-delay filters.
  - Stop-band attenuation 49-218 dB, transition band 0.5-45%.
  - One instance per channel or stream. Real-time use should be pull-based. Initial latency is removed automatically.
  - Single-precision PFFFT mode is discouraged for critical work.
  - Tested with MSVC on Windows, and a Windows DLL is available.

  Source: [r8brain-free-src](https://github.com/avaneev/r8brain-free-src)

### Inferences
- Load-time pipeline: decode, resample with r8brain to the session rate, then store float. Per-voice playback (pitch via playback rate) uses 4-point cubic Hermite as the default. That is cheap and good enough for most material. A polyphase windowed-sinc (8-16 taps, precomputed table) serves as an "HQ" option. Oversampling or pre-filtering is needed when pitching up a lot, to avoid aliasing.
- Click-free playback:
  - Snap slice points to zero-crossings.
  - Apply a 1-5 ms fade-in and fade-out.
  - Use an equal-power crossfade for loop points (or loop-point crossfade pre-rendering).
  - Apply a short release ramp on voice steal or choke.
  - Smooth parameters with `juce::SmoothedValue`.
- Colour FX:
  - Bitcrush: quantise to 2^bits levels, plus sample-and-hold decimation for rate reduction. Add optional TPDF dither.
  - Saturation: tanh or asymmetric waveshaper inside `juce::dsp::Oversampling` (2-4x) to control aliasing.
  - Tape: saturation + wow/flutter (an LFO-modulated fractional delay) + high-shelf loss + hiss.
- Reverb [background knowledge, not re-verified]:
  - `juce::dsp::Reverb` wraps `juce::Reverb` (a Freeverb-derived algorithm). It is cheap but sounds dated.
  - `juce::dsp::Convolution` supports non-uniform partitioning and loads impulse responses on a background thread. That makes it real-time safe for swapping IRs.
  - Better algorithmic options: an FDN reverb (Signalsmith's "Let's write a reverb" design, MIT examples) or Dattorro plate.
- Real-time safety rules:
  - No allocation, locks or file I/O on the audio thread.
  - Pre-allocate all stretcher, resampler and FFT objects in `prepareToPlay`.
  - Run analysis (onsets, BPM, key, neural models) and offline stretch renders on a worker thread (`juce::ThreadPool`), then swap results in atomically.

### Gaps
- JUCE 8's interpolator classes and dsp::Reverb internals were not re-verified against current docs this session.
- No measured CPU numbers for Hermite vs sinc per voice.

## Licensing summary (closed-source suitability)

### Takeaway
Safe for closed source: Signalsmith Stretch (MIT), Bungee (MPL-2.0, file-level copyleft), r8brain (MIT), Beat This code and weights (MIT), and self-written ODF, ACF and key-profile code. LGPL needs care with dynamic linking: SoundTouch. Only usable under GPL or AGPL, or with a paid licence: Rubber Band, aubio, BTrack, libKeyFinder, Essentia, and FFTW. Non-commercial only: madmom models. Commercial SDK only: zplane élastique.

### Cited Findings

| Library | Licence | Closed-source plugin? | Source |
|---|---|---|---|
| Signalsmith Stretch | MIT | Yes | [repo](https://github.com/Signalsmith-Audio/signalsmith-stretch) |
| Bungee | MPL-2.0 (Pro: commercial) | Yes (modified MPL files must stay open) | [repo](https://github.com/bungee-audio-stretch/bungee) |
| Rubber Band v4 | GPL, or commercial licence | Only with a paid licence | [breakfastquay](https://breakfastquay.com/rubberband/) |
| SoundTouch | LGPL 2.1, or commercial on request | Yes with dynamic linking or a commercial licence | [surina.net](https://www.surina.net/soundtouch/) |
| zplane élastique | Commercial SDK | Yes, paid and negotiated | [zplane licensing](https://licensing.zplane.de/licensing) |
| aubio | GPL | No (contact the author) | [aubio.org](https://aubio.org/) |
| Essentia | AGPLv3, or commercial (UPF) | Only with a commercial licence; third-party deps must be cleared separately | [Essentia licensing](https://essentia.upf.edu/licensing_information.html) |
| madmom | BSD code; models CC BY-NC-SA 4.0 | Code yes, models no | [madmom](https://github.com/CPJKU/madmom) |
| Beat This! | MIT (code + weights) | Yes (training data has other terms) | [beat_this](https://github.com/CPJKU/beat_this) |
| BTrack | GPLv3 | No | [BTrack](https://github.com/adamstark/BTrack) |
| libKeyFinder | GPL-3.0-or-later (needs FFTW3) | No | [libkeyfinder](https://github.com/mixxxdj/libkeyfinder) |
| r8brain-free-src | MIT (attribution requested) | Yes | [r8brain](https://github.com/avaneev/r8brain-free-src) |
| SuperFlux reference | Python reference (CPJKU) | Reimplement the algorithm yourself | [SuperFlux](https://github.com/CPJKU/SuperFlux) |

### Inferences
- Since Sorato is a personal-study project, any of the GPL options can be used as long as it is not distributed closed-source. Building on MIT or MPL components from the start (Signalsmith or Bungee, r8brain, self-written analysis, and optionally Beat This via ONNX Runtime, which is MIT [background knowledge]) keeps the option of a future closed release open.
- JUCE 8 itself is dual-licensed (AGPLv3 or commercial tiers, with a free Starter tier under a revenue cap) [background knowledge, not re-verified]. Check the JUCE licence terms before any distribution.
- A VST3 build also needs the Steinberg VST3 SDK licence. VST3 SDK moved to MIT in 2025 [background knowledge, not re-verified; verify].

### Gaps
- Exact current terms for JUCE 8 licensing and the VST3 SDK licence were not verified this session.
- No Rubber Band or zplane pricing was found.
- Whether madmom-style neural onset models with permissive weights exist (2025-26) was not established.
