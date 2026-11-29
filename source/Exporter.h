#pragma once

#include "Common.h"
#include "Sampler.h"
#include "Sequencer.h"

namespace sorato
{

struct ExportOptions
{
    bool chops = true;        // one WAV per pad
    bool loopMidi = true;     // the pattern as a MIDI clip for the piano roll (notes 36-51)
    bool loopAudio = true;    // the pattern played through the pads, as one WAV
    double bpm = 120.0;       // tempo of the MIDI clip and of the rendered loop
};

struct ExportResult
{
    juce::File folder;
    juce::StringArray files;
    juce::String error;
};

/** Writes the chops, the loop as MIDI and the loop as audio into `folder`. Message thread (it can take a moment). */
ExportResult exportProject (const SampleData::Ptr& sample, const Sampler& pads, const Sequencer& pattern,
                            const ExportOptions& options, const juce::File& folder);

/** Plays the pattern offline through a private copy of the pads. Used for the loop WAV and by the tests. */
juce::AudioBuffer<float> renderLoop (const SampleData::Ptr& sample, const Sampler& pads, const Sequencer& pattern, double bpm);

} // namespace sorato
