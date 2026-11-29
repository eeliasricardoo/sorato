#pragma once

#include "Sampler.h"

#include <atomic>

namespace sorato
{

/** A 16th-note step sequencer for the pads. The pattern is written on the message thread (atomics) and played on
    the audio thread, locked to a musical position given in quarter notes (ppq), so it follows the host exactly. */
class Sequencer
{
public:
    static constexpr int maxSteps = 64;   // 4 bars of 16ths

    //==============================================================================  message thread
    void setSteps (int steps) noexcept             { this->steps.store (juce::jlimit (1, maxSteps, steps)); }
    void setSwing (float amount) noexcept          { swing.store (juce::jlimit (0.0f, 1.0f, amount)); }
    void setRow (int pad, uint64_t bits) noexcept  { if (pad >= 0 && pad < numPads) rows[pad].store (bits); }

    int getSteps() const noexcept                  { return steps.load(); }
    float getSwing() const noexcept                { return swing.load(); }
    uint64_t getRow (int pad) const noexcept       { return pad >= 0 && pad < numPads ? rows[pad].load() : 0; }
    bool isEmpty() const noexcept;

    //==============================================================================  audio thread
    /** Schedules the pads that fall inside this block. `ppqStart` is the musical position of the block's first
        sample, in quarter notes. Steps that start in the block are sent to `sampler`. */
    void process (Sampler& sampler, double ppqStart, double bpm, int numSamples, double sampleRate) noexcept;

    /** Stops what is held (pads in Hold or Loop mode) when playback stops or jumps. */
    void releaseAll (Sampler& sampler) noexcept;

    /** The step being played now (0..steps-1), or -1 when stopped. */
    int getCurrentStep() const noexcept            { return currentStep.load(); }
    void setStopped() noexcept                     { currentStep.store (-1); }

    /** Forget the previous block: the next process() starts clean (after a stop or a jump). */
    void reset() noexcept                          { lastStepTriggered = -1; lastEnd = -1.0; }

private:
    struct PendingOff { int pad = -1; double ppq = 0.0; };
    static constexpr int maxPending = 64;

    std::atomic<uint64_t> rows[numPads] {};
    std::atomic<int> steps { 16 };
    std::atomic<float> swing { 0.0f };
    std::atomic<int> currentStep { -1 };

    PendingOff pending[maxPending];
    long long lastStepTriggered = -1;   // guards against a step firing twice at a block boundary
    double lastEnd = -1.0;
};

} // namespace sorato
