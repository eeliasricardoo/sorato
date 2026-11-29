# Secondary competitors: samplers, sample tools and AI stem/chop tools (state Nov 2026), for "Sorato"

Research date: 2026-11-28. About 17 search/fetch calls. This complements `concorrentes.md`, which covers Serato Sample 2, Slicex/Fruity Slicer 2, Ableton, XO, Maschine 3, MPC 3, Koala, Sitala, Arcade, Logic and LALAL.AI. Those products are not repeated here. Most evidence comes from search-result summaries of the cited pages rather than full-page fetches. Only the FPC manual was fetched in full; the NI Battery 4 and MusicTech pages refused fetches (HTTP 429/403). Prices come from retailer or vendor listings seen in Nov 2026 unless another date is stated, and many were Black Friday promos.

## Q1. Per-product facts: format/platform, price, chopping, pads, stems, sequencing, export, ideas to borrow

### Takeaway
None of these secondary products combines AI auto-chop, stems and 16 pads in one plugin. They split into five groups:
- **Pad/drum samplers:** Battery 4, FPC, Atlas 2, Loop2Kit.
- **Deep or general samplers:** Kontakt 8, DirectWave, TAL-Sampler, Decent Sampler.
- **Stem/AI editors:** RipX, Fadr, Samplab, Serato Stems.
- **Library and browsing tools:** Sononym, Splice Bridge/Create/Mic.
- **Rule-based auto-chop newcomers:** ChopBeast 2, Chop-R, Loop2Kit. None of these is confirmed to use AI.

### Cited Findings

