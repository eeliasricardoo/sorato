# Music source (stem) separation for Sorato: models, runtimes, and in-plugin integration (Windows, 2025-2026)

## 1. Which models are state of the art, how good they are, and which stems they support (4/6 stems, vocals-only, drum sub-stems)

### Takeaway
The RoFormer family (BS-RoFormer, Mel-Band RoFormer, and newer variants like BS PolarFormer) leads for vocals/instrumental and generally beats HTDemucs, and community RoFormer models top the MVSep leaderboards in 2025. HTDemucs (v4) is still the most practical open *multi-stem* model (4 stems, plus an experimental 6-stem version with guitar and piano). For drum sub-stems, MDX23C-based "DrumSep" models (kick/snare/toms/hh/cymbals) and LarsNet are the available open options. Hi-hat and cymbals are separated poorly by all of them.

### Cited Findings
**HTDemucs (Demucs v4, Meta)**
- htdemucs reaches 9.00 dB SDR on the MUSDB HQ test set. The 9.20 dB figure in the README is for a sparse-attention, per-source fine-tuned variant that was **not released**. The released htdemucs_ft appears at about 9.0 in the README table — [facebookresearch/demucs README](https://github.com/facebookresearch/demucs)
- htdemucs_ft is a bag of 4 per-source fine-tuned models. It is "4 times more time but might be a bit better" — [Demucs README](https://github.com/facebookresearch/demucs)
- htdemucs_6s adds guitar and piano. Guitar is "okay quality". Piano has "a lot of bleeding and artifacts" and is "not working great at the moment" — [Demucs README](https://github.com/facebookresearch/demucs)
- HT models support a maximum segment of 7.8 s, so long audio must be chunked — [Demucs README](https://github.com/facebookresearch/demucs)
- The repo was archived on 2025-01-01 and is "not maintained anymore". Important fixes only go to the fork github.com/adefossez/demucs — [Demucs README](https://github.com/facebookresearch/demucs)
- The ZFTurbo pretrained table (its own eval set, likely MVSep's "multisong", **not MUSDB18**, so not comparable to paper numbers) gives these SDRs:
  - HTDemucs4 4-stem: bass 11.76 / drums 10.88 / vocals 8.24 / other 5.74 (avg 9.16)
  - HTDemucs4 6-stem: bass 11.22 / drums 10.22 / vocals 8.05, with no guitar/piano SDR reported
  - HTDemucs4 FT single-stem: bass 11.96, drums 11.13, vocals 8.38, other 5.85

  Source: [ZFTurbo pretrained_models.md](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md)

**RoFormer family / MDX23C / SCNet (vocals and 4-stem)**
- ZFTurbo vocals SDR (same table and eval set as above):
  - BS PolarFormer 11.00
  - MelBand RoFormer (KimberleyJensen) 10.98
  - BS RoFormer (viperx) 10.87
  - MDX23C 10.17
  - MelBand RoFormer (viperx) 9.67
  - HTDemucs4 (MVSep finetuned) 8.78

  Source: [ZFTurbo pretrained_models.md](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md)
- 4-stem models trained only on MUSDB18-HQ, tested on MUSDB (avg SDR):
  - SCNet XL IHF 10.08 (vocals 11.42, drums 11.81)
  - SCNet XL 9.80
  - SCNet Large 9.70
  - BS RoFormer 9.65 (bass 8.48 / drums 11.61 / vocals 11.08 / other 7.44)
  - MDX23C 7.15

  Source: [ZFTurbo pretrained_models.md](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md)
- BS-RoFormer reports 9.80 dB avg SDR on MUSDB18-HQ. The Moises-Light paper table lists it at 10.66 / 9.49 / 11.31 / 7.73 (avg 9.80) with "72M×4" params — [Moises-Light, arXiv 2510.06785](https://arxiv.org/html/2510.06785v1)
- SCNet reports 9.0 dB mean SDR on MUSDB without extra data. Its large variant reaches 9.69 — [SCNet, arXiv 2401.13276](https://arxiv.org/pdf/2401.13276)
- Comparison caveat: the SCNet paper lists HT Demucs at 7.52 *without extra data*. The 9.00 figure uses 800 extra songs — [SCNet paper](https://arxiv.org/pdf/2401.13276)
- MVSep Synth leaderboard: MVSep's proprietary BS-RoFormer build of 2025-07-20 scores vocals SDR 14.58 / instrumental 14.29. On the "Multisong" dataset it scores 11.89 vocal SDR. These are MVSep's private models, not downloadable weights — [MVSep synth leaderboard](https://mvsep.com/quality_checker/synth_leaderboard?sort=vocals); [MVSep algorithm page](https://mvsep.com/algorithms/34)
- One fine-tune comparison reports Mel-RoFormer as roughly 2x faster than BS-RoFormer, with the quality difference within noise. This is a small 16-song sample, surfaced via a Hugging Face model card in search, so it is weak evidence — [aaatmy/roformer-instrumental-ft (HF)](https://huggingface.co/aaatmy/roformer-instrumental-ft)

**Drum sub-separation**
- DrumSep MDX23C (jarredou) gives kick 16.66 / snare 11.53 / toms 12.33 / hh 4.04 / cymbals 6.36 SDR — [ZFTurbo pretrained_models.md](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md)
- DrumSep MDX23C (aufr33 & jarredou, 6 classes incl. ride/crash) gives kick 14.54 / snare 9.79 / toms 10.63 / hh 3.19 / ride+crash 6.08 — [same](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md)
- DrumSep HTDemucs (inagoy) gives kick 10.52 / snare 6.05 / cymbals 4.68 / toms 5.03 — [same](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md)
- LarsNet (Mezza et al., arXiv 2312.09663, Pattern Recognition Letters 2024):
  - 5 stems (kick, snare, toms, hi-hat, cymbals) from a stereo **drum mix** (so it needs a drums stem first, e.g. from HTDemucs), using a bank of U-Nets
  - Faster than real time
  - ~17.7 dB nSDR on StemGMD (a synthetic, MIDI-rendered dataset, so real-world quality will be lower)
  - Cross-talk into the toms, hi-hat and cymbal tracks

  Source: [arXiv 2312.09663](https://arxiv.org/abs/2312.09663v3)

### Inferences
- For Sorato, a sampler that chops loops and one-shots:
  - 4-stem HTDemucs is a reasonable baseline.
  - A RoFormer model gives clearly better vocals/instrumental.
  - A drums → DrumSep MDX23C chain gives kick/snare/toms one-shots. Expect weak hats/cymbals.
- The 6-stem piano output should not be advertised as reliable.
- SDR numbers across sources are not directly comparable: MUSDB vs MVSep multisong vs synth, and with vs without extra training data.

### Gaps
- I did not verify per-model param counts for Mel-RoFormer/SCNet, the Apollo restoration model's details, or 2026 architectures beyond BS PolarFormer and Moises-Light.
- I did not check the live MVSep 4-stem or drums leaderboards, so search snapshots may be stale.
- I did not confirm whether the ZFTurbo table's eval set is the multisong set. Verify this on the page header.

## 2. Model sizes, memory, and realistic inference speed (CPU vs GPU, 3-4 min song)

### Takeaway
HTDemucs is about 80 MB (f16) per model. A ~3-minute song takes roughly 20-60 s on a fast modern CPU and a few seconds on a discrete GPU. htdemucs_ft is about 4x slower. RoFormer exports are about 250-320 MB and run in about 0.4 s per 8 s chunk on an RTX 5070 via DirectML. Plan for 10 s to a few minutes per song, offline, never in real time on CPU.

### Cited Findings
- demucs.cpp ggml f16 weights:
  - htdemucs 4s: 81 MB
  - htdemucs_6s: 53 MB
  - each htdemucs_ft model: 81 MB (×4)
  - hdemucs_mmi: 160 MB

  The 4s model loads in 0.167 s. The library is "designed for low-memory environments by sacrificing the speed of the Torch implementation" — [sevagh/demucs.cpp](https://github.com/sevagh/demucs.cpp)
- ONNX export of htdemucs_ft:
  - Sizes: about 316 MB per specialist ONNX (fp32), 1.26 GB for the full 4-model bag, and about 75 MB for a quantized vocals-only model
  - Speed on an Apple M4 Pro CPU (ONNX CPU EP), 3-minute song: about 22 s for one specialist and about 88 s for the 4-stem bag, vs about 125 s with PyTorch CPU
  - The CUDA L4 figure of about 6 s is extrapolated, not measured

  Source: [dev.to, "I Exported HT-Demucs FT to ONNX in 2026"](https://dev.to/stevecase430/i-exported-ht-demucs-ft-to-onnx-in-2026-4-blockers-everyone-else-gave-up-on-4f8k)
- Mixxx GSoC 2025 (htdemucs → ONNX), 50 MUSDB tracks (~3.46 h), hardware not stated:
  - CPU: C++ ONNX Runtime 21.24 s per minute of audio vs PyTorch 25.89 s (~18% faster)
  - GPU: Python ORT 1.86 s per minute vs PyTorch 1.70 s

  So a 3.5-minute song takes about 74 s on CPU and about 6.5 s on GPU — [Mixxx GSoC 2025 blog](https://mixxx.org/news/2025-10-27-gsoc2025-demucs-to-onnx-dhunstack/)
- Demucs README: CPU processing is "roughly equal to 1.5 times the duration of the track" (old guidance from older CPUs). GPU needs at least 3 GB, and the defaults use about 7 GB. With 3 GB, use segment 8 — [Demucs README](https://github.com/facebookresearch/demucs)
- BS PolarFormer ONNX (kickvn) reports 0.40 s per 8 s chunk with DirectML on an RTX 5070, using onnxruntime-node 1.30. That is about 9 s for a 3-minute song. The graph needs ORT 1.30 or later with contrib ops — [kickvn/bs-polarformer-onnx (HF)](https://huggingface.co/kickvn/bs-polarformer-onnx)
- silverdaw 4-stem BS-RoFormer ONNX: about 257 MB single fp16 graph — [silverdaw/bs-roformer-rhythm-onnx (HF)](https://huggingface.co/silverdaw/bs-roformer-rhythm-onnx)
- Moises-Light lists BS-RoFormer as "72M×4" params (one 72M model per stem) — [arXiv 2510.06785](https://arxiv.org/html/2510.06785v1)
- Commercial anecdote: about 10 s in Logic's Stem Splitter vs about 70 s in FL Studio's CPU-only separation for the same material (user forum report) — [Image-Line forum](https://forum.image-line.com/viewtopic.php?p=1974669)

### Inferences
- A sensible default is htdemucs (4s, about 80 MB) on DirectML GPU, with CPU fallback. That means about 1 minute on CPU and seconds on GPU.
- Offer "HQ" modes (htdemucs_ft, RoFormer) as opt-in because they cost 4x the time and 3-15x the disk.
- Ship models as separate downloads rather than inside the plugin binary.

### Gaps
- I found no measured VRAM peaks for htdemucs or RoFormer under ORT DirectML on consumer RTX/Radeon cards, and no measured Windows x64 CPU timings (e.g. Ryzen/Intel 8-core) for ORT. Benchmark these locally.

## 3. Weight licenses and restrictions

### Takeaway
Demucs *code* is MIT, but the pretrained weights have no explicit license. Third parties quote the author saying they are "for scientific purposes" only, and they are partly trained on research-only MUSDB18-HQ. Community RoFormer/MDX weights are often labelled MIT, but many are trained on MUSDB18-HQ or unknown data. LarsNet weights are CC BY-NC 4.0. For a personal-study plugin this is acceptable. Redistribution or commercial release needs a re-check.

### Cited Findings
- The Demucs code is MIT, and the README states no separate weights license — [Demucs README](https://github.com/facebookresearch/demucs)
- Multiple third-party sources quote Demucs issue #327: the weights are not covered by MIT and are provided only for scientific purposes. This is secondhand, since the original issue was not fetched — [ContextualWisdomLab/bandscope issue #1181](https://github.com/ContextualWisdomLab/bandscope/issues/1181); [AudioShake blog (a competitor with a commercial interest)](https://audioshake.ai/post/can-demucs-be-used-commercially-musdb18-model-weights-licensing)
- The silverdaw BS-RoFormer ONNX export (ZFTurbo checkpoint trained on MUSDB18-HQ) is labelled MIT. The card itself notes that MUSDB18-HQ terms are research-oriented and that whether they extend to trained weights "is unsettled" — [silverdaw HF](https://huggingface.co/silverdaw/bs-roformer-rhythm-onnx)
- The ZFTurbo pretrained models page states no per-model licenses — [ZFTurbo pretrained_models.md](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md)
- LarsNet weights are CC BY-NC 4.0 — [EdoardoMor/LARS](https://github.com/EdoardoMor/LARS)

### Inferences
- Non-commercial, personal use is low-risk.
- Avoid bundling weights in any public release. Download them on first use with attribution, or let users point to their own files.

### Gaps
- I did not verify the licenses of UVR (Anjok07) model packs, the python-audio-separator model list, or individual RoFormer weights from viperx, KimberleyJensen, and others.

## 4. How to run it in C++ (ONNX Runtime EPs, demucs.cpp, libtorch, OpenVINO, existing plugins)

### Takeaway
There are two viable C++ paths.

- **ONNX Runtime with DirectML (GPU) plus CPU EP.** Use an htdemucs or RoFormer ONNX export. Either do STFT/iSTFT in host C++ or use a graph with real-valued conv-based STFT.
- **sevagh/demucs.cpp.** It uses Eigen and ggml weights, CPU only, MIT, and needs no DLLs.

The key export issue is complex-valued STFT, and it has been solved several ways. DirectML still works but is in "sustained engineering". Microsoft now points new work to Windows ML.

### Cited Findings
- ONNX lacks complex types, and `torch.stft`/`istft` don't export. Mixxx's GSoC rewrote STFT as Conv1d with sin/cos kernels and iSTFT as overlap-add with inverse convolutions, giving a "fully self-contained ONNX model":
  - Parity: MSE below 1e-4, and SI-SDR within 0.1 dB of PyTorch
  - C++ ORT example scripts were in review in PR #7
  - Planned for integration into Mixxx

  Source: [Mixxx GSoC 2025](https://mixxx.org/news/2025-10-27-gsoc2025-demucs-to-onnx-dhunstack/)
- The htdemucs_ft ONNX export hit four blockers:
  - complex STFT, fixed with Conv1d/ConvTranspose1d
  - `fractions.Fraction` segment, cast to float 7.8
  - `random.randrange` in the cross-transformer, hardcoded to shift 0
  - fused `aten::_native_multi_head_attention`, replaced by Linear/bmm/softmax

  Max abs diff vs PyTorch was ≤ 7.4e-4 — [dev.to article](https://dev.to/stevecase430/i-exported-ht-demucs-ft-to-onnx-in-2026-4-blockers-everyone-else-gave-up-on-4f8k)
- sevagh/demucs.onnx is C++ ORT inference for Demucs. It moves STFT/iSTFT out of the network into host C++ (`demucsonnx::stft`) — [sevagh/demucs.onnx](https://github.com/sevagh/demucs.onnx)
- The demucs-onnx PyPI package provides RealSTFT/RealISTFT and exports htdemucs checkpoints with a parity check — [PyPI demucs-onnx](https://pypi.org/project/demucs-onnx/)
- The kickvn htdemucs-onnx export is core-network only. The caller does normalisation, STFT, iSTFT and overlap-add. The input is 343,980 samples (336 frames, n_fft 4096, hop 1024) — [kickvn/htdemucs-onnx (HF)](https://huggingface.co/kickvn/htdemucs-onnx)
- demucs.cpp:
  - C++17, Eigen header-only, ggml-format weights, OpenMP
  - Supports htdemucs, htdemucs_6s, htdemucs_ft and hdemucs_mmi
  - Quality "practically identical to PyTorch"
  - MIT license
  - Build docs are Linux-only, with Windows not mentioned

  Source: [sevagh/demucs.cpp](https://github.com/sevagh/demucs.cpp)
- RoFormer ONNX:
  - ZFTurbo/MSS_ONNX_TensorRT exports BS and Mel-Band RoFormer (opset 17 default), plus TensorRT — [ZFTurbo/MSS_ONNX_TensorRT](https://github.com/ZFTurbo/MSS_ONNX_TensorRT)
  - silverdaw's 4-stem BS-RoFormer uses standard ops only (opset 17, no contrib ops), so it runs on CPU and DirectX 12 GPUs via DirectML. Inputs are spec_real/spec_imag [1,2,1025,801] (n_fft 2048, hop 441, Hann, center=True), with fixed 8 s chunks of 352,800 samples at 44.1 kHz. The host does STFT/iSTFT and overlap-add — [silverdaw HF](https://huggingface.co/silverdaw/bs-roformer-rhythm-onnx)
  - kickvn's Mel-Band RoFormer "deux" uses fp16 weights with fp32 I/O for DirectML/CPU — [kickvn HF](https://huggingface.co/kickvn/mel-band-roformer-deux-ONNX)
  - One export (ep_317) had to be repackaged because ORT could not read band-split sizes from external data — [clementoeee HF](https://huggingface.co/clementoeee/bs-roformer-ep317-onnx)
- DirectML status:
  - Microsoft says DirectML "continues to be supported" but is in sustained engineering. New feature work moved to Windows ML, which offers the same ORT APIs, has been GA since Sept 2025 (Windows App SDK 1.8.1+ or standalone), and picks vendor EPs automatically — [Microsoft DirectML docs](https://learn.microsoft.com/windows/ai/directml); [microsoft/WindowsML](https://github.com/microsoft/WindowsML)
  - The ORT DirectML EP does not support memory pattern optimization or parallel execution, and does not allow multi-threaded `Run` calls on the same session — [ORT DirectML EP docs](https://onnxruntime.ai/docs/execution-providers/DirectML-ExecutionProvider.html)
- Existing plugin precedent: LARS is an open-source JUCE VST3/AU drum-demixing plugin running LarsNet via **LibTorch**. It is in beta and exports 5 WAV stems — [EdoardoMor/LARS](https://github.com/EdoardoMor/LARS)
- Rust precedent: Stemgen uses ONNX Runtime with the Mixxx htdemucs ONNX — [Mixxx GSoC blog](https://mixxx.org/news/2025-10-27-gsoc2025-demucs-to-onnx-dhunstack/)

### Inferences
- Recommended runtime: ONNX Runtime with the DirectML EP, falling back to the CPU EP.
  - Pin a specific ORT build (e.g. Microsoft.ML.OnnxRuntime.DirectML) shipped next to the plugin.
  - Do STFT/iSTFT in C++ for both HTDemucs and RoFormer. This gives one shared DSP path and avoids op-support quirks.
- Zero-DLL alternative: compile demucs.cpp statically into the plugin (CPU only).
- I see no reason to choose libtorch over ORT on Windows: large DLLs, as LARS shows.
- OpenVINO is not researched (see gaps).

### Gaps
- I found no evidence for ggml/GGUF ports of RoFormer, or for OpenVINO MSS benchmarks.
- I did not inspect the internals of Stemroller, UVR or python-audio-separator. They are Python/PyTorch-based apps, so not directly reusable in C++.

## 5. Practical pitfalls inside a DAW plugin (DLL loading, chunking, sample rate, threading, caching)

### Takeaway
The biggest Windows-specific trap is DLL resolution. Windows ships its own (older) onnxruntime.dll in System32, and the host's folder is searched before yours. Load your bundled ORT by full path, use delay-loading with `ORT_API_MANUAL_INIT`, and never call process-wide DLL-directory APIs. All models expect 44.1 kHz stereo and fixed-size chunks with overlap-add, and inference must run on a worker thread with results cached on disk.

### Cited Findings
- Recent Windows ships an older onnxruntime.dll (Windows ML) in System32, so rvc-vst3 explicitly loads its bundled copy. It initializes the ORT API on first use (`ORT_API_MANUAL_INIT`) instead of during static init — [rvc-vst3 v0.4.0 release](https://github.com/fredy-four-forty/rvc-vst3/releases/tag/v0.4.0)
- ORT calls into its DLL during static initialization, which defeats `/DELAYLOAD` — [onnxruntime issue #3172](https://github.com/microsoft/onnxruntime/issues/3172)
- LatentAudioVST delay-loads ORT by full path from its own folder — [LatentAudioVST](https://github.com/swimmingyoshi/LatentAudioVST)
- anira notes:
  - a plugin's dependent DLL is still searched in the host's folder
  - it rules out process-wide `SetDefaultDllDirectories`/`AddDllDirectory` inside a plugin, favouring a delay-load hook
  - it proposes prefixed DLL names so host and plugin runtimes coexist

  Source: [anira issue #232](https://github.com/anira-project/anira/issues/232)
- Stray old provider DLLs in the plugin folder (e.g. onnxruntime_providers_cuda.dll) caused DAW crashes — [shirohata/vc-rs vst3 README](https://github.com/shirohata/vc-rs/blob/main/crates/vc-vst3/README.md)
- Heavy DLL initialization under the loader lock stalled a host for seconds — [EqualizerAPO-XT PR #416](https://github.com/115dkk/EqualizerAPO-XT/pull/416)
- Chunk and sample-rate requirements:
  - HTDemucs: 7.8 s maximum segment, so chunk with overlap — [Demucs README](https://github.com/facebookresearch/demucs)
  - RoFormer ONNX: 8 s at 44.1 kHz with host overlap-add — [silverdaw HF](https://huggingface.co/silverdaw/bs-roformer-rhythm-onnx)
  - kickvn htdemucs: 343,980-sample input — [kickvn HF](https://huggingface.co/kickvn/htdemucs-onnx)
- The DirectML EP forbids concurrent `Run` calls on the same session, so serialize on one worker thread — [ORT DirectML docs](https://onnxruntime.ai/docs/execution-providers/DirectML-ExecutionProvider.html)

### Inferences
- Pipeline for Sorato:
  - Resample the source to 44.1 kHz stereo on load (mono → duplicate).
  - Run separation on a `juce::Thread` or ThreadPool job with cancellation and progress.
  - Write stems to a cache keyed by file hash + model id, e.g. under `%LOCALAPPDATA%`.
  - Stream finished chunks to the UI for progressive preview.
  - Create the ORT session lazily, not in the plugin constructor. FL Studio scans and instantiates plugins.

### Gaps
- I found no FL Studio-specific reports of ORT/DirectML conflicts. FL itself may load its own runtime for stem separation, and this is unverified.

## 6. How commercial tools do it (real-time vs offline, local vs cloud)

### Takeaway
DAWs do **offline, local** separation:

- FL Studio: 4 stems, CPU, since 21.2
- Logic Pro: 6 stems, plus drum kit-piece splitting in Logic Pro 13 per a blog
- Ableton Live 12.3 Suite: 4 stems, with High Speed and High Quality modes

DJ apps (Serato, djay Neural Mix, VirtualDJ, Rekordbox) do lower-quality **real-time, on-device** separation. Cloud services (Fadr, MVSep) were not verified here.

### Cited Findings
- FL Studio 21.2 (Oct 2023) added stem separation into drums, bass, instruments and vocals, in Producer Edition and above — [Mixmag](https://mixmag.net/read/fl-studio-21-2-available-download-ai-mastering-stem-separation-tech); [DJ Mag](https://www.djmag.com/tech/fl-studio-adds-stem-separation-and-ai-mastering-new-beta)
- There is no official statement of FL's engine. A forum user *believes* it is HTDemucs and reports it runs CPU-only (~70 s vs ~10 s in Logic) — [Image-Line forum](https://forum.image-line.com/viewtopic.php?p=1974669)
- Ableton Live 12.3 (2025-11-25) added 4-stem separation in Suite, with High Speed vs High Quality modes, and it was improved in 12.4 — [Editors Keys blog](https://www.editorskeys.com/blogs/news/stem-separation-in-2026-which-daw-does-it-best) (blog, not vendor)
- Logic Stem Splitter gives 6 stems. Logic Pro 13 reportedly splits drums into kick/snare/hi-hat/toms/cymbals/other. This is blog-sourced and unverified with Apple — [Editors Keys blog](https://www.editorskeys.com/blogs/news/stem-separation-in-2026-which-daw-does-it-best)
- djay Neural Mix now uses AudioShake technology, running in real time on-device — [AudioShake case study](https://audioshake.ai/case-studies/algoriddim) (vendor)
- VirtualDJ has claimed real-time stems since 2020 (now "Stems 2.0") — [VirtualDJ](https://virtualdj.com/stems/) (vendor)
- Rekordbox 7.2.8+ has real-time on-deck stems — [stemsplit.io blog](https://stemsplit.io/blog/rekordbox-stem-separation)
- Serato DJ Pro introduced Serato Stems in 2023 (real-time on deck). On-device execution was not confirmed by a primary source here — [djing.ai](https://djing.ai/ai-remix-stems-live-dj/)

### Inferences
- For a sampler, the DAW model fits best: offline, local, cached, with an optional fast/HQ toggle. Real-time separation trades quality for latency and isn't needed when slicing samples.

### Gaps
- I have no primary-source details on iZotope RX Music Rebalance, RipX DeepRemix, Fadr (believed cloud plus a local desktop app), or Serato's on-device implementation.
- The Logic Pro 13 drum-splitting claim needs confirmation from Apple.
