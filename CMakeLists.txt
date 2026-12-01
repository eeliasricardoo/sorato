cmake_minimum_required(VERSION 3.24)

# macOS: universal binary, minimum macOS 11. Must be set before project().
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()

project(Sorato VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Windows: link the C++ runtime statically so the plugin has no extra DLL dependency inside the DAW.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(SORATO_BUILD_UI "Build the React UI with npm at configure time" ON)
option(SORATO_COPY_PLUGIN "Copy the VST3 to the system VST3 folder after building" OFF)

# ----------------------------------------------------------------------------------------------
# JUCE (pinned)
# ----------------------------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.6
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# Time-stretching that keeps the pitch (used by "Keep pitch" tempo sync). MIT licence, header-only.
FetchContent_Declare(signalsmith-stretch
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
    GIT_TAG        1.4.0
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(signalsmith-stretch)

# ----------------------------------------------------------------------------------------------
# Windows: JUCE links WebView2 statically and needs the Microsoft.Web.WebView2 NuGet package.
# Download it once into the build folder so the project builds with no manual setup.
# ----------------------------------------------------------------------------------------------
if(WIN32)
    set(SORATO_WV2_ROOT "${CMAKE_BINARY_DIR}/webview2")
    set(SORATO_WV2_PKG  "${SORATO_WV2_ROOT}/Microsoft.Web.WebView2")
    if(NOT EXISTS "${SORATO_WV2_PKG}/build/native/include/WebView2.h")
        message(STATUS "Downloading Microsoft.Web.WebView2 NuGet package")
        file(MAKE_DIRECTORY "${SORATO_WV2_ROOT}")
        file(DOWNLOAD "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2"
             "${SORATO_WV2_ROOT}/webview2.zip" TLS_VERIFY ON STATUS wv2_status)
        list(GET wv2_status 0 wv2_code)
        if(NOT wv2_code EQUAL 0)
            message(FATAL_ERROR "Could not download WebView2 package: ${wv2_status}")
        endif()
        file(ARCHIVE_EXTRACT INPUT "${SORATO_WV2_ROOT}/webview2.zip" DESTINATION "${SORATO_WV2_PKG}")
    endif()
    set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${SORATO_WV2_ROOT}" CACHE PATH "WebView2 package folder" FORCE)
endif()

# ----------------------------------------------------------------------------------------------
# UI: build the React app, then embed every file of ui/dist into the plugin (flat file names).
# ----------------------------------------------------------------------------------------------
set(SORATO_UI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ui")
find_program(SORATO_NPM NAMES npm.cmd npm)
if(SORATO_BUILD_UI AND SORATO_NPM)
    message(STATUS "Building UI with npm")
    if(NOT EXISTS "${SORATO_UI_DIR}/node_modules")
        execute_process(COMMAND "${SORATO_NPM}" ci
                        WORKING_DIRECTORY "${SORATO_UI_DIR}" RESULT_VARIABLE ui_ci)
        if(NOT ui_ci EQUAL 0)
            message(FATAL_ERROR "npm ci failed in ui/")
        endif()
    endif()
    execute_process(COMMAND "${SORATO_NPM}" run build
                    WORKING_DIRECTORY "${SORATO_UI_DIR}" RESULT_VARIABLE ui_build)
    if(NOT ui_build EQUAL 0)
        message(FATAL_ERROR "npm run build failed in ui/")
    endif()
elseif(SORATO_BUILD_UI)
    message(WARNING "npm not found: the plugin will show a placeholder page instead of the real UI.")
endif()

file(GLOB_RECURSE SORATO_UI_FILES CONFIGURE_DEPENDS "${SORATO_UI_DIR}/dist/*")
list(APPEND SORATO_UI_FILES "${SORATO_UI_DIR}/fallback/fallback.html")

juce_add_binary_data(SoratoUI
    HEADER_NAME "SoratoUI.h"
    NAMESPACE   SoratoUI
    SOURCES     ${SORATO_UI_FILES})
set_target_properties(SoratoUI PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ----------------------------------------------------------------------------------------------
# The plugin
# ----------------------------------------------------------------------------------------------
set(SORATO_FORMATS VST3 Standalone)
if(SORATO_COPY_PLUGIN)
    set(SORATO_COPY TRUE)
else()
    set(SORATO_COPY FALSE)
endif()

juce_add_plugin(Sorato
    COMPANY_NAME                "Sorato Study"
    PRODUCT_NAME                "Sorato"
    BUNDLE_ID                   "com.soratostudy.sorato"
    PLUGIN_MANUFACTURER_CODE    Sstd
    PLUGIN_CODE                 Srt1
    FORMATS                     ${SORATO_FORMATS}
    VST3_CATEGORIES             Instrument Sampler
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    NEEDS_WEBVIEW2              TRUE
    COPY_PLUGIN_AFTER_BUILD     ${SORATO_COPY})

target_sources(Sorato PRIVATE
    source/PluginProcessor.cpp
    source/PluginEditor.cpp
    source/Sampler.cpp
    source/Analysis.cpp
    source/SampleLoader.cpp
    source/Sequencer.cpp
    source/Exporter.cpp
    source/Stretcher.cpp)

target_include_directories(Sorato PRIVATE source)

target_compile_definitions(Sorato PUBLIC
    JUCE_WEB_BROWSER=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    SORATO_VERSION_STRING="${PROJECT_VERSION}")

if(WIN32)
    # Link WebView2 statically (needs the NuGet package fetched above). This also enables the
    # web view resource provider that serves the embedded UI.
    target_compile_definitions(Sorato PUBLIC JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
endif()

# Offline checks of the audio engine (no host, no UI): cmake -DSORATO_BUILD_TESTS=ON, then run SoratoTests.
option(SORATO_BUILD_TESTS "Build the audio engine checks" OFF)
if(SORATO_BUILD_TESTS)
    juce_add_console_app(SoratoTests PRODUCT_NAME "SoratoTests")
    target_sources(SoratoTests PRIVATE
        tests/main.cpp
        source/Sampler.cpp
        source/Analysis.cpp
        source/SampleLoader.cpp
    source/Sequencer.cpp
    source/Exporter.cpp
    source/Stretcher.cpp)
    target_include_directories(SoratoTests PRIVATE source)
    target_compile_definitions(SoratoTests PRIVATE JUCE_STRICT_REFCOUNTEDPOINTER=1)
    target_link_libraries(SoratoTests
        PRIVATE juce::juce_audio_formats juce::juce_audio_basics juce::juce_dsp juce::juce_core signalsmith-stretch
        PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    # The whole song flow through the real processor, with its background worker and message loop.
    juce_add_console_app(SoratoFlowTests PRODUCT_NAME "SoratoFlowTests")
    target_sources(SoratoFlowTests PRIVATE
        tests/flow.cpp
        source/PluginProcessor.cpp
        source/PluginEditor.cpp
        source/Sampler.cpp
        source/Analysis.cpp
        source/SampleLoader.cpp
    source/Sequencer.cpp
    source/Exporter.cpp
    source/Stretcher.cpp)
    target_include_directories(SoratoFlowTests PRIVATE source)
    target_compile_definitions(SoratoFlowTests PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_STRICT_REFCOUNTEDPOINTER=1 SORATO_VERSION_STRING="${PROJECT_VERSION}")
    target_link_libraries(SoratoFlowTests PRIVATE signalsmith-stretch SoratoUI juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_gui_extra
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    if(WIN32)
        target_compile_definitions(SoratoFlowTests PRIVATE JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
        target_link_libraries(SoratoFlowTests PRIVATE juce::juce_webview2)
    else()
        target_compile_definitions(SoratoFlowTests PRIVATE JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0)
    endif()
endif()

target_link_libraries(Sorato
    PRIVATE
        SoratoUI
        signalsmith-stretch
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
