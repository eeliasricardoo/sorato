#pragma once

#include "Analysis.h"
#include "Common.h"
#include "Sampler.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

#include <memory>
#include <vector>

namespace sorato
{

/** What a background job hands back to the message thread. */
struct JobResult
{
    uint64_t generation = 0;
    SampleData::Ptr data;
    AnalysisResult analysis;
    juce::String error;
};

class AnalysisWorker;

class SoratoProcessor : public juce::AudioProcessor,
                        public juce::ChangeBroadcaster,
                        private juce::Timer
{
public:
    SoratoProcessor();
    ~SoratoProcessor() override;

    //==============================================================================  AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override               { return true; }

    const juce::String getName() const override   { return "Sorato"; }
    bool acceptsMidi() const override             { return true; }
    bool producesMidi() const override            { return false; }
    bool isMidiEffect() const override            { return false; }
    double getTailLengthSeconds() const override  { return 0.0; }

    int getNumPrograms() override                                   { return 1; }
    int getCurrentProgram() override                                { return 0; }
    void setCurrentProgram (int) override                           {}
    const juce::String getProgramName (int) override                { return {}; }
    void changeProgramName (int, const juce::String&) override      {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================  used by the UI (message thread)
    void loadFile (const juce::File& file);
    void loadDemo();
    void rechop (int maxChops, float sensitivity);
    void setChopStarts (std::vector<double> secondsFromStart);
    void setPad (int index, const juce::var& settings);
    void triggerPad (int index, bool down, float velocity);

    juce::var buildStateVar() const;
    Sampler& getSampler() noexcept { return sampler; }

    void applyResult (JobResult&& result);   // called by the worker through the message thread

    juce::AudioProcessorValueTreeState apvts;

private:
    void timerCallback() override;
    void assignPads();
    void applyPadSettingsFrom (const juce::ValueTree& padsTree);
    void restoreFromState (const juce::ValueTree& tree);
    uint64_t nextGeneration() noexcept;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    Sampler sampler;
    std::atomic<float>* gainParam = nullptr;

    // Message-thread state describing the loaded sound.
    SampleData::Ptr sample;
    std::vector<float> peaks;
    std::vector<double> chopStarts;
    double bpm = 0.0, bpmConfidence = 0.0;
    bool busy = false;
    bool missingFile = false;
    juce::String lastError;
    juce::String missingPath;
    uint64_t generation = 0;
    AnalysisSettings lastSettings;

    std::unique_ptr<AnalysisWorker> worker;

    JUCE_DECLARE_WEAK_REFERENCEABLE (SoratoProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoratoProcessor)
};

} // namespace sorato