**Native Instruments Battery 4**
- List price is $199, with loyalty pricing from $99 ([NI Battery](https://www.native-instruments.com/products/battery); [NI pricing](https://www.native-instruments.com/en/products/komplete/drums/battery-4/pricing/)).
- It has a "Beat" mode with slicing and tempo sync. Sampler engines are Standard, Vintage and DFD. Effects include a Solid G-EQ, a 3-band EQ, peak/notch and HP/LP/BP filters ([Thomann](https://www.thomannmusic.com/native_instruments_battery_4.htm)).
- Unverified: the 128-cell matrix, choke groups and drag-to-DAW behavior. The NI page returned HTTP 429. Battery 4 has no AI stem separation in any source found.

**Native Instruments Kontakt 8**
- Price is $299 new, or £269 new and £89 upgrade. It is also included in Komplete 26 Standard and above ([Plugin Boutique](https://www.pluginboutique.com/products/13195-Kontakt-8); [DJMag](https://djmag.com/tech/native-instruments-announces-kontakt-8); [MusicRadar review](https://www.musicradar.com/music-tech/plugins/native-instruments-kontakt-8-review)).
- **Leap** is "an ultra-fast and playful way to play and manipulate loops", shipped with 12 genre expansions. DJMag compares it to Output Arcade. Leap can also be bought separately for the free Kontakt Player ([NI Kontakt](https://www.native-instruments.com/products/kontakt-8); [DJMag](https://djmag.com/tech/native-instruments-announces-kontakt-8)).
- MusicRadar doubts it would use Leap much, since a DAW covers most of what it does (opinion) ([MusicRadar](https://www.musicradar.com/music-tech/plugins/native-instruments-kontakt-8-review)).
- No source found mentions stem separation in Kontakt 8. Leap's exact slicing method (transient or grid) was not confirmed.

**FL Studio FPC** (fetched from the official manual, [FPC manual](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/FPC.htm))
- **Pads and layers:** Two banks (A/B) of 16 pads, 32 in total. Each pad holds multiple layers with velocity ranges, and overlapping layers can play together or in Cycle, Random or "Random (avoid previous)" modes.
- **Choke groups:** Each pad has CUT and BY values (e.g. a closed hat cuts an open hat). Setting both to the same number makes a pad cut itself.
- **Slicing and loops:** There is no slicing. FPC has a "Select region" option for regions embedded in drum loops, and a Pattern Manager that loads MIDI loops into the Piano roll. Slices dragged in from Slicex or Edison are saved to the project's Data folder.
- **MIDI mapping:** Learn, Last hit, "Map notes for entire bank", and presets for padKontrol and Trigger Finger. Note maps can be saved and loaded.
- **Outputs:** Each pad has an Output Offset that routes it to a mixer track relative to the plugin's own track. This is FL's multi-out model.
- **Import:** DirectWave programs can be imported, but only the first 32 zones load and only pan, tune and the wave file carry over.

**FL Studio DirectWave**
- Imports Recycle, SoundFont2 and SFZ programs, but not encrypted ones ([FL manual: DirectWave](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/DirectWave.htm)).
- A "Tick Slice" parameter plays a slice chosen by the note relative to the root key. This comes from a flashcard set based on the manual, a secondary source ([Brainscape](https://brainscape.com/flashcards/fl-manual-4-directwave1-8308528/packs/14067325)).
- The manual text in the search summary says editing, recording and third-party formats require the full version. Which FL editions include the full version today was **not verified**.
- FL 2025.2 brought "smaller improvements" to DirectWave (see `concorrentes.md`).

**FL Studio stem separation (extra details)**
- Workflow: open the audio clip menu, choose "Extract stems from sample", then pick which stems to extract ([stemsplit.io blog](https://stemsplit.io/blog/fl-studio-stem-separation), third-party).
- One third-party article says it needs an internet connection. This conflicts with the general understanding that it runs locally, so treat it as **unverified** ([EaseUS](https://vocalremover.easeus.com/ai-article/fl-studio-stem-separation.html)).
- A forum thread suggests repairing optional installer features when the models are missing. This is a user report ([IL forum](https://forum.image-line.com/viewtopic.php?p=1992577)).
- MusicRadar reports that the separation tech is from Acon Digital ([MusicRadar](https://www.musicradar.com/news/acon-digital-fl-studio-stem-separation)). Only the headline was seen, not the article body.

**TAL-Sampler (TAL Software)**
- Price conflicts between retailers: $69 at [Plugin Boutique](https://www.pluginboutique.com/product/1-Instruments/5-Sampler/9675-TAL-Sampler) and $100 at [Sweetwater](https://www.sweetwater.com/store/detail/TALSampler--tal-software-tal-sampler-software-sampler-synthesizer).
- It is an analog-modeled synth built on a sampler engine. It has 4 layers, a mod matrix and vintage DAC emulations (Emu II, AM6070, S1000). It adds SFZ import and a time stretcher with loop-position modulation.
- Formats: AAX, AU, CLAP, VST and VST3 ([Sweetwater](https://www.sweetwater.com/store/detail/TALSampler--tal-software-tal-sampler-software-sampler-synthesizer); [TAL](https://www.tal-software.com/products/tal-sampler)).
- It has no pads, auto-chop or stems. It is relevant to Sorato only as an example of "vintage character" processing.

**Decent Sampler (Decent Samples)**
- The plugin is free ([Decent Samples](https://decentsamples.com/product/decent-sampler-plugin/); [AlternativeTo](https://alternativeto.net/software/decent-sampler/about)).
- Presets are `.dspreset` files written in plain XML. Each has one `<DecentSampler>` root, a required `<groups>` element that defines the samples, and an optional `<ui>` element ([Dev guide](https://decentsampler-developers-guide.readthedocs.io/en/1.15.4/introduction.html)). The format is open and documented, and many free libraries use it.

**Sononym**
- It is a standalone sample browser that uses machine learning, available for Windows, macOS and Linux. The latest version seen on KVR is 1.6.12 ([KVR](https://www.kvraudio.com/product/sononym-by-sononym/details)).
- Similarity search ranks samples against a reference on Overall, Spectrum, Timbre, Pitch and Amplitude, and users can configure which aspects count ([Synthtopia/KVR news](https://www.kvraudio.com/news/sononym-launches-machine-learning-powered-sample-browser-42264); [Renoise forum](https://forum.renoise.com/t/sononym-sample-browser/49169)).
- The price at the 2018 launch was €89 or $99 with a 30-day trial ([KVR news](https://www.kvraudio.com/news/sononym-launches-machine-learning-powered-sample-browser-42264)). The current price was **not verified**.

**Algonaut Atlas 2**
- Price is $99, or $19 to upgrade from Atlas 1, with a 14-day trial ([Sound On Sound](https://www.soundonsound.com/reviews/algonaut-atlas-2?amp); [Dubspot](https://blog.dubspot.com/plugins/atlas-2)).
- It uses AI to sort a drum sample library onto a similarity map. It also builds kits with up to 64 pads and includes a sample editor and a step sequencer.
- Sequencer features: humanize, polyrhythms with per-lane lengths, rotate/nudge/mirror edits, automatic variation creation, recording, and drag/export of MIDI to the DAW ([BPB](https://bedroomproducersblog.com/?p=41203); [MusicTech review, 9/10](https://musictech.net/reviews/software-instruments/algonaut-atlas-2-review/)).
- Cons: little bundled content ([Dubspot](https://blog.dubspot.com/plugins/atlas-2)) and no pattern variations in the sequencer ([Sound On Sound](https://www.soundonsound.com/reviews/algonaut-atlas-2?amp)). That review predates later updates, and MusicTech mentions automatic variations.

**RipX DAW (Hit'n'Mix)**
- Price is $99, or $198 for Pro, with a $69 sale at Plugin Boutique until 2026-12-01 ([Hit'n'Mix llms.txt](https://hitnmix.com/llms.txt); [Plugin Boutique](https://www.pluginboutique.com/product/3-Studio-Tools/23-DAW/13035-RipX-DAW)). It released in Nov 2023 ([Sound On Sound](https://www.soundonsound.com/reviews/hitnmix-ripx-deepcreate)).
- It edits audio note by note in a piano-roll view after separating stems. Bleed can be fixed by moving misallocated notes to the correct stem with one click ([Equipboard](https://equipboard.com/items/hit-n-mix-ripx-daw)). Pro adds advanced stem cleanup.
- It is a standalone DAW, not a pad sampler. Whether a plugin or bridge version exists was not verified.

**Fadr**
- The Stems Plugin comes in VST3/AU for Mac and VST3 for Windows. It is part of Fadr Plus at $10/mo or $100/yr, with a trial on a free account ([Fadr Stems Plugin](https://fadr.com/stems-plugin); [Fadr Plus](https://fadr.com/plus)).
- Each Plus subscription allows 3 active VST licenses. Stems already made stay after cancelling, but making new ones needs the subscription ([Fadr Plus](https://fadr.com/plus)).
- SynthGPT, an AI synth, is in beta for Plus subscribers ([Fadr help](https://fadr.com/help/synthgpt)). The web app also does remixing and DJ features ([fadr.com](https://fadr.com)).

**Serato Stems (in Serato DJ)**
- Real-time separation into vocals, melody, bass and drums, controllable from Serato hardware pads ([Serato Stems](https://serato.com/dj/pro/stems)).
- Stems FX (e.g. vocal echo, instrumental braker, drums echo) are Pro only. Stems themselves are in both Lite and Pro ([Serato DJ pricing](https://serato.com/dj/pricing)).
- Price: DJ Suite costs $14.99/mo or $249 one-time ([Serato](https://serato.com/dj/pricing)). A third-party guide gives $11.99/mo for Pro, which is unverified ([DJ.Studio 2026 guide](https://dj.studio/blog/dj-stem-separation-price-guide)).

**Splice (Bridge, Create, Mic)**
- **Bridge** is a VST3/AU plugin that previews Splice Desktop samples in the project's key and tempo and copies them into the DAW. It is free for Sounds subscribers ([Splice Bridge](https://splice.com/plugins/38971787-bridge-vst-by-splice)).
- Splice's timeline lists Pro Tools integration (June 2025) and an Ableton Live integration beta (Sept 2025) ([Splice timeline](https://splice.com/innovation/timeline)).
- **Splice Mic** (March 2025, Splice Mobile) records the user's vocal over a Create "Stack". Create AI analyzes the recording and finds sounds that match its harmony ([PRWeb](https://www.prweb.com/releases/splice-supercharges-songwriters-with-recording-added-to-mobile-experience-302406010.html); [MBW](https://www.musicbusinessworldwide.com/music-making-platform-splice-adds-mic-feature-to-mobile-app1/)).
- A separate plugin, "Splice INSTRUMENT", came out in Oct 2025 ([Splice timeline](https://splice.com/innovation/timeline)). Its details were not researched.

**Samplab 2**
- Standalone app plus VST3/AU. Features are stem separation (instrumental/drums/bass/vocals), polyphonic audio-to-MIDI on each stem, and MIDI-style editing of the audio itself ([Samplab features](https://samplab.com/features); [KVR](https://www.kvraudio.com/product/samplab-by-samplab)).
- The free tier is limited to 10 s samples and mono output ([BPB](https://bedroomproducersblog.com/?p=45734)).
- Price conflicts: KVR says $9.99/mo, AlternativeTo says $12/mo, and an aggregator says $7.99/$9.99 tiers ([KVR](https://www.kvraudio.com/product/samplab-by-samplab); [AlternativeTo](https://alternativeto.net/software/samplab/about)).
- **Apple acquired Samplab**, per a MusicTech headline ([MusicTech](https://musictech.com/news/industry/why-did-apple-buy-ai-music-startup-samplab-and-how-might-this-impact-logic-pro/)). The page refused the fetch (403), so the **date and the current status of the product are unverified**. Whether Samplab is still sold should be checked before citing it as an active competitor.

**Rule-based auto-chop newcomers (2025-2026)**
- **Loop2Kit (Pitch Innovations):** Slices drum, percussion or melodic loops into hits mapped to pads. It has built-in FX and a sequencer that saves sequences to MIDI-key slots, including fills. Formats are VST/VST3/AU/AAX on Win 10+ and macOS 12+. Intro price was $69 until 2026-07-31, rising to $129 afterward. Plugin Boutique showed $69 "until Aug 07" ([Sound On Sound](https://www.soundonsound.com/news/pitch-innovations-release-loop2kit); [Plugin Boutique](https://www.pluginboutique.com/product/1-Instruments/5-Sampler/17478-Loop2Kit); [Rekkerd review](https://rekkerd.org/review-loop2kit-by-pitch-innovations/)). Rekkerd calls it pricey given that no loops are bundled (opinion). No source confirms the use of AI.
- **ChopBeast 2 (W.A. Production):** Up to 32 chops per instance, in VST/VST3/AU/AAX. Price was $31.60 on sale versus $79 list, until 2026-11-29. Reviewers call it fairly basic ([Plugin Boutique](https://www.pluginboutique.com/product/2-Effects/53-Multi-Effect-/16998-ChopBeast-2)). It is not marketed as AI.
- **Chop-R (Lobith Audio):** Drag in a sample, pick an algorithm, then click "Chop" (from an Aug 2025 review summary) ([KVR](https://www.kvraudio.com/product/chop-r-by-lobith-audio)). Its price and whether it uses AI are unknown.
- **CHOPGRID** "Happy Accident" sample slicer appears in a KVR forum thread ([KVR forum](https://www.kvraudio.com/forum/viewtopic.php?p=9274564)). No details were gathered.

**Arturia**
- No search result described an Arturia sampler product. No dedicated chop or pad sampler from Arturia was confirmed. "Spitfire" is a separate company and is not an Arturia product.

### Inferences
**Summary table.** Legend: Y = yes, P = partial, N = no, ? = unverified.

| Product | Format / platform | Price (Nov 2026 unless noted) | Chop / slice | Pads | AI stems | Sequencer | Export / drag to DAW |
|---|---|---|---|---|---|---|---|
| Battery 4 | VST3/AU/AAX, Win/mac | $199 list (loyalty from $99) | P (Beat mode slicing) | cell matrix (128?) | N | N | ? |
| Kontakt 8 (Leap) | VST3/AU/AAX | $299 / £89 upgrade | P (Leap loop manipulation) | N (keys) | N | N | ? |
| FL FPC | FL native | included with FL | N (region play only) | 2x16, velocity layers, cut groups | N (host feature) | P (MIDI loop patterns) | Y (native FL) |
| FL DirectWave | FL native | included (full version per edition ?) | P (Recycle import, slice param) | N (zones) | N | N | Y (native) |
| FL stem separation | host feature, Producer+ | included | n/a | n/a | Y (4) | n/a | Y (clips in playlist) |
| TAL-Sampler | VST/VST3/AU/AAX/CLAP | $69-$100 | N | N | N | N | N |
| Decent Sampler | VST/VST3/AU/AAX, free | free | N | N (presets can define UI) | N | N | N |
| Sononym | standalone Win/mac/Linux | €89/$99 (2018) | N | N | N | N | Y (drag files) |
| Atlas 2 | VST/AU + standalone | $99 / $19 upgrade | P (sample editor) | up to 64 | N (AI similarity map) | Y (step sequencer) | Y (MIDI/audio export) |
| RipX DAW | standalone | $99 / Pro $198 | P (note-level) | N | Y (note-level) | N | Y (audio export) |
| Fadr Stems Plugin | VST3/AU | $10/mo or $100/yr | N | N | Y | N | Y (stems stay local) |
| Serato Stems (DJ) | Serato DJ app | DJ Suite $14.99/mo or $249 | N | hardware pads | Y (4, real-time) | N | N |
| Splice Bridge / Create / Mic | VST3/AU + desktop/mobile | Splice subscription | N | N | N (AI matching) | P (Stacks) | Y (copy into project) |
| Samplab 2 | VST3/AU + standalone | free / ~$9.99/mo (status after Apple deal ?) | N | N | Y (4) | N | Y (audio-to-MIDI) |
| Loop2Kit | VST/VST3/AU/AAX | $69 intro, then $129 | Y (loop-to-kit) | Y | N | Y (with fills) | ? |
| ChopBeast 2 | VST/VST3/AU/AAX | $31.60 sale / $79 | Y (up to 32) | ? | N | ? | ? |

**Ideas Sorato could borrow:**
1. From FPC, Velocity layers with Cycle / Random / "Random (avoid previous)" round-robin per pad, CUT/BY choke groups, and a per-pad Output Offset that maps pads to FL mixer tracks. This is the FL multi-out idiom users already know.
2. From Atlas 2 and Sononym, a "find similar chop" mode. Embed every chop with spectral/timbre features, then let a pad "swap to a similar slice" from the same song or the user's library. Sononym's 5 tunable similarity aspects are a good UI model.
3. From Atlas 2 and Loop2Kit, a small step sequencer with per-lane lengths, rotate/nudge and fills, plus MIDI drag-out.
4. From Serato Stems (DJ), stem mute/solo performed live from pads, and **per-stem FX** such as an echo on vocals only.
5. From RipX and Samplab, audio-to-MIDI of a chop, and fixing stem bleed by moving notes between stems. This is a stretch goal.
6. From Splice Bridge, auditioning chops already conformed to the host's key and tempo before committing them.
7. From Decent Sampler, using an open, documented XML preset format (e.g. a `.dspreset`-like kit file) so users can share and inspect kits. Exporting a kit as `.dspreset` or SFZ is a cheap interop win.
8. From Kontakt Leap and Arcade, genre "macro" performance modes on top of chops.

- The 2025-2026 auto-chop newcomers found (Loop2Kit, ChopBeast 2, Chop-R) are rule- or algorithm-based. None is confirmed to choose chops with AI, and none bundles stems. Sorato's "AI auto-chop + stems + pads" combination still competes mainly with Serato Sample.
- Monetization in this tier relies more and more on subscriptions (Fadr, Splice, Samplab, Serato DJ Suite). Perpetual licenses remain at Atlas, RipX, Loop2Kit, Battery and TAL. A free local tool would stand out.

### Gaps
- Arturia: I found nothing on any Arturia sampler or chop product. This needs a direct check on arturia.com.
- Battery 4 details (cell count, choke, drag-out) and Leap's slicing method were not verified because the NI page returned 429.
- Samplab after the Apple acquisition: the date and whether it is still sold are unknown (MusicTech page returned 403).
- Which FL editions include the full version of DirectWave was not checked. The claim that FL stem separation needs internet conflicts with other sources and needs a check.
- Current Sononym price and version (2025 database-engine update) are unknown. Chop-R price and features, CHOPGRID details and Splice INSTRUMENT were not researched.
- No 2025-2026 plugin was found that explicitly markets **AI-based** auto-chopping, apart from Serato Sample (covered in `concorrentes.md`). This may reflect search depth rather than a true absence.

### Cells marked `*` in `concorrentes.md` that this pass can now update
- FPC: "16x8 banks*" should be **2 banks x 16 = 32 pads**. FPC choke is confirmed via **CUT/BY** values, and per-pad multi-out is confirmed via Output Offset ([FPC manual](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/FPC.htm)).
- Battery 4: slicing is partly confirmed (Beat mode with slicing and tempo sync, [Thomann](https://www.thomannmusic.com/native_instruments_battery_4.htm)), so its "Transient/Grid slicing" cells should change from N to P. The other Battery cells remain unverified.
