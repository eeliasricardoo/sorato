# Building "Sorato" (JUCE sampler, VST3 + Standalone, WebView/React UI) for FL Studio on Windows 11

Research date: 2026-11-28. Note: **JUCE 9 shipped on 2026-07-21** and is now the current major version (9.0.6, 19 Nov). The brief says "JUCE 8"; everything below applies to JUCE 8.0.x, and where JUCE 9 changes things that is noted. URLs marked "(not fetched this session)" are standard reference pages cited from prior knowledge. They were not re-verified, so treat them as lower-confidence.

## 1. Minimal Windows toolchain without the Visual Studio IDE

### Takeaway
Install "Build Tools for Visual Studio 2022" (or 2026) with the `Microsoft.VisualStudio.Workload.VCTools` workload plus MSVC v143 and a Windows 11 SDK, then add CMake ≥ 3.22 and Ninja. Build from a shell where `vcvars64.bat` has run, or from the "Developer PowerShell", using CMake presets. MSVC is the only toolchain JUCE officially lists for Windows. MinGW is explicitly unsupported, and clang-cl works but is not officially listed.

### Cited Findings
- The "Desktop development with C++" workload ID for Build Tools is `Microsoft.VisualStudio.Workload.VCTools`. Its required components include `VC.CoreBuildTools`, `VC.Redist.14.Latest`, `Windows10SDK` (UCRT) and `NativeDesktop.Core`. Its *recommended* components (not installed by default) include `Microsoft.VisualStudio.Component.VC.Tools.x86.x64` (MSVC v143 x64/x86), `Microsoft.VisualStudio.Component.VC.CMake.Project` (C++ CMake tools) and `Microsoft.VisualStudio.Component.Windows11SDK.26100` (Windows 11 SDK 10.0.26100.x). Older SDKs such as `Windows11SDK.22621` are optional. — [Microsoft: Build Tools workload & component IDs](https://learn.microsoft.com/en-us/visualstudio/install/workload-component-id-vs-build-tools?view=vs-2022)
- Recommended and optional components are installed only "if you choose to", so with the command line you must name them via `--add` or pass `--includeRecommended`. — [same page](https://learn.microsoft.com/en-us/visualstudio/install/workload-component-id-vs-build-tools?view=vs-2022); flag syntax: [Use command-line parameters to install VS](https://learn.microsoft.com/en-us/visualstudio/install/use-command-line-parameters-to-install-visual-studio) (not fetched this session)
- Suggested winget commands (package IDs from prior knowledge, verify with `winget search`; not fetched this session):
  - `winget install Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100 --add Microsoft.VisualStudio.Component.VC.CMake.Project"`
  - `winget install Kitware.CMake` and `winget install Ninja-build.Ninja`. Note that the `VC.CMake.Project` component already bundles a CMake and Ninja inside the Build Tools tree.
  - `winget install Git.Git`, and `winget install OpenJS.NodeJS.LTS` for the React/Vite UI.
- JUCE README minimum requirements: C++17 (C++20 only required with `JUCE_USE_WINDOWS_MIDI_SERVICES`), **Visual Studio 2019** minimum on Windows, deployment target Windows 10 1607 (x86_64, x86, Arm64, Arm64EC), and **CMake 3.22 or higher**. The README does not mention clang-cl or MinGW. — [JUCE README](https://github.com/juce-framework/JUCE/blob/master/README.md)
- JUCE 8.0.11 added a Visual Studio 2026 exporter, 8.0.12 made VS 2026 the Projucer default, 8.0.13 raised the minimum Windows target to 1607, and 8.0.14 "reduced build tree depth to avoid Windows path limits". — [JUCE CHANGE_LIST](https://github.com/juce-framework/JUCE/blob/master/CHANGE_LIST.md)
- **MinGW:** `juce_TargetPlatform.h` emits a warning that MinGW support has been removed, and a JUCE forum reply confirms "MinGW is no longer supported". — [JUCE forum: JuMake](https://forum.juce.com/t/jumake-setup-juce-projects-with-cmake/62306), [JUCE forum: CMake - Windows](https://forum.juce.com/t/cmake-windows/64753)
- **clang-cl:** JUCE's own CMake API doc (as mirrored in a fork) says "Clang-cl (Clang with MSVC-like command-line) should work by default". — [CMake API.md (Neural-DSP mirror)](https://github.com/Neural-DSP/JUCE/blob/master/docs/CMake%20API.md). Forum threads report friction with vanilla (GNU-style) clang on Windows. — [Cannot build with vanilla clang on windows](https://forum.juce.com/t/cannot-build-with-vanilla-clang-on-windows/46299), [Building JUCE7 with Clang on Windows](https://forum.juce.com/t/building-juce7-with-clang-on-windows/52377)

### Inferences
- Recommended path for Orca (a VS Code-like editor): use MSVC v143 with the Ninja generator. The "Ninja Multi-Config" generator is a good option. Open "Developer PowerShell for VS 2022", or run `"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"`, before `cmake --preset ...`, so that `cl.exe`, `link.exe`, the SDK and `INCLUDE`/`LIB` are on the environment. Alternatively, launch the editor from that shell so the built-in terminal inherits it.
- A minimal `CMakePresets.json` should define a `windows-msvc` configure preset (generator Ninja, `CMAKE_CXX_STANDARD 20`, `CMAKE_C_COMPILER/CMAKE_CXX_COMPILER = cl`) plus Debug/Release build presets. Optionally add a `clang-cl` preset for faster builds or better diagnostics. With the Visual Studio generator, CMake finds MSVC by itself, but Ninja needs the vcvars environment.
- Keep the repo and build directory at a short path (for example `C:\dev\sorato`). JUCE itself just fought Windows MAX_PATH issues (8.0.14), and the VST3 bundle plus WebView2 NuGet paths are deep.
- C++20 is fine. JUCE added C++20/23 support in 8.0.2 ([CHANGE_LIST](https://github.com/juce-framework/JUCE/blob/master/CHANGE_LIST.md)).

### Gaps
- No official JUCE statement found on whether clang-cl is "supported" versus "should work". CI coverage is unknown.
- I did not verify the exact winget package IDs or the VS 2026 Build Tools component IDs this session. The fetched page section was VS 2022.

## 2. JUCE version, licensing and CMake API

### Takeaway
The current release is JUCE 9.0.6 (Nov 2026). The JUCE 8 line now gets only security releases (8.0.17-security, 2 Nov 2026). Licensing is dual: AGPLv3, or a commercial licence with a free "Starter" tier capped at $20k/year revenue. JUCE 9 did not change pricing or the EULA. The CMake API (`juce_add_plugin` with `FORMATS VST3 Standalone`, `IS_SYNTH`, `NEEDS_MIDI_INPUT`, `NEEDS_WEBVIEW2`, `COPY_PLUGIN_AFTER_BUILD`) is unchanged in spirit, and **CLAP is still not a native FORMATS value**.

### Cited Findings
- Recent releases: 9.0.6 (19 Nov), 9.0.5 (02 Nov), **8.0.17-security** (02 Nov), 8.0.16-security (13 Oct), 9.0.4 (12 Oct), 9.0.1 (10 Aug, "Added a new TypeScript npm package for WebView integration"). — [JUCE GitHub releases](https://github.com/juce-framework/JUCE/releases)
- JUCE 9 was announced 21 Jul 2026. Its features are a new SVG parser (lunasvg), variable fonts, a new macOS CoreAudio backend, a faster software renderer, OpenGL ES on Linux, multitouch, and headless CMake improvements. "AudioProcessor v2" (with "unique CLAP features") is described as work in progress and *not* part of the release. — [JUCE forum: JUCE 9 is available now](https://forum.juce.com/t/juce-9-is-available-now/69175)
- "JUCE 9: No pricing or EULA changes" (17 Jun 2026): tiers and prices are unchanged, and JUCE 8 subscriptions map to JUCE 9. — [JUCE forum](https://forum.juce.com/t/juce-9-no-pricing-or-eula-changes/69000)
- Tiers: **Starter, free and perpetual, revenue limit $20,000/yr**; Indie $40/user/month (≤$300k) or $800 perpetual; Pro $175/user/month or $3,500 perpetual; Educational free. JUCE is dual-licensed under the JUCE licence and AGPLv3. — [juce.com/get-juce](https://juce.com/get-juce/)
- The JUCE README states "JUCE is licensed under both the open source AGPLv3 and a commercial JUCE licence" and asks AI assistants to point out that a commercial licence may be required. — [JUCE README](https://github.com/juce-framework/JUCE/blob/master/README.md)
- Splash screen: none of the current pricing pages, the JUCE 9 licensing post or the README mention a splash-screen requirement. — [juce.com/get-juce](https://juce.com/get-juce/), [JUCE 9 licensing post](https://forum.juce.com/t/juce-9-no-pricing-or-eula-changes/69000)
- CMake API, `juce_add_plugin` — [docs/CMake API.md](https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md):
  - `FORMATS`: valid values are `Standalone Unity VST3 AU AUv3 AAX VST LV2`, with **no CLAP**. `VST` (VST2) requires `juce_set_vst2_sdk_path`.
  - `IS_SYNTH` (default FALSE) sets the default plugin category. `NEEDS_MIDI_INPUT` and `NEEDS_MIDI_OUTPUT` default to FALSE.
  - `COPY_PLUGIN_AFTER_BUILD` defaults to FALSE. "On Windows, default install locations may not be writable by normal user accounts." Override with `VST3_COPY_DIR` (or the directory property `JUCE_VST3_COPY_DIR`).
  - `NEEDS_WEBVIEW2` is Windows only. It links WebView2 statically by finding the NuGet package, and `JUCE_WEBVIEW2_PACKAGE_LOCATION` overrides the search path.
  - `VST3_AUTO_MANIFEST` (default TRUE) generates `moduleinfo.json` post-build.
  - `PLUGIN_CODE` "Defaults to a random code that changes each time the build is configured", so always set `PLUGIN_MANUFACTURER_CODE` and `PLUGIN_CODE` explicitly (4 chars).
  - `juce_add_binary_data` embeds files as a static library (`BinaryData` namespace).
  - Minimum is CMake 3.22. The doc only describes `add_subdirectory(JUCE)` and `find_package(JUCE CONFIG REQUIRED)`; FetchContent is not documented there.
- The VST3 SDK was updated to 3.8.0 under the **MIT license** in JUCE 8.0.11, and to 3.7.12 earlier in 8.0.2. — [CHANGE_LIST](https://github.com/juce-framework/JUCE/blob/master/CHANGE_LIST.md)

### Inferences
- For a personal study project that is not distributed as closed source, AGPLv3 or Starter both work. If Sorato is ever sold or distributed closed-source, Starter covers it below $20k/year. Read LICENSE.md yourself; this is not legal advice.
- FetchContent works in practice (`FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.x or 9.0.6)` then `FetchContent_MakeAvailable(JUCE)`), because it wraps `add_subdirectory`. Pin a tag, and consider a git submodule for faster reconfigures.
- Decision: JUCE 8 still gets security fixes, but new features (the TypeScript WebView npm package, VST3 scaling fixes) land in 9.x. For a new project started in late 2026, **JUCE 9.0.x is the better choice** unless a tutorial dependency forces 8. The WebView API is the same family.
- Sketch:
  ```cmake
  juce_add_plugin(Sorato
      COMPANY_NAME "EliasR" PLUGIN_MANUFACTURER_CODE Elia PLUGIN_CODE Srto
      FORMATS VST3 Standalone
      IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
      NEEDS_WEBVIEW2 TRUE
      VST3_CATEGORIES Instrument Sampler
      COPY_PLUGIN_AFTER_BUILD TRUE VST3_COPY_DIR "$ENV{LOCALAPPDATA}/Programs/Common/VST3"   # or a custom dir added to FL's scan list
      PRODUCT_NAME "Sorato")
  target_compile_definitions(Sorato PUBLIC JUCE_WEB_BROWSER=1 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1 JUCE_VST3_CAN_REPLACE_VST2=0)
  ```

### Gaps
- I could not confirm a CLAP format in JUCE 9.0.x's CMake API. The master docs list none, so assume none.
- I did not read the exact Starter-tier EULA conditions (for example revenue definition or splash-screen remnants) in LICENSE.md.

## 3. JUCE WebView UI (WebBrowserComponent + React)

### Takeaway
Use `WebBrowserComponent::Options` with the WebView2 backend, a writable user-data folder, native integration, a resource provider (serve the built React bundle from a zip or BinaryData), and parameter relays (`WebSliderRelay` and friends) bound with `Web*ParameterAttachment`. During development, point the component at the Vite dev server. Define `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` and `NEEDS_WEBVIEW2 TRUE`. The known pain points in DAWs are the user data folder, keyboard focus, and editor reopen.

### Cited Findings
- The official example is `examples/Plugins/WebViewPluginDemo.h`. — [WebViewPluginDemo.h](https://github.com/juce-framework/JUCE/blob/master/examples/Plugins/WebViewPluginDemo.h). Its metadata `moduleFlags` include `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1`. Its Options chain uses:
  - `.withBackend (WebBrowserComponent::Options::Backend::webview2)`
  - `.withWinWebView2Options (WebBrowserComponent::Options::WinWebView2{}.withUserDataFolder (File::getSpecialLocation (File::SpecialLocationType::tempDirectory)))`
  - `.withNativeIntegrationEnabled()`
  - `.withOptionsFrom (cutoffSliderRelay)` and the same for the other relays
  - `.withNativeFunction ("sayHello", [](auto& var, auto complete){ complete ("Hello " + var[0].toString()); })`
  - `.withResourceProvider ([this](const auto& url){ return getResource (url); }, URL { localDevServerAddress }.getOrigin())`
  
  Relays are declared as `WebSliderRelay cutoffSliderRelay { "cutoffSlider" }; WebToggleButtonRelay muteToggleRelay { "muteToggle" }; WebComboBoxRelay filterTypeComboRelay { "filterTypeCombo" };` and attachments as `WebSliderParameterAttachment`, `WebToggleButtonParameterAttachment` and `WebComboBoxParameterAttachment`. The resource provider reads entries from an embedded zip (`webviewplugin-gui_1.0.0.zip`, via `ZipFile`) with a fallback HTML. For development it uses `const String localDevServerAddress = "http://localhost:3000/";` and a commented-out `webComponent.goToURL (localDevServerAddress)`. In production it uses `webComponent.goToURL (WebBrowserComponent::getResourceProviderRoot())`.
- JUCE docs on `WinWebView2::withUserDataFolder`: "in plugin projects you may find it necessary to use this option and specify a location such as File::SpecialLocationType::tempDirectory. Otherwise WebView2 may function incorrectly due to being denied access to the default user data location." — [JUCE docs: Options::WinWebView2](https://docs.juce.com/master/classjuce_1_1WebBrowserComponent_1_1Options_1_1WinWebView2.html)
- Microsoft: the user data folder (UDF) stores cookies, permissions and cache. It must be writable, otherwise access-denied errors occur. — [MS Learn: Manage user data folders](https://learn.microsoft.com/microsoft-edge/webview2/concepts/user-data-folder)
- Forum reports: VST3s with WebView "all crash without even opening" in Windows 11 DAWs, and the fix was adding `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1`. — [JUCE forum: WebView2 setup](https://forum.juce.com/t/webview2-setup/44294). Older reports of WebView falling back to IE without that setup: [IE is still loading instead of WebView2](https://forum.juce.com/t/ie-is-still-loading-instead-of-webview2-on-windows-10/63829), [How to force WebView2 backend](https://forum.juce.com/t/how-to-force-webview2-backend/65547)
- Editor reopen: a report (JUCE 7.0.5) says WebView2 shows nothing after closing and reopening the plugin window. No accepted fix. — [JUCE forum](https://forum.juce.com/t/webview2-has-no-display-when-reloading-inside-a-plugin-editor-wrapper/57099)
- Keyboard: when the WebBrowserComponent has focus, "all key events get swallowed", so the host does not get spacebar and similar keys. One developer's FL workaround used the grandparent HWND of `getPeer()->getNativeHandle()`. It is trial-and-error and unverified. — [Fixing WebView Keyboard Focus Issue](https://forum.juce.com/t/fixing-webview-keyboard-focus-issue/63987), [Can WebBrowserComponent forward key presses to the DAW?](https://forum.juce.com/t/can-webbrowsercomponent-forward-key-presses-to-the-daw/50729)
- JUCE 9.0.1 added a TypeScript npm package for WebView integration, which is the successor of the plain `juce` JS module bundled in `modules/juce_gui_extra/native/javascript`. — [JUCE releases](https://github.com/juce-framework/JUCE/releases)
- Drag-out of audio from a WebView UI is a separate topic with its own forum thread. — [[WebView] Drag and drop audio files out of plugin](https://forum.juce.com/t/webview-drag-and-drop-audio-files-out-of-plugin/64813)

### Inferences
- React and Vite workflow:
  1. `npm create vite@latest ui -- --template react-ts`.
  2. In dev builds (`#if SORATO_DEV_SERVER`), call `goToURL("http://localhost:5173/")`, the Vite default port, and pass that origin as the resource provider's allowed origin so native integration works from the dev server.
  3. For release, run `vite build` and zip `dist/`, then embed the zip with `juce_add_binary_data`. Use a CMake custom command so `npm run build` and the zip run before the plugin builds. Serve the files through `withResourceProvider` with correct MIME types.
- In React, import the JUCE frontend library (`getSliderState("cutoff")`, `getToggleState`, `getComboBoxState`, `getNativeFunction("name")`) and wrap the states in hooks. The relay identifiers must match the C++ relay names.
- The user data folder should be a per-user writable path, for example `%LOCALAPPDATA%\Sorato\WebView2` via `File::userApplicationDataDirectory`, rather than the DAW's install folder. Instances within one process should share the same UDF, because WebView2 shares one browser process per UDF, which reduces per-instance memory.
- Memory per instance: each WebView2 editor spawns Edge renderer processes (tens of MB each, often). Create the WebBrowserComponent only in the editor, never in the processor, so closed editors cost nothing. This is a general WebView2 architecture point; see the [MS Learn WebView2 process model](https://learn.microsoft.com/microsoft-edge/webview2/concepts/process-model) (not fetched this session).
- WebView2 Runtime (Evergreen) ships with Windows 11, so no runtime install is needed on the target machine. The static-linking define only removes the need to ship `WebView2Loader.dll` next to the plugin.

### Gaps
- I could not fetch the official juce.com WebView tutorial (`tutorial_web_view_plugin` returned 404, so the URL may have changed). Start from the docs index: [juce.com/learn/tutorials](https://juce.com/learn/tutorials/).
- No hard per-instance memory figures were found for JUCE WebView editors in FL Studio.
- I did not verify the name and API of the 9.0.1 TypeScript npm package.

## 4. Plugin formats: VST3 vs CLAP vs VST2 in FL Studio

### Takeaway
FL Studio 2024 and later supports VST 1/2, VST3 and CLAP on Windows. Build **VST3** natively with JUCE. CLAP is optional via the unofficial `clap-juce-extensions` (JUCE still has no native CLAP). Skip VST2, because the SDK is no longer licensable to new developers.

### Cited Findings
- FL Studio Windows supports "32 and 64 Bit VST 1/2, VST3, CLAP" plus the native FL format. VST, AU and CLAP open inside the "Fruity Wrapper". — [FL manual: Plugin standards](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins_supported.htm)
- CLAP arrived in the FL Studio 21.3 beta (March 2024) and shipped in FL Studio 2024. — [Image-Line: FL Studio 2024 what's new](https://www.image-line.com/fl-studio-news/fl-studio-2024-whats-new/), [KVR news](https://www.kvraudio.com/news/image-line-releases-fl-studio-2024---plugins-to-fl-cloud-new-ai-features-effects-workflow-improvements-clap-support-61173)
- When a plugin is installed as both VST3 and CLAP, FL may load the VST3 by default, so the user must pick the CLAP variant explicitly in the plugin picker. — [Image-Line forum: How do you use the CLAP version](https://forum.image-line.com/viewtopic.php?p=1977912)
- `clap-juce-extensions` is MIT-licensed and unofficial. It builds a CLAP from an existing JUCE 6/7/8 project (`clap_juce_extensions_plugin(TARGET ... CLAP_ID "com.x.y" CLAP_FEATURES instrument sampler)`, which creates a `<target>_CLAP` target). Limitations: discrete parameters are not fully translated, `wrapperType` reports `Undefined`, and it cannot host CLAP. JUCE 9 is not mentioned. — [GitHub: free-audio/clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions)
- JUCE's 2024 roadmap promised native CLAP in JUCE 9. — [JUCE Roadmap Q3 2024](https://juce.com/?p=1627), [cleveraudio.org news July 2024](https://cleveraudio.org/news/july-2024/). However, the JUCE 9 release post frames CLAP as part of future APv2 work. — [JUCE 9 is available now](https://forum.juce.com/t/juce-9-is-available-now/69175). The CMake FORMATS list has no CLAP. — [CMake API.md](https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md)
- VST2: JUCE's CMake still accepts `VST` but requires you to supply the SDK path (`juce_set_vst2_sdk_path`). — [CMake API.md](https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md). Steinberg stopped licensing the VST2 SDK to new developers (2018); community discussion is at [KVR: Bye bye VST2](https://www.kvraudio.com/forum/viewtopic.php?p=9061078). I did not fetch an official Steinberg statement this session.
- The VST3 SDK is MIT-licensed since 3.8.0, bundled in JUCE 8.0.11+. — [CHANGE_LIST](https://github.com/juce-framework/JUCE/blob/master/CHANGE_LIST.md)

### Inferences
- For Sorato, use `FORMATS VST3 Standalone` and add the CLAP target later if desired. clap-juce-extensions with JUCE 9 is untested per its README, so pin JUCE 8 if CLAP matters now, or check the repo's issues.

### Gaps
- No confirmation that clap-juce-extensions builds against JUCE 9.0.x.
- No official Steinberg page was fetched for the VST2 licensing end date.

## 5. FL Studio specifics

### Takeaway
FL loads VST3 instruments as "generators" in the Channel Rack inside the Fruity Wrapper. Its wrapper exposes per-plugin options (fixed-size buffers, keyboard focus, DPI aware, Auto map outputs). FL calls MIDI note 60 "C5". It is known for highly variable block sizes, and for keyboard focus issues with plugin UIs.

### Cited Findings
- **Wrapper options** — [FL manual: Wrapper / Channel settings](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/wrapper.htm):
  - **Processing:** "Allow threaded processing", "Allow smart disable", "Make bridged", "Ensure processor state in plugin callback", "Notify about rendering mode" (tells the plugin when FL renders offline), "Process inactive inputs and outputs".
  - **Troubleshooting:** "Use fixed size buffers" (2 ms by default, to fix rendering glitches; can add delay), "Process maximum size buffers", "Use maximum buffer size from host" (both normally off), "Use time offset", "Fast idle", "Reset plugin when FL Studio resets", "Send loop position", "Allow FL Studio to undo when Ctrl+Z is pressed", "Allow FL Studio to process keyboard presses when the keyboard focus option is on".
  - **Settings/GUI:** "Keep focus" and "DPI aware" (plugin scales itself or Windows scales it).
  - **MIDI:** Input port and Output port (MIDI out from the plugin can be routed to another plugin with the same port number), "Send note release velocity", "Send pitch bend range", "Send MOD X as polyphonic aftertouch", "Send All Notes Off when playback stops" (on by default).
  - **Connections:** "Auto map outputs" assigns the plugin's outputs to mixer tracks following the plugin's own track. Manual assignment is by right-clicking the output fields; in channels, numbers are offsets from the channel's mixer track.
- **Multi-output:** generators route Auto Map Outputs correctly to consecutive mixer tracks, whereas a multi-out *effect* got routed into send tracks. — [Image-Line forum: Bus information for JUCE or iPlug2](https://forum.image-line.com/viewtopic.php?p=2051140). A 9 Mar 2026 staff reply on the same topic is only partially visible without login. — [thread](https://forum.image-line.com/viewtopic.php?p=2050961). With VST2, FL 20 mixed all three output buses onto Main, while the VST3 version had extra buses off by default. — [iPlug2 forum](https://iplug2.discourse.group/t/fl-studio-strikes-again-vst2-doubling-signal-level-solved/679)
- **Note numbering:** FL labels MIDI 60 as C5 (octaves C0–G10). Only the name differs; the MIDI number is the same. — [Novation support (FLkey)](https://support.novationmusic.com/hc/en-gb/articles/4886437587474), [futureproducers thread](https://www.futureproducers.com/forums/threads/why-is-c5-the-main-note-in-fl-studio.444750)
- **Variable buffer sizes:** FL calls `processBlock` with arbitrary sizes ("between 1 and the maximum", sometimes 1 sample), which causes DSP filter and convolution noise. Users report it goes away with "use fixed buffer size". Treat `prepareToPlay`'s `samplesPerBlock` as an upper bound and use `buffer.getNumSamples()`; pluginval tests calls larger than the prepared size. — [Dealing with variable block size in FL](https://forum.juce.com/t/dealing-with-variable-block-size-and-dsp-in-fl-studio/51385), [FL likes to change buffer sizes](https://forum.juce.com/t/fl-studio-likes-to-change-buffer-sizes-messes-up-dsp-filters/25767), [Weird dsp::Convolution noise only with FL](https://forum.juce.com/t/weird-dsp-convolution-noise-only-with-fl-studio/56823), [Issue with timing in processBlock in FL [SOLVED]](https://forum.juce.com/t/issue-with-timing-in-processblock-in-fl-studio-solved/35989)
- **Keyboard focus:** FL loses its shortcuts (for example spacebar) after clicking a VST3 UI. The fix is the wrapper option "Allow FL Studio to process keyboard presses…", saved per plugin type. — [VST3 in FL 2021, spacebar not passed](https://forum.juce.com/t/vst3-plugin-in-fl-studio-2021-spacebar-not-being-passed-onto-daw/55214), [Return keyboard focus in FL](https://forum.juce.com/t/return-keyboard-focus-in-fl-studio/50711), [PopupMenu steals focus only in FL](https://forum.juce.com/t/popupmenu-steals-keyboard-focus-only-in-fl-studio/56703)
- **Drag-and-drop out of the plugin:** one developer reports `performExternalDragDropOfFiles` from a JUCE VST3 *works* in FL Studio on Windows and macOS (but failed in Ableton). — [External drag and drop problem in plugin with some DAWs](https://forum.juce.com/t/external-drag-and-drop-problem-in-plugin-with-some-daws/31380). Drags *into* a plugin from FL's browser work, but drags from Edison reportedly never complete. — [Drag and drop to VST from Edison](https://forum.juce.com/t/drag-and-drop-to-vst-from-edison-in-fl-studio/49171), [Drag audio from FL into plugin](https://forum.juce.com/t/drag-and-drop-audio-file-from-fl-studio-into-plugin/28086)
- Unrelated FL 64-bit VST3 "no audio through plugin" issue (older, effects): [JUCE forum](https://forum.juce.com/t/fl-studio-and-vst3-no-audio-through-plugin/34945)

### Inferences
- **Scan locations:** the VST3 standard folder is `C:\Program Files\Common Files\VST3` (Steinberg spec; [VST3 plugin locations](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Locations+Format/Plugin+Locations.html), not fetched this session). CLAP's is `C:\Program Files\Common Files\CLAP`. FL's Plugin Manager (Options > Manage plugins) also lets you add custom search folders. During development, set `VST3_COPY_DIR` to a user-writable folder and add it in FL, which avoids needing admin rights for `COPY_PLUGIN_AFTER_BUILD`. After rebuilding, close FL or the plugin before copying, because the DLL is locked while loaded.
- **Generator vs effect:** `IS_SYNTH TRUE` sets the VST3 category to Instrument, so FL lists it under Generators. Give the plugin one stereo main output plus optional aux stereo outputs (`BusesProperties().withOutput("Main", stereo, true).withOutput("Out 2", stereo, false)…`). Extra buses default off and the user enables them with "Auto map outputs". Allow layouts in `isBusesLayoutSupported`.
- **MIDI in:** `NEEDS_MIDI_INPUT TRUE`. Notes arrive in the `MidiBuffer` with sample offsets inside the block, so render sample-accurately. Do not convert FL "C5" names; use MIDI numbers (60 = middle C) and display names with an option for the C3, C4 or C5 convention. **MIDI out:** `NEEDS_MIDI_OUTPUT TRUE`, then in FL set the wrapper's MIDI Output port to target another channel.
- **Transport:** read `getPlayHead()->getPosition()` each block (`getBpm()`, `getPpqPosition()`, `getIsPlaying()`, `getTimeSignature()`). Values are `Optional`, so handle missing values. With variable block sizes, compute positions per block from ppq rather than accumulating sample counts.
- **State:** `getStateInformation` should save APVTS state plus sample *file paths* (and optionally a content hash), not raw audio. Embedding sample data bloats every .flp and every undo or preset snapshot. Offer an optional "embed samples" flag only for portability.
- **DPI:** with "DPI aware" on, the plugin receives a scale factor and must scale its UI. JUCE handles this via VST3 `IPlugViewContentScaleSupport`, and JUCE 9.0.5 fixed some "VST3 hosting scaling issues" ([releases](https://github.com/juce-framework/JUCE/releases); that fix concerns hosting, not plugins). WebView content scales via CSS, so test at 125% and 150%.

### Gaps
- Not verified: whether FL's *playlist* (as opposed to the channel rack or browser) accepts external file drops from a JUCE VST3 in FL 2024/2025. Test directly.
- I found no official Image-Line documentation of VST3 bus naming or mixer mapping beyond "Auto map outputs". The 2026 staff reply was login-gated.
- No specific data on FL's AudioPlayHead quirks (for example ppq during loop wrap, or `isPlaying` in pattern mode).

## 6. Real-time safety and testing

### Takeaway
In `processBlock`, do no allocation, locks, file I/O, logging or WebView calls. Pre-allocate in `prepareToPlay` to the maximum block size, communicate through atomics and lock-free FIFOs, swap sample data via pointer exchange with deferred deletion on a background thread, and validate with pluginval (strictness ≥ 5) and AudioPluginHost.

### Cited Findings
- pluginval is a cross-platform VST/VST3/AU validator that runs tests out-of-process, in GUI or headless mode. Strictness is 1–10, and **level 5 is "generally recognised as the lowest level for host compatibility"**. Higher levels add parameter fuzzing and repeated state restore. CLI: `pluginval --strictness-level 5 <path>`, exit code 0 or 1 for CI. — [GitHub: Tracktion/pluginval](https://github.com/Tracktion/pluginval)
- pluginval deliberately calls `processBlock` with more samples than prepared, because the AudioProcessor docs say this can happen. Some developers bail out or split the call. — [Dsp::oversampling internal buffer size issue](https://forum.juce.com/t/dsp-oversampling-internal-buffer-size-issue/30342)

### Inferences
- Patterns (standard JUCE practice; reference pages such as [juce::AbstractFifo](https://docs.juce.com/master/classjuce_1_1AbstractFifo.html) and [AudioProcessorValueTreeState](https://docs.juce.com/master/classjuce_1_1AudioProcessorValueTreeState.html) were not fetched this session):
  - Read parameters via cached `std::atomic<float>*` from `apvts.getRawParameterValue`.
  - Use `juce::AbstractFifo` or a single-producer/single-consumer queue for UI→audio events and for audio→UI meters and playhead, and poll them with a Timer on the message thread.
  - Sample loading: decode on a background thread (`juce::ThreadPool`) into a new immutable `SampleData`, publish with `std::atomic<SampleData*>` or `std::atomic<std::shared_ptr>`, and have the audio thread swap and push the old pointer to a "to-delete" FIFO that a background thread frees. Never let the last `shared_ptr` reference drop on the audio thread.
  - Use `juce::ScopedNoDenormals` and `juce::SmoothedValue` for gains, plus `juce::dsp::ProcessSpec` and `prepare()` for filters with `maximumBlockSize`. Handle `numSamples` of 0 or 1 and arbitrary splits, since FL is the stress case.
  - Disk streaming for large samples can be a later step (preload the head, stream the rest), but it needs a dedicated reader thread and a ring buffer.
  - Use the JUCE AudioPluginHost (`extras/AudioPluginHost`, build with CMake `-DJUCE_BUILD_EXTRAS=ON`) for fast iteration, then pluginval, then FL with fixed-size buffers both off and on.

### Gaps
- No FL-specific real-time safety documentation was found. Beyond the variable-buffer behaviour above, FL threading (threaded processing on) means multiple instances run on different threads, so avoid global mutable state.

## 7. Loading third-party DLLs (onnxruntime.dll) from a VST3 on Windows

### Takeaway
Windows resolves a plugin's dependent DLLs against the **host exe's** directory and the system paths, not the plugin's folder. Windows 11 also ships its own `onnxruntime.dll` in System32, which can shadow yours. Ship the DLL inside the bundle (`Sorato.vst3/Contents/x86_64-win/`), delay-load it, and load it explicitly by absolute path with `LoadLibraryExW(..., LOAD_WITH_ALTERED_SEARCH_PATH)`, or a `__pfnDliNotifyHook2` hook, before first use. Renaming the DLL avoids collisions.

### Cited Findings
- onnxruntime's own commit notes that dependencies loaded via `LoadLibraryEx()` search the host .exe's directory rather than onnxruntime.dll's folder. The fix is a `__pfnDliNotifyHook2` delay-load hook that loads from an absolute path built from onnxruntime.dll's folder, or alternatively preloading the DLLs. — [onnxruntime commit (semanticdiff mirror)](https://app.semanticdiff.com/gh/microsoft/onnxruntime/commit/8680244ebc4457ac3fef7bb504d3560259766ae6)
- `onnxruntime.dll` in System32 takes precedence over the copy beside the dependent DLL. A JUCE user notes Windows already has a minimal onnxruntime in system32, and another reports that renaming the DLL ("rename_dll") solved it. — [JUCE forum: Deploying an ONNX model](https://forum.juce.com/t/deploying-an-onnx-model/59753/4), [Our first commercial plugin using ONNX](https://forum.juce.com/t/our-first-commercial-plugin-using-onnx/58195?page=2), [PyQt6 + onnxruntime DLL conflict (Nov 2025)](https://riverbankcomputing.com/pipermail/pyqt/2025-November/046381.html)
- A LibTorch VST3 loaded in AudioPluginHost but not in DAWs until its folder was added to PATH. This is the same search-path issue. — [Steinberg forum](https://forums.steinberg.net/t/libtorch-dll-not-found-when-scanning-plugin/987231)
- JUCE forum advice: use `juce::DynamicLibrary` and resolve functions at runtime, and place DLLs properly from the installer. — [Right way to include DLLs](https://forum.juce.com/t/right-way-in-include-dylib-dlls-for-installer/60289/3), [Windows plugin + dynamic linked library](https://forum.juce.com/t/windows-plugin-dynamic-linked-library-dynamic-runtime-how-to-do-it-right/42033)
- DLL search order and the `LOAD_WITH_ALTERED_SEARCH_PATH` and `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR` flags: [MS Learn: Dynamic-link library search order](https://learn.microsoft.com/windows/win32/dlls/dynamic-link-library-search-order), [LoadLibraryExW](https://learn.microsoft.com/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw), [Linker /DELAYLOAD](https://learn.microsoft.com/cpp/build/reference/delayload-delay-load-import) (not fetched this session)

### Inferences
- Recipe:
  1. Link `onnxruntime.lib` with `/DELAYLOAD:onnxruntime.dll` (plus `delayimp.lib`).
  2. At plugin init (before any Ort call), get the plugin module path. Use `GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, ...)`, or JUCE's `File::getSpecialLocation(currentExecutableFile)`, which returns the plugin DLL inside a plugin.
  3. Build `<bundle>/Contents/x86_64-win/onnxruntime.dll` and call `LoadLibraryExW(path, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH)`. Once a module with that name is loaded, the delay-load resolves to it.
  4. Better yet, rename it (for example `sorato_onnxruntime.dll`) to avoid both System32's copy and another plugin's different ORT version already loaded in the same FL process, because module names are process-global.
  5. Fail gracefully: catch the delay-load exception or check the `HMODULE`, and disable the AI features instead of crashing FL's scanner.
- Alternatively, link ONNX Runtime statically (custom build) to avoid every DLL issue, at the cost of binary size.
- Copy the DLL into the bundle with a `POST_BUILD` `add_custom_command` that runs before the VST3 copy step. Make sure the `moduleinfo.json` generation (VST3_AUTO_MANIFEST) can still load the plugin, which means the DLL must be findable by the step that loads the plugin at build time.

### Gaps
- Not verified this session: Microsoft's exact current wording on whether `LOAD_WITH_ALTERED_SEARCH_PATH` beats the System32 known-DLL lookup for a same-named module. Renaming is the robust choice.
- Not verified: whether FL Studio's plugin scanner (which loads plugins in a separate process) handles delay-load failures cleanly.
