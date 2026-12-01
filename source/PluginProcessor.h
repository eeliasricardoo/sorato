#pragma once

#include "Analysis.h"
#include "Common.h"
#include "Exporter.h"
#include "Sampler.h"
#include "Sequencer.h"
#include "Stretcher.h"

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

    SampleData::Ptr data;            // the sound the pads work on (a whole short sound, or a part of a song)
    AnalysisResult analysis;         // peaks / chops / tempo of `data`

    // Long songs: the whole file, its overview and the parts Sorato suggests.
    bool keepSource = false;         // true: leave the existing song and suggestions untouched
    SampleData::Ptr source;
    std::vector<float> sourcePeaks;
    std::vector<Candidate> candidates;
    double sourceBpm = 0.0;
    bool digMode = false;            // true: show the song and its suggested parts, no chops yet
    double regionStart = 0.0, regionEnd = 0.0;

    // tempo sync "keep pitch": a time-stretched copy of `stretchBase`
    bool isStretch = false;
    SampleData::Ptr stretchBase;
    double stretchFactor = 1.0, stretchTargetBpm = 0.0, stretchBaseBpm = 0.0;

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
    void loadDemoLoop();
    void loadDemoSong();

    /** Takes the part [start, end] (seconds) of the song and turns it into chops on the pads. */
    void pickRegion (double startSeconds, double endSeconds);
    void backToSong();

    /** Loops a part of the song so you can hear it before choosing. */
    void previewRegion (double startSeconds, double endSeconds);
    void stopPreview();

    void rechop (int maxChops, float sensitivity);
    void setChopStarts (std::vector<double> secondsFromStart);
    void setPad (int index, const juce::var& settings);
    void triggerPad (int index, bool down, float velocity);

    /** The loop pattern: { steps, swing, pattern: [[0/1 per step] per pad] }. */
    void setSequence (const juce::var& sequence);
    /** Plays the pattern on Sorato's own clock. When the host is playing, the host's position is used instead. */
    void setSeqPlaying (bool shouldPlay);

    /** Writes chops / loop MIDI / loop audio into Documents/Sorato/<name>. Returns { ok, folder, files, error }. */
    juce::var exportNow (const juce::var& options);

    void undo();
    void redo();

    /** Tempo sync: 0 = off, 1 = Speed (pitch follows), 2 = Keep pitch (time-stretch). Follows the host's tempo. */
    void setMono (bool m);
    void setKeyShift (int semitones);      // whole sample

    void setSyncMode (int mode);
    /** Corrects the sample's tempo (e.g. half or double time). 0 = back to the detected tempo. */
    void setSampleBpm (double bpmValue);
    double getHostBpm() const noexcept { return hostBpmNow.load(); }

    juce::var buildStateVar() const;
    Sampler& getSampler() noexcept { return sampler; }
    Sequencer& getSequencer() noexcept { return sequencer; }
    bool isSequencerRunning() const noexcept { return seqRunning.load(); }

    void applyResult (JobResult&& result);   // called by the worker through the message thread

    juce::AudioProcessorValueTreeState apvts;

private:
    void timerCallback() override;
    void assignPads();
    double effectiveSampleBpm() const;
    SampleData::Ptr playingSample() const { return synced != nullptr ? synced : sample; }
    void updateSync();
    void updateRenders();
    void finishRender (int pad, SampleData::Ptr from, SampleData::Ptr result);
    void clearSynced();
    void refreshSyncAtomics();
    void applyPadSettingsFrom (const juce::ValueTree& padsTree);
    void restoreFromState (const juce::ValueTree& tree);
    uint64_t nextGeneration() noexcept;
    void submitDemoOrFile (int kind, const juce::File& file, bool useRestore, std::vector<double> restoreChops, bool hasRegion, double rs, double re);

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // undo / redo: snapshots of everything the user edits on one sound
    struct Snapshot
    {
        std::vector<double> chops;
        int mode[numPads] = {};
        float pitch[numPads] = {}, gain[numPads] = {};
        float filter[numPads] = {}, attack[numPads] = {}, release[numPads] = {};
        bool reverse[numPads] = {}, favorite[numPads] = {};
        float timePct[numPads] = {};
        int keyShift[numPads] = {};
        int globalKey = 0;
        uint64_t rows[numPads] = {};
        int steps = 16;
        float swing = 0.0f;
    };

    Snapshot takeSnapshot() const;
    void applySnapshot (const Snapshot& s);
    void pushUndo (const juce::String& kind);

    std::vector<Snapshot> undoStack, redoStack;
    juce::String lastUndoKind;
    juce::uint32 lastUndoTime = 0;

    Sampler sampler;
    Sequencer sequencer;
    std::atomic<float>* gainParam = nullptr;

    // transport for the sequencer (audio thread unless noted)
    std::atomic<bool> internalPlaying { false };   // set from the UI
    std::atomic<bool> seqRunning { false };
    std::atomic<double> fallbackBpm { 120.0 };      // used when the host gives no tempo
    double internalPpq = 0.0;
    bool wasRunning = false;
    double sampleRateHz = 44100.0;

    // tempo sync
    int syncMode = 0;
    double sampleBpmOverride = 0.0, pendingOverride = -1.0;
    SampleData::Ptr synced;   // time-stretched copy of `sample` for "Keep pitch"
    double syncScale = 1.0, syncedForBpm = 0.0, syncedBaseBpm = 0.0;
    bool stretching = false;
    uint64_t stretchGeneration = 0;
    std::atomic<int> syncModeA { 0 };
    std::atomic<double> sampleBpmA { 0.0 };
    std::atomic<double> hostBpmNow { 0.0 };

    // Message-thread state describing what is loaded.
    SampleData::Ptr sample;            // what the sampler plays now
    mutable const SampleData* keyOf = nullptr;  // which sample `keyCache` was computed for
    mutable KeyResult keyCache;
    SampleData::Ptr source;            // the whole song, when `sample` is a part of it (or while digging)
    std::vector<float> peaks;          // overview of `sample`
    std::vector<float> sourcePeaks;    // overview of `source`
    std::vector<Candidate> candidates;
    std::vector<double> chopStarts;
    double bpm = 0.0, bpmConfidence = 0.0, sourceBpm = 0.0;
    bool digMode = false;
    double regionStart = 0.0, regionEnd = 0.0;
    bool busy = false;
    bool missingFile = false;
    juce::String lastError;
    juce::String missingPath;
    uint64_t generation = 0;
    AnalysisSettings lastSettings;

    std::unique_ptr<AnalysisWorker> worker;
    std::atomic<uint32_t> renderPending { 0 };
    juce::ThreadPool renderPool { 1 };   // last member: stopped first

    JUCE_DECLARE_WEAK_REFERENCEABLE (SoratoProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoratoProcessor)
};

} // namespace sorato
