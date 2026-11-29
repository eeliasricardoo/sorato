#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <cstdint>

namespace sorato
{

constexpr int numPads      = 16;
constexpr int firstPadNote = 36;   // MIDI note of pad 1 (pads 1-16 = notes 36-51)
constexpr int maxVoices    = 32;

enum class PadMode : int
{
    hit  = 0,   // plays the whole chop, ignores note-off
    hold = 1,   // plays while the key is held
    loop = 2    // loops the chop while the key is held
};

/** One loaded sound. Immutable after it has been published to the audio thread. */
struct SampleData : public juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<SampleData>;

    juce::AudioBuffer<float> audio;   // always 2 channels
    double sampleRate = 44100.0;
    juce::String name;
    juce::String path;
    bool isDemo = false;
    juce::String demoKind;   // "loop" or "song" for the built-in demos, empty otherwise

    int64_t numSamples() const noexcept     { return (int64_t) audio.getNumSamples(); }
    double durationSeconds() const noexcept { return sampleRate > 0.0 ? (double) numSamples() / sampleRate : 0.0; }
};

} // namespace sorato
