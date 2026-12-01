#pragma once

#include "Common.h"

#include <atomic>

namespace sorato
{

/** Settings of one pad. Written on the message thread, read on the audio thread. */
struct PadSettings
{
    std::atomic<int64_t> start { 0 };        // in source samples
    std::atomic<int64_t> end   { 0 };
    std::atomic<float>   gain  { 1.0f };     // linear
    std::atomic<float>   pitch { 0.0f };     // semitones
    std::atomic<int>     mode  { (int) PadMode::hit };
    std::atomic<bool>    assigned { false };
    std::atomic<float>   filter    { 0.0f };    // -1 (low-pass) .. 0 (off) .. +1 (high-pass)
    std::atomic<float>   attackMs  { 2.0f };
    std::atomic<float>   releaseMs { 8.0f };
    std::atomic<bool>    reverse   { false };
    std::atomic<bool>    favorite  { false };   // UI only
    std::atomic<float>   timePct   { 100.0f };  // speed, 50..200 %, pitch kept
    std::atomic<int>     keyShift  { 0 };       // semitones, length kept
};

/** The sample player: 16 pads, 32 voices. process() is real-time safe (no allocation, no locks). */
class Sampler
{
public:
    Sampler();

    //==============================================================================  audio thread
    void prepare (double sampleRate);
    void process (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi);

    //==============================================================================  message thread
    /** Publishes a new sound to the audio thread. The old one stays alive for a while. */
    void setSample (SampleData::Ptr newSample);
    void collectGarbage();

    /** Queues a pad press/release from the UI. Call from the message thread only. */
    void postTrigger (int pad, bool down, float velocity);

    /** Audio thread only: play (or release) a pad at a sample position inside the block that process() is about to render.
        Used by the step sequencer. */
    void schedule (int pad, bool down, float velocity, int samplePosition) noexcept;

    /** Mono: a new pad cuts every other one. Poly: pads play together. */
    /** Shifts the key of every pad (semitones), on top of each pad's own Key Shift. */
    void setGlobalKey (int semitones) noexcept   { globalKey.store (juce::jlimit (-12, 12, semitones)); }
    int  getGlobalKey() const noexcept           { return globalKey.load(); }

    /** Message thread. Does pad `pad` need a time-stretched / key-shifted copy that does not exist yet? */
    bool needsRender (int pad, int64_t& start, int64_t& end, double& speedPercent, double& semitones) const;
    void setRendered (int pad, SampleData::Ptr data);

    void setMono (bool m) noexcept               { mono.store (m); }
    bool isMono() const noexcept                 { return mono.load(); }

    void setMasterGain (float linear) noexcept   { masterGain.store (linear); }

    /** Plays every new pad faster (>1) or slower (<1), pitch following: "Speed" tempo sync. */
    void setTempoRatio (double ratio) noexcept   { tempoRatio.store (juce::jlimit (0.25, 4.0, ratio)); }

    SampleData::Ptr getOwner() const            { return owner; }

    uint32_t getPlayingMask() const noexcept     { return playingMask.load(); }
    float    getPlayhead() const noexcept        { return playhead.load(); }   // 0..1, or -1 when silent

    /** pads[0..15] are the 16 pads; pads[numPads] is a hidden preview slot used to audition a region of a song. */
    PadSettings pads[numPads + 1];

private:
    struct Voice
    {
        bool    active = false;
        bool    releasing = false;
        bool    loop = false;
        int     pad = -1;
        uint64_t age = 0;
        double  pos = 0.0, inc = 1.0;
        int64_t start = 0, end = 0;
        float   gain = 1.0f, env = 0.0f;
        const SampleData* src = nullptr;
        bool    reverse = false;
        float   atkStep = 0.01f, relStep = 0.005f;
        float   fa1 = 0, fa2 = 0, fa3 = 0, fk = 0;   // filter coefficients
        int     fmode = 0;                           // 0 off, 1 low-pass, 2 high-pass
        float   ic1[2] = {}, ic2[2] = {};
    };

    struct Trigger { int pad = 0; bool down = false; float velocity = 1.0f; };

    // One thing to do at a sample position. order: 0 = UI, 1 = sequencer, 2 = MIDI (breaks ties at equal times)
    struct Event { int pos = 0; int pad = 0; bool down = false; float velocity = 1.0f; int order = 0; };
    static constexpr int maxScheduled = 256;
    static constexpr int releaseAllPad = -2;
    Event sched[maxScheduled];
    int schedCount = 0;

    void syncSample();
    void handleTrigger (int pad, bool down, float velocity);
    void releasePad (int pad);
    void renderVoices (juce::AudioBuffer<float>& out, int start, int num);
    Voice* findVoice();

    // The audio thread only ever sees a raw pointer. The message thread owns the sample and keeps
    // retired ones alive for a few seconds, so the audio thread never frees memory.
    std::atomic<const SampleData*> active { nullptr };
    const SampleData* current = nullptr;
    SampleData::Ptr owner;
    struct Retired { SampleData::Ptr data; juce::int64 time; };
    juce::Array<Retired> retired;

    juce::AbstractFifo fifo { 128 };
    Trigger fifoData[128];

    Voice voices[maxVoices];
    uint64_t ageCounter = 0;
    double hostRate = 44100.0;
    float attackStep = 0.01f, releaseStep = 0.005f;

    std::atomic<float>    masterGain { 1.0f };
    std::atomic<double>   tempoRatio { 1.0 };
    std::atomic<bool>     mono { false };
    std::atomic<int>      globalKey { 0 };
    std::atomic<const SampleData*> rendered[numPads] = {};
    SampleData::Ptr renderedOwner[numPads];
    std::atomic<uint32_t> playingMask { 0 };
    std::atomic<float>    playhead { -1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sampler)
};

} // namespace sorato
