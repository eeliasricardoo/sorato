# Competitive landscape: sampler / sample-chopping plugins and apps (2024-2026), for "Sorato"

Research date: 2026-11-28. About 22 search/fetch calls. Many vendor pages were not fetched in full, so some per-product details are listed under **Gaps** and marked "unverified background knowledge". The report writer should treat those as hypotheses, not facts.

## Q1. What each product does: platform, price, audio input, chop methods, pads, per-pad params, stems, key/BPM, sequencing, FX, export, MIDI, multi-out, USPs

### Takeaway
Serato Sample 2.x is still the closest match to Sorato's concept. It is a single plugin that combines auto "Find Samples" chopping (up to 32 pads), real-time 4-stem separation, key/BPM detection with sync, per-pad pitch/time/filter/envelope/reverse, and multi-out. Since 2023, stem separation has become standard in hosts and grooveboxes (FL Studio 21.2+, Logic 11+, Ableton Live 12.3 Suite, MPC Stems, Maschine 3, Koala). Almost all of them use the same 4-stem split (vocals/drums/bass/other). Only Logic (guitar + piano, 2025) and LALAL.AI's plugin (6 stems locally, 2026) go beyond that.

### Cited Findings

**Serato Sample 2 (core reference competitor)**
- Pricing, as of the 2023 launch: perpetual license $149 or $9.99/month subscription ([MusicRadar](https://musicradar.com/news/serato-sample-2-stem-separation); [Sound On Sound](https://www.soundonsound.com/news/serato-sample-20-now-available)). Sweetwater and Plugin Boutique list $129 ([Sweetwater](https://www.sweetwater.com/store/detail/SeratoSample--serato-sample); [Plugin Boutique](https://www.pluginboutique.com/product/1-Instruments/5-Sampler/4113-Serato-Sample-2)). These prices conflict and depend on the retailer and date. In Nov 2026 the official page showed a 50% Black Friday promo, a Producer Suite subscription or one-time purchase, and a free 30-day trial with no card required ([serato.com/sample](https://www.serato.com/sample)).
- Formats: VST/AU/AAX. Officially supported hosts are Serato Studio, Logic, Ableton, Pro Tools, FL Studio and Maschine ([serato.com/sample](https://www.serato.com/sample)). AAX was added in 2.2.0, and 2.2.0 supports macOS 26 Tahoe (search summary of [serato.com/sample/downloads](https://www.serato.com/sample/downloads)).
- "Find Samples" analyzes the waveform and loads pads with suggested cue points. Version 2.0 raised this from 16 to 32 auto-selected samples ([MusicRadar](https://musicradar.com/news/serato-sample-2-stem-separation); [serato.com/sample](https://www.serato.com/sample)).
- Chop methods: drag cue handles on the waveform (manual), Find Samples (auto), Set Random, and Set Slicer (chops at recurring beat or bar intervals, i.e. a grid). Pad Quantize and Beat Grids lock chops to the beat ([serato.com/sample](https://www.serato.com/sample)).
- Per-pad params: level, filter, attack, release, reverse, key/pitch, time/BPM. Individual pads can be time-stretched while keeping pitch ([serato.com/sample](https://www.serato.com/sample)).
- Stems: real-time separation into acapella, melody, bassline and drums. Version 2.2.0 added individual stem level controls and automation of stems ([serato.com/sample](https://www.serato.com/sample); [MusicRadar](https://musicradar.com/news/serato-sample-2-stem-separation)).
- Key/BPM: detects key and BPM and syncs to the project. Key shifts in semitones plus Detune for microtonal changes. Tempo and pitch can be linked or unlinked. Uses the "Pitch 'n Time" algorithm ([serato.com/sample](https://www.serato.com/sample)).
- MIDI: triggered from hardware, computer keyboard, mouse or piano roll. Has Keyboard Mode (chromatic play), velocity sensitivity and MIDI Learn. Per-pad output routing provides multi-out ([serato.com/sample](https://www.serato.com/sample)).
- Not on the product page: built-in FX beyond filter/envelope/reverse (Hex FX is a separate product in the Producer Suite), an internal sequencer, and audio export/drag-to-DAW ([serato.com/sample](https://www.serato.com/sample)).

**FL Studio native tools (Sorato's host)**
- Stem Separation shipped in FL Studio 21.2 (late 2023) for Producer Edition and above. It splits into vocals, music (other), bass and drums ([Image-Line 21.2 news](https://www.image-line.com/fl-studio-news/fl-studio-21-2-whats-new/); [Sound On Sound](https://www.soundonsound.com/news/fl-studio-212-now-available)).
- FL Studio 2025 (released 2025-07-10) headline features were Loop Starter (genre-based loop generation), improved audio clips (stretch, pitch and reverse from Clip Properties), per-clip audio editing and 500 mixer tracks ([Image-Line FL 2025](https://www.image-line.com/fl-studio-news/fl-studio-2025-whats-new-2)).
- FL Studio 2025.2 (late Nov 2025) added **Fruity Slicer 2**: a redesigned UI, faster slicing and per-slice envelopes, plus "smaller improvements" to stem extraction and DirectWave ([AlternativeTo, 2025-11-27](https://alternativeto.net/news/2025/11/fl-studio-2025-2-adds-fruity-slicer-2-emphasizer-new-genres-and-smarter-tools)).
- Fruity Slicer 2 manual: automatically detects beats and slices them for Piano roll/MIDI triggering. Has detection sensitivity levels and a "Beat" option that makes even, beat-quantized slices regardless of content. A per-slice "Play to end" option plays from the slice to the end of the sample. The filter applies to selected slices or globally ([FL manual: Fruity Slicer 2](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Fruity%20Slicer%202.htm)).
- Slicex: each region can be modulated by one of 8 envelope sets called "Articulators" ([FL manual: Slicex Articulator](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Slicex%20Articulator.htm)). The only recent Slicex change found was a minor fix ("no undo when the sample changes") (search summary of [FL 2025 manual](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_new_25.htm)).
- In 2025.2 the Channel Sampler gained Loop Start/End and a zoomable sample preview. A later build added a Browser option to open samples in Slicer 2 (search summary of the [FL manual "what's new"](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_new_25.htm)).
- In a May 2026 forum thread, users ask Image-Line to update stem separation. A reply says percussion separation is not possible with current tools. This is user discussion, not an official statement ([Image-Line forum](https://forum.image-line.com/viewtopic.php?p=2059849)).

**Ableton Live 12 (Simpler + Drum Rack + Stem Separation)**
- Stem Separation arrived in Live 12.3 and is **Suite only** (not Standard, Intro or Lite). It splits into Vocals, Bass, Drums and Other ([Ableton FAQ](https://help.ableton.com/hc/en-us/articles/23730994755996); [Live manual ch. 22](https://www.ableton.com/en/live-manual/12/stem-separation/)).
- It runs locally. There is a "High Speed" single-pass mode, and on Apple silicon the models add about 2 GB to the install. Each stem becomes a clip on its own track inside a new Group Track ([Ableton FAQ](https://help.ableton.com/hc/en-us/articles/23730994755996); [Live manual](https://www.ableton.com/en/live-manual/12/stem-separation/)).
- Live 12.3 also added Splice integration and the option to reverse Drum Rack samples ([KVR](https://www.kvraudio.com/news/ableton-announces-live-12-3-with-stem-separation-and-splice-integration-64694); [MusicRadar](https://www.musicradar.com/music-tech/stem-separation-splice-integration-ableton-is-playing-catch-up-with-live-12-3-but-its-best-new-features-are-the-ones-hidden-beyond-the-headlines)). Live 12 added Drum Rack sample swapping, which replaces samples with similar ones (search summary of [Ableton all new features](https://www.ableton.com/live/all-new-features/)).
- Live 12.4 (2026) changed stem separation behavior and updated the Drum Sampler device among others ([What's new in Live 12.4](https://help.ableton.com/hc/en-us/articles/26963870210076-What-s-new-in-Live-12-4)).

**Akai MPC (MPC 2/3 software + MPC Stems)**
- MPC Stems is a $9.99 add-on from thempcstore.com that splits into vocals, bass, drums and other. It uses zplane technology: "Stems Pro" in the desktop software and the lighter "Stems Efficient" on standalone units. Processing a 10 s sample takes about 7 s on desktop versus about 22 s standalone, and a 1 min sample about 25 s versus about 1 min 25 s ([MusicRadar, 2024-07-16](https://www.musicradar.com/news/akai-mpc-standalone-stem-separation); [Akai stems page](https://www.akaipro.com/stems)).
- MPC 3.0 adds a UI overhaul, a new mixer, an arrangement mode, disk streaming and support for NI "MPC Edition" Play Series. It works with MPC Stems ([MusicRadar MPC 3](https://musicradar.com/news/akai-pro-mpc-3-software); [NI community](https://community.native-instruments.com/discussion/34014/mpc-3-0-how-will-ni-respond)). One forum user said in July 2025 that MPC 3.0 desktop felt like a "limited beta" (opinion) ([MPC-Forums](https://www.mpc-forums.com/viewtopic.php?p=1895156)).
- A review of the MPC Sample hardware criticized its time-stretching and the lack of DAW export or stems output ([MusicTech](https://musictech.com/reviews/hardware-instruments/akai-mpc-sample-review/)).

**Native Instruments Maschine 3**
- Maschine 3 (2024) has built-in stem separation into drums, bass, vocals and other, powered by iZotope RX technology. MusicRadar rated the quality "generally high" but found the feature "surprisingly hard to find" and called the release "somewhat underwhelming" ([MusicRadar review](https://www.musicradar.com/music-tech/software-apps/musicians-that-have-invested-in-the-platform-over-the-years-deserve-more-than-this-maschine-3-0-software-review)).
- Price is $99, or $69 to upgrade from Maschine 2. It includes an ~8 GB library and adds per-scene tempo and MIDI editing improvements ([NI press](https://www.native-instruments.com/en/press-area/music-production/maschine-3); [Sound On Sound](https://www.soundonsound.com/news/native-instruments-maschine-3-arrives)).

**Koala Sampler (iOS/Android)**
- MPC-style mobile app by Elf Audio. "Split Stems" (May 2022) separates bass, drums, vocals and other, and is included in the $4.99 app price. Users can remove elements and merge the rest back into one file ([MusicTech](https://www.musictech.com/news/gear/koala-sampler-app-separates-stems-in-one-tap/); [Engadget](https://www.engadget.com/koala-sampler-ai-stem-isolation-163536135.html); [MusicRadar](https://www.musicradar.com/news/koala-sampler-split-stems-ios-android)).

**XLN Audio XO**
- No feature updates in 2025, only maintenance: 1.7.3 (2025-03-12), 1.7.5 (2025-04-10) and 1.8.0 "updated platform" (2025-08-12). A 1.8.10 fix for MIDI export with muted lanes is dated 2026-08-18 ([XLN release notes](https://www.xlnaudio.com/release_notes?filter=xo)). KVR users complain about the long gap without features ([KVR forum](https://www.kvraudio.com/forum/viewtopic.php?p=9032082)).

**Logic Pro (Quick Sampler + Stem Splitter)**
- Stem Splitter shipped in Logic Pro 11 with Vocals/Drums/Bass/Other. A May 2025 update added guitar and piano stems. It requires Apple silicon (M1 or later) ([Apple Newsroom, May 2025](https://www.apple.com/newsroom/2025/05/logic-pro-amplifies-beat-making-on-mac-and-ipad-with-advanced-new-capabilities/); [Sound On Sound](https://soundonsound.com/techniques/logic-pro-how-use-stem-splitter); [MusicRadar](https://musicradar.com/how-to/stem-splitter-logic)).
- Quick Sampler Slice mode offers transient, beat or equal divisions plus manual markers, with a Sensitivity control and a per-marker "Respond to Sensitivity" lock. Each slice maps to a key ([Apple Logic iPad guide: Slice mode](https://support.apple.com/guide/logicpro-ipad/slice-mode-lpipda25caca/ipados)).

**Secondary products**
- Output Arcade is a subscription loop-instrument (about $12.99/mo standalone, or $14.99/mo in the Output One bundle, per Dubspot; older sources say $10/mo). It has Sampler Kits with 15 samples, Note Kits, user sample import, about 64k samples and AAX/AU/VST3. Critics call it "not a deep editing sampler" ([Dubspot](https://blog.dubspot.com/plugins/arcade); [Produce Like A Pro](https://producelikeapro.com/blog/arcade-2-output-review/)).
- Splice Create mode builds AI "Stacks" of up to 8 layers from the Splice catalog, key/tempo-matched. Stacks export as stems or as an Ableton/Studio One project, and export requires a subscription. A later update lets you start from your own loop ([Splice blog](https://splice.com/blog/creative-strategies-create-mode/); [MusicRadar](https://musicradar.com/news/splice-create-stacks); [Splice blog: own loop](https://splice.com/blog/?p=32455)).
- Sitala (Decomposer): 16-pad drum sampler. v1 is free (VST/AU/AAX, Win/mac/Linux). Sitala 2.0 ($20) added VST3, Apple Silicon, an MPC-style 4x4 layout, multi-out and MIDI mapping ([KVR news](https://kvraudio.com/news/decomposer-releases-sitala-2-0---16-pad-drum-sampler---apple-silicon-vst3-and-more-58088); [BPB](https://bedroomproducersblog.com/2023/06/28/decomposer-sitala-2/); [KVR forum](https://www.kvraudio.com/forum/viewtopic.php?p=8698230)).
- Samplab 2 is a free tier plus a $9.99/mo paid tier (2023 pricing). It does polyphonic audio-to-MIDI transcription including drums. The paid tier adds unlimited sample length, stereo and advanced warping ([BPB](https://bedroomproducersblog.com/2023/02/08/samplab-2/)).
- LALAL.AI Stem Separator VST launched 2026-02-03. A May 2026 update added **local** 6-stem processing inside the DAW. It requires a Pro subscription ([Magnetic Mag](https://magneticmag.com/2026/02/lalal-ai-launches-its-first-vst-plug-in-for-stem-splitting/); [BPB, 2026-05-22](https://bedroomproducersblog.com/2026/05/22/lalal-ai-plugin/); [Mix](https://www.mixonline.com/technology/news-products/lalal-ais-plug-in-brings-stem-to-daws)).
- Moises has a Stems VST plugin aimed at sampling inside the DAW ([Moises](https://moises.ai/features/stems-vst-plugin)). PEEL STEMS 2 is a real-time 4-stem separator plugin, separation only with no chopping ([Plugin Boutique](https://www.pluginboutique.com/product/3-Studio-Tools/22-Sound-Editor/17586-PEEL-STEMS-2)).

### Inferences

**Feature matrix.** Legend: Y = yes, P = partial, N = no, ? = unknown. Cells marked * come from unverified background knowledge (see Gaps).

| Feature | Serato Sample 2 | FL Slicer 2 / Slicex / FPC | Ableton Simpler + Drum Rack 12.3+ | MPC 3 + Stems | Maschine 3 | XO | Koala | Logic Quick Sampler | Sitala 2 | Arcade | Battery 4* | LALAL / Moises VST |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Plugin in FL Studio (VST3, Windows) | Y | Y (native) | N (DAW) | P (MPC as plugin*) | Y (plugin*) | Y* | N (mobile) | N (Mac only) | Y | Y | Y | Y |
| Auto "find best samples" | Y (32) | N | N | N | N | P (kit-from-loop*) | N | N | N | N | N | N |
| Transient slicing | ? | Y (Slicer 2 sensitivity) | Y* | Y* | Y* | P* | Y* | Y | N | N | N | N |
| Grid/beat slicing | Y (Set Slicer) | Y (Beat) | Y* | Y* | Y* | ? | Y* | Y | N | N | N | N |
| Manual slicing | Y | Y | Y* | Y* | Y* | ? | Y* | Y | N | N | N | N |
| Random chops | Y | N | N | N | N | N | N | N | N | N | N | N |
| Pads | 32 | FPC 16x8 banks* | 128-slot rack* | 16x8 banks* | 16 x groups* | 8 tracks* | 16 x banks* | key-mapped | 16 | 15/kit | 128 cells* | n/a |
| Per-pad pitch / key | Y | P | Y* | Y* | Y* | Y* | Y* | Y* | Y* | P | Y* | n/a |
| Per-pad time-stretch | Y | N* | P (Simpler warp*) | Y* | P* | N* | Y* | N* | N* | Y (global) | N* | n/a |
| Per-pad envelope | Y (A/R) | Y (Slicer 2 per-slice env) | Y* | Y* | Y* | Y* | Y* | Y* | Y* | P | Y* | n/a |
| Per-pad filter | Y | Y | Y* | Y* | Y* | ? | Y* | Y* | Y* | P | Y* | n/a |
| Reverse | Y | Y* | Y | Y* | Y* | ? | Y* | Y* | Y* | Y* | Y* | n/a |
| Choke groups | ? | Y (FPC*) | Y* | Y* | Y* | ? | Y* | N | Y* | N | Y* | n/a |
| AI stem separation | Y (4, real-time) | Y (4, host-level) | Y (4, Suite only) | Y (4, $9.99 add-on) | Y (4, iZotope) | N | Y (4) | Y (6 incl. guitar/piano) | N | N | N | Y (LALAL 6 local) |
| Per-stem level in chop | Y (automatable) | N | N | N | N | N | P (merge) | N | N | N | N | N |
| Key detect + sync | Y | P* | P* | ? | ? | N | ? | ? | N | Y | N | N |
| BPM detect + host sync | Y | Y* | Y | Y* | Y* | Y* | Y* | Y* | N | Y | N | n/a |
| Internal sequencer | N | via host | via host | Y | Y | Y | Y | via host | N | P (loops) | N | N |
| Built-in FX | P (filter only; Hex FX separate) | via mixer | via devices | Y* | Y* | Y* | Y* | P | P* | Y | Y* | N |
| Drag chop/stem to DAW | ? | Y (native) | Y (native) | P | ? | Y (MIDI) | P (export) | Y (native) | ? | ? | ? | Y |
| MIDI learn | Y | Y (host) | Y | Y | Y | ? | Y* | Y | Y | ? | Y* | n/a |
| Multi-out | Y | Y | Y | Y* | Y* | ? | N | P | Y | ? | Y* | n/a |

- Serato Sample is the benchmark Sorato must match for "auto-chop + stems + pads in one plugin". Its weak spots, based on the product page, are: no built-in FX beyond filter/envelope, no internal pattern sequencer, no audio drag/export mentioned, and subscription/upsell pressure (Hex FX and Producer Suite are separate).
- In FL Studio, stem separation is a host feature that exports audio to the playlist. Fruity Slicer 2 and Slicex do no AI stem work and have no "find best chops" feature. A plugin that does stems, auto-chop and pads together inside the channel rack fills a workflow gap even for FL users.
- Stem separation is now commoditized at 4 stems. Differentiation has moved to: more stems (guitar/piano; drum sub-stems such as kick/snare/hats, which an FL forum reply says current tools cannot do), local vs cloud processing, speed, and live per-stem mixing inside each pad.

### Gaps
- I did not fetch the official pages for Battery 4, Kontakt 8, TAL-Sampler, Decent Sampler, Sononym, Algonaut Atlas 2, the Arturia samplers, RipX DAW, Fadr, DirectWave and FPC, so their details are unverified. Background knowledge, **unverified in this session**: Battery 4 is a 128-cell drum sampler with no AI stems. Kontakt 8 (2024) added Leap (a loop-slicing/remix instrument), Chords and Phrases tools. Atlas 2 uses AI to map drum samples by similarity onto a 2D map and has a sequencer. Sononym is a standalone sample browser with similarity search, not a player. RipX DAW does note-level "unmixing" into editable notes. Fadr is web and free-tier stems plus a remix tool. TAL-Sampler is a vintage-emulation sampler. Decent Sampler is a free XML-preset sampler player. FPC is FL's 16-pad drum sampler with banks. DirectWave is FL's multisample sampler.
- I could not confirm whether Serato Sample supports drag-out of chops or stems to the DAW, or whether it has choke groups or transient-based slicing.
- Serato Stems in Serato DJ was not researched. Splice Mic: no information found.
- No independent review of the MPC 3.0 desktop software was found.
- I found no 2025-2026 "AI auto-chopping" newcomer plugin besides stem-only plugins (LALAL.AI, Moises, PEEL STEMS 2). This may be because the search was shallow rather than because none exist.
- Prices change often and depend on promos (Serato $129 vs $149, Arcade $10 vs $12.99 vs $14.99/mo). Re-check before citing.

## Q2. Feature gaps / "white space" no single product covers well

### Takeaway
No product found combines all of the following in one VST3 for Windows/FL: AI choice of the "best" chops from a full song, live per-pad stem mixing, more than 4 or drum-component stems, an internal pad sequencer, a full FX chain, and one-click drag-out of chops or stems as audio or MIDI. Each competitor covers only a subset.

### Cited Findings
- Serato's auto-chop limit is 32 samples. Its page lists no built-in FX (Hex FX is separate) and no sequencer ([serato.com/sample](https://www.serato.com/sample)).
- Most host and groovebox separators stop at 4 stems. Exceptions are Logic (guitar/piano, Mac-only, M1 or later) ([Apple Newsroom](https://www.apple.com/newsroom/2025/05/logic-pro-amplifies-beat-making-on-mac-and-ipad-with-advanced-new-capabilities/)) and LALAL.AI's 6-stem local plugin, which requires a subscription ([BPB](https://bedroomproducersblog.com/2026/05/22/lalal-ai-plugin/)).
- An FL forum reply says percussion (drum-component) separation "can not be done with current tools" ([Image-Line forum](https://forum.image-line.com/viewtopic.php?p=2059849)).
- Ableton locks stems to the Suite edition ([Ableton FAQ](https://help.ableton.com/hc/en-us/articles/23730994755996)). Akai sells it as an add-on ([MusicRadar](https://www.musicradar.com/news/akai-mpc-standalone-stem-separation)). Maschine's version is criticized as hard to find ([MusicRadar](https://www.musicradar.com/music-tech/software-apps/musicians-that-have-invested-in-the-platform-over-the-years-deserve-more-than-this-maschine-3-0-software-review)).
- Speed differs widely. A 1 min sample takes about 25 s on MPC desktop and about 85 s standalone ([MusicRadar](https://www.musicradar.com/news/akai-mpc-standalone-stem-separation)). Ableton offers a "High Speed" mode as a trade-off ([Ableton FAQ](https://help.ableton.com/hc/en-us/articles/23730994755996)).
- XO, a popular "kit from samples" tool, has stalled on features, which users complain about ([KVR forum](https://www.kvraudio.com/forum/viewtopic.php?p=9032082)).
- Reviewers flag time-stretch quality and the lack of DAW/stems export as pain points on MPC hardware ([MusicTech](https://musictech.com/reviews/hardware-instruments/akai-mpc-sample-review/)).

### Inferences (white-space candidates for Sorato)
1. **Explainable auto-chop.** Rank candidate chops by transient strength, loudness, loop-ability or repetition and show *why*. Offer modes such as "find 16 best", by count, by grid, by transient sensitivity, and random/"surprise". Serato offers auto plus random, but none of the competitors found explains or ranks its chops.
2. **Per-pad stem mask.** Each pad chooses which stems it plays (e.g. pad 3 = drums only, pad 4 = vocal plus melody), with automatable levels. Serato has global stem levels. Per-pad stem choice was not found in any competitor.
3. **Drum sub-stems (kick/snare/hats)** and/or **more than 4 stems**, processed locally and offline-cached so they are not real-time-limited. This is a gap in FL and most plugins.
4. **FL-native integration.** Drag pads or stems out as WAV, and drag a MIDI pattern of the original chop order (a "re-sequence the original" MIDI) into the Piano roll. Add 16 stereo multi-outs to the mixer and MIDI Learn.
5. **A small built-in step sequencer** or pattern recorder plus a per-pad FX chain (filter, drive, bitcrush/vinyl, delay/reverb sends). This would close the gap between Serato (no FX or sequencer) and the grooveboxes (MPC/Maschine/Koala, which have them but are not lightweight plugins).
6. **Key-aware pitch per pad.** Snap each pad to the project key or scale and detect each chop's key, going beyond Serato's global key shift.
7. **Choke groups, loop modes and one-shot vs gate playback** with clear per-pad UI. These are standard in Battery/FPC/Sitala but often missing in chop-first tools.
8. **No subscription, local-only processing.** Since Sorato is a personal study project, being fully offline and private is a real point of difference against LALAL, Moises, Splice and Arcade.

### Gaps
- No user-survey data was found ranking which of these gaps matter most to producers.
- I did not verify whether any lesser-known 2025-2026 plugin already offers per-pad stem masks or drum sub-stem chopping.
