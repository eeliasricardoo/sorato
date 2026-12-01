#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "SampleLoader.h"

#include <algorithm>
#include <cmath>

namespace sorato
{

//==============================================================================
// Background worker: loads files and runs the analysis, one job at a time ("latest request wins").

class AnalysisWorker : public juce::Thread
{
public:
    struct Job
    {
        enum class Kind { file, demoLoop, demoSong, rechop, region, stretch };

        Kind kind = Kind::demoLoop;
        juce::File file;
        SampleData::Ptr existing;        // rechop: the working sound; region: the whole song
        AnalysisSettings settings;
        bool useRestore = false;         // keep these chops instead of detecting new ones
        std::vector<double> restoreChops;
        bool hasRegion = false;          // after loading a long song, go straight to this part of it
        double regionStart = 0.0, regionEnd = 0.0;
        uint64_t generation = 0;
        double stretchFactor = 1.0, stretchTargetBpm = 0.0, stretchBaseBpm = 0.0;   // for Kind::stretch
    };

    explicit AnalysisWorker (juce::WeakReference<SoratoProcessor> o)
        : juce::Thread ("Sorato analysis"), owner (std::move (o))
    {
        startThread (juce::Thread::Priority::background);
    }

    ~AnalysisWorker() override
    {
        signalThreadShouldExit();
        notify();
        stopThread (10000);
    }

    void submit (Job job)
    {
        {
            const juce::ScopedLock sl (lock);

            // a stretch must never replace a load that has not started yet, so it has its own slot
            if (job.kind == Job::Kind::stretch)
            {
                pendingStretch = std::move (job);
                hasPendingStretch = true;
            }
            else
            {
                pending = std::move (job);
                hasPending = true;
            }
        }

        notify();
    }

    void run() override
    {
        while (! threadShouldExit())
        {
            Job job;
            bool gotJob = false;

            {
                const juce::ScopedLock sl (lock);

                if (hasPending)
                {
                    job = std::move (pending);
                    hasPending = false;
                    gotJob = true;
                }
                else if (hasPendingStretch)
                {
                    job = std::move (pendingStretch);
                    hasPendingStretch = false;
                    gotJob = true;
                }
            }

            if (! gotJob)
            {
                wait (-1);
                continue;
            }

            JobResult result = process (job);

            if (threadShouldExit())
                return;

            juce::MessageManager::callAsync ([weak = owner, r = std::move (result)]() mutable
            {
                if (auto* p = weak.get())
                    p->applyResult (std::move (r));
            });
        }
    }

private:
    static void analyseWorkingSound (JobResult& r, const Job& job)
    {
        r.analysis = analyse (*r.data, job.settings);

        if (job.useRestore && ! job.restoreChops.empty())
            r.analysis.chops = job.restoreChops;
    }

    JobResult process (const Job& job)
    {
        JobResult r;
        r.generation = job.generation;

        if (job.kind == Job::Kind::stretch)
        {
            r.isStretch = true;
            r.keepSource = true;
            r.stretchBase = job.existing;
            r.stretchFactor = job.stretchFactor;
            r.stretchTargetBpm = job.stretchTargetBpm;
            r.stretchBaseBpm = job.stretchBaseBpm;

            if (job.existing != nullptr)
                r.data = stretchSample (*job.existing, job.stretchFactor);

            return r;
        }

        if (job.kind == Job::Kind::rechop)
        {
            r.keepSource = true;
            r.data = job.existing;

            if (r.data != nullptr)
                analyseWorkingSound (r, job);

            return r;
        }

        if (job.kind == Job::Kind::region)
        {
            r.keepSource = true;
            r.regionStart = job.regionStart;
            r.regionEnd = job.regionEnd;

            if (job.existing != nullptr)
                r.data = trimSample (*job.existing, job.regionStart, job.regionEnd);

            if (r.data == nullptr)
                r.error = "That part is too short to sample.";
            else
                analyseWorkingSound (r, job);

            return r;
        }

        SampleData::Ptr full;

        if (job.kind == Job::Kind::file)
            full = loadSampleFile (job.file, r.error);
        else if (job.kind == Job::Kind::demoSong)
            full = makeDemoSong();
        else
            full = makeDemoLoop();

        if (full == nullptr)
            return r;

        if (full->durationSeconds() <= songThresholdSeconds)
        {
            r.data = full;
            analyseWorkingSound (r, job);
            return r;
        }

        // A whole song: overview + suggested parts. Chops only come once a part is chosen.
        r.source = full;
        r.sourcePeaks = computePeaks (*full, numPeakColumns);
        r.candidates = findCandidates (*full, 8, &r.sourceBpm);

        if (job.hasRegion)
        {
            r.regionStart = job.regionStart;
            r.regionEnd = job.regionEnd;
            r.data = trimSample (*full, job.regionStart, job.regionEnd);

            if (r.data != nullptr)
            {
                analyseWorkingSound (r, job);
                return r;
            }
        }

        r.data = full;
        r.digMode = true;
        r.analysis.peaks = r.sourcePeaks;
        r.analysis.bpm = r.sourceBpm;
        return r;
    }

    juce::WeakReference<SoratoProcessor> owner;
    juce::CriticalSection lock;
    Job pending, pendingStretch;
    bool hasPending = false, hasPendingStretch = false;
};

//==============================================================================

juce::AudioProcessorValueTreeState::ParameterLayout SoratoProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "gain", 1 }, "Master",
                                                             juce::NormalisableRange<float> (-24.0f, 6.0f, 0.1f), 0.0f,
                                                             juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return layout;
}

SoratoProcessor::SoratoProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    gainParam = apvts.getRawParameterValue ("gain");
    worker = std::make_unique<AnalysisWorker> (juce::WeakReference<SoratoProcessor> (this));
    startTimer (250);
}

SoratoProcessor::~SoratoProcessor()
{
    stopTimer();
    worker.reset();   // joins the thread before anything else goes away
}

void SoratoProcessor::timerCallback()
{
    sampler.collectGarbage();
    updateSync();   // the host's tempo may have changed
    updateRenders();
}

//==============================================================================  audio

void SoratoProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRateHz = sampleRate;
    sampler.prepare (sampleRate);
    sequencer.reset();
    internalPpq = 0.0;
    wasRunning = false;
}

bool SoratoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SoratoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    sampler.setMasterGain (juce::Decibels::decibelsToGain (gainParam->load()));

    // Where are we in the song? The host's position wins; without one (standalone, or the host is stopped)
    // the loop can run on Sorato's own clock.
    bool hostPlaying = false;
    double hostPpq = 0.0, hostBpm = 0.0;

    if (auto* head = getPlayHead())
    {
        if (const auto pos = head->getPosition())
        {
            hostPlaying = pos->getIsPlaying();

            if (const auto b = pos->getBpm())
                hostBpm = *b;

            if (const auto p = pos->getPpqPosition())
                hostPpq = *p;
        }
    }

    hostBpmNow.store (hostBpm);

    // "Speed" tempo sync: play pads faster or slower so the sample runs at the project's tempo (pitch follows)
    double ratio = 1.0;

    if (syncModeA.load() == 1 && hostBpm > 0.0)
        if (const double sb = sampleBpmA.load(); sb > 0.0)
            ratio = hostBpm / sb;

    sampler.setTempoRatio (ratio);

    const double tempo = hostBpm > 0.0 ? hostBpm : fallbackBpm.load();
    const int n = buffer.getNumSamples();
    bool run = false;
    double ppqStart = 0.0;

    if (hostPlaying)
    {
        run = true;
        ppqStart = hostPpq;
        internalPpq = 0.0;
    }
    else if (internalPlaying.load())
    {
        run = true;
        ppqStart = internalPpq;
        internalPpq += (double) n * tempo / (60.0 * sampleRateHz);
    }
    else
    {
        internalPpq = 0.0;
    }

    if (run)
    {
        sequencer.process (sampler, ppqStart, tempo, n, sampleRateHz);
        wasRunning = true;
    }
    else if (wasRunning)
    {
        sequencer.releaseAll (sampler);
        sequencer.setStopped();
        sequencer.reset();
        wasRunning = false;
    }

    seqRunning.store (run);
    sampler.process (buffer, midi);
}

juce::AudioProcessorEditor* SoratoProcessor::createEditor()
{
    return new SoratoEditor (*this);
}

//==============================================================================  loading

uint64_t SoratoProcessor::nextGeneration() noexcept
{
    return ++generation;
}

void SoratoProcessor::submitDemoOrFile (int kind, const juce::File& file, bool useRestore, std::vector<double> restoreChops, bool hasRegion, double rs, double re)
{
    AnalysisWorker::Job job;
    job.kind = kind == 0 ? AnalysisWorker::Job::Kind::file
             : kind == 1 ? AnalysisWorker::Job::Kind::demoLoop
                         : AnalysisWorker::Job::Kind::demoSong;
    job.file = file;
    job.settings = lastSettings;
    job.useRestore = useRestore;
    job.restoreChops = std::move (restoreChops);
    job.hasRegion = hasRegion;
    job.regionStart = rs;
    job.regionEnd = re;
    job.generation = nextGeneration();

    stopPreview();
    busy = true;
    lastError = {};
    worker->submit (std::move (job));
    sendChangeMessage();
}

void SoratoProcessor::loadFile (const juce::File& file)      { submitDemoOrFile (0, file, false, {}, false, 0.0, 0.0); }
void SoratoProcessor::loadDemoLoop()                         { submitDemoOrFile (1, {}, false, {}, false, 0.0, 0.0); }
void SoratoProcessor::loadDemoSong()                         { submitDemoOrFile (2, {}, false, {}, false, 0.0, 0.0); }

void SoratoProcessor::pickRegion (double startSeconds, double endSeconds)
{
    if (source == nullptr || endSeconds - startSeconds < 0.3)
        return;

    stopPreview();

    AnalysisWorker::Job job;
    job.kind = AnalysisWorker::Job::Kind::region;
    job.existing = source;
    job.settings = lastSettings;
    job.regionStart = juce::jlimit (0.0, source->durationSeconds(), startSeconds);
    job.regionEnd = juce::jlimit (0.0, source->durationSeconds(), endSeconds);
    job.generation = nextGeneration();

    busy = true;
    lastError = {};
    worker->submit (std::move (job));
    sendChangeMessage();
}

void SoratoProcessor::backToSong()
{
    if (source == nullptr)
        return;

    stopPreview();
    nextGeneration();   // drop any job still in flight

    digMode = true;
    busy = false;
    sample = source;
    peaks = sourcePeaks;
    chopStarts.clear();
    bpm = sourceBpm;
    sampler.setSample (sample);
    assignPads();
    sendChangeMessage();
}

void SoratoProcessor::previewRegion (double startSeconds, double endSeconds)
{
    if (sample == nullptr)
        return;

    const double sr = sample->sampleRate;
    const int64_t total = sample->numSamples();
    auto& p = sampler.pads[numPads];

    p.start.store (juce::jlimit<int64_t> (0, total, (int64_t) std::llround (startSeconds * sr)));
    p.end.store (juce::jlimit<int64_t> (0, total, (int64_t) std::llround (endSeconds * sr)));
    p.mode.store ((int) PadMode::loop);
    p.gain.store (1.0f);
    p.pitch.store (0.0f);
    p.assigned.store (true);

    sampler.postTrigger (numPads, true, 1.0f);
}

void SoratoProcessor::stopPreview()
{
    sampler.postTrigger (numPads, false, 0.0f);
}

void SoratoProcessor::rechop (int maxChops, float sensitivity)
{
    if (sample == nullptr || digMode)
        return;

    pushUndo ("rechop");

    lastSettings.maxChops = juce::jlimit (1, numPads, maxChops);
    lastSettings.sensitivity = juce::jlimit (0.0f, 1.0f, sensitivity);

    AnalysisWorker::Job job;
    job.kind = AnalysisWorker::Job::Kind::rechop;
    job.existing = sample;
    job.settings = lastSettings;
    job.generation = nextGeneration();

    busy = true;
    worker->submit (std::move (job));
    sendChangeMessage();
}

void SoratoProcessor::applyResult (JobResult&& r)
{
    if (r.isStretch)
    {
        stretching = false;

        if (r.generation == stretchGeneration && r.data != nullptr && r.stretchBase == sample && syncMode == 2 && ! digMode)
        {
            synced = r.data;
            syncScale = r.stretchFactor;
            syncedForBpm = r.stretchTargetBpm;
            syncedBaseBpm = r.stretchBaseBpm;
            sampler.setSample (synced);
            assignPads();
            sendChangeMessage();
        }

        return;
    }

    if (r.generation != generation)
        return;   // an even newer request is on its way

    busy = false;

    if (r.error.isNotEmpty() || r.data == nullptr)
    {
        lastError = r.error.isNotEmpty() ? r.error : juce::String ("Something went wrong while loading the sound.");
        sendChangeMessage();
        return;
    }

    lastError = {};
    missingFile = false;
    missingPath = {};

    if (! r.keepSource)
    {
        source = r.source;
        sourcePeaks = std::move (r.sourcePeaks);
        candidates = std::move (r.candidates);
        sourceBpm = r.sourceBpm;
    }

    if (sample != r.data)
    {
        undoStack.clear();   // snapshots only make sense for the sound they were taken on
        redoStack.clear();
    }

    const bool newSound = sample != r.data;

    sample = r.data;
    digMode = r.digMode;
    regionStart = r.regionStart;
    regionEnd = r.regionEnd;

    if (newSound)
    {
        synced = nullptr;   // a stretched copy belongs to the old sound
        syncScale = 1.0;
        stretching = false;
        sampleBpmOverride = pendingOverride >= 0.0 ? pendingOverride : 0.0;   // a tempo correction belongs to one sound
        pendingOverride = -1.0;
    }

    sampler.setSample (sample);

    peaks = std::move (r.analysis.peaks);
    chopStarts = std::move (r.analysis.chops);
    bpm = r.analysis.bpm;
    bpmConfidence = r.analysis.bpmConfidence;
    fallbackBpm.store (bpm > 0.0 ? bpm : (sourceBpm > 0.0 ? sourceBpm : 120.0));

    assignPads();
    refreshSyncAtomics();
    updateSync();
    sendChangeMessage();
}

void SoratoProcessor::assignPads()
{
    // the pads index the sound that is actually playing: the stretched copy when tempo sync made one
    const auto playing = playingSample();
    const double scale = synced != nullptr ? syncScale : 1.0;
    const int64_t total = playing != nullptr ? playing->numSamples() : 0;
    const double sr = playing != nullptr ? playing->sampleRate : 44100.0;
    const int count = (int) chopStarts.size();

    for (int i = 0; i < numPads; ++i)
    {
        auto& p = sampler.pads[i];

        if (playing != nullptr && i < count)
        {
            const auto s = (int64_t) std::llround (chopStarts[(size_t) i] * scale * sr);
            const auto e = i + 1 < count ? (int64_t) std::llround (chopStarts[(size_t) i + 1] * scale * sr) : total;

            p.start.store (juce::jlimit<int64_t> (0, total, s));
            p.end.store (juce::jlimit<int64_t> (0, total, e));
            p.assigned.store (true);
        }
        else
        {
            p.assigned.store (false);
        }
    }
}

void SoratoProcessor::setChopStarts (std::vector<double> starts)
{
    if (sample == nullptr || digMode)
        return;

    pushUndo ("chops");

    const double duration = sample->durationSeconds();

    for (auto& s : starts)
        s = juce::jlimit (0.0, duration, s);

    starts.push_back (0.0);
    std::sort (starts.begin(), starts.end());

    // drop points closer than 20 ms to the previous one
    std::vector<double> cleaned;

    for (double s : starts)
        if (cleaned.empty() || s - cleaned.back() >= 0.02)
            cleaned.push_back (s);

    if ((int) cleaned.size() > numPads)
        cleaned.resize ((size_t) numPads);

    chopStarts = std::move (cleaned);
    assignPads();
    sendChangeMessage();
}

void SoratoProcessor::setPad (int index, const juce::var& settings)
{
    if (index < 0 || index >= numPads)
        return;

    pushUndo ("pad" + juce::String (index));

    auto& p = sampler.pads[index];

    if (settings.hasProperty ("mode"))
        p.mode.store (juce::jlimit (0, 2, (int) settings["mode"]));

    if (settings.hasProperty ("pitch"))
        p.pitch.store (juce::jlimit (-24.0f, 24.0f, (float) (double) settings["pitch"]));

    if (settings.hasProperty ("gain"))
        p.gain.store (juce::jlimit (0.0f, 1.5f, (float) (double) settings["gain"]));

    if (settings.hasProperty ("filter"))
        p.filter.store (juce::jlimit (-1.0f, 1.0f, (float) (double) settings["filter"]));

    if (settings.hasProperty ("attack"))
        p.attackMs.store (juce::jlimit (0.5f, 2000.0f, (float) (double) settings["attack"]));

    if (settings.hasProperty ("release"))
        p.releaseMs.store (juce::jlimit (1.0f, 4000.0f, (float) (double) settings["release"]));

    if (settings.hasProperty ("reverse"))
        p.reverse.store ((bool) settings["reverse"]);

    if (settings.hasProperty ("favorite"))
        p.favorite.store ((bool) settings["favorite"]);

    if (settings.hasProperty ("timePct"))
        p.timePct.store (juce::jlimit (50.0f, 200.0f, (float) (double) settings["timePct"]));

    if (settings.hasProperty ("keyShift"))
        p.keyShift.store (juce::jlimit (-12, 12, (int) settings["keyShift"]));
}

//==============================================================================  loop pattern, export, undo

void SoratoProcessor::setSequence (const juce::var& seq)
{
    pushUndo ("seq");

    if (seq.hasProperty ("steps"))
        sequencer.setSteps (juce::jlimit (1, Sequencer::maxSteps, (int) seq["steps"]));

    if (seq.hasProperty ("swing"))
        sequencer.setSwing ((float) (double) seq["swing"]);

    if (const auto* rows = seq["pattern"].getArray())
    {
        for (int pad = 0; pad < numPads; ++pad)
        {
            uint64_t bits = 0;

            if (pad < rows->size())
                if (const auto* steps = (*rows)[pad].getArray())
                    for (int s = 0; s < steps->size() && s < Sequencer::maxSteps; ++s)
                        if ((int) (*steps)[s] != 0)
                            bits |= (1ull << s);

            sequencer.setRow (pad, bits);
        }
    }
}

void SoratoProcessor::setSeqPlaying (bool shouldPlay)
{
    internalPlaying.store (shouldPlay);
    sendChangeMessage();
}

juce::var SoratoProcessor::exportNow (const juce::var& options)
{
    auto* result = new juce::DynamicObject();
    juce::var out (result);

    if (sample == nullptr || digMode)
    {
        result->setProperty ("ok", false);
        result->setProperty ("error", "Choose a part of the song first, then export.");
        return out;
    }

    ExportOptions o;
    o.chops = ! options.hasProperty ("chops") || (bool) options["chops"];
    o.loopMidi = ! options.hasProperty ("loopMidi") || (bool) options["loopMidi"];
    o.loopAudio = ! options.hasProperty ("loopAudio") || (bool) options["loopAudio"];
    const double host = hostBpmNow.load();
    o.bpm = (syncMode != 0 && host > 0.0) ? host : (bpm > 0.0 ? bpm : fallbackBpm.load());

    const auto baseName = juce::File::createLegalFileName (sample->name.upToLastOccurrenceOf (".", false, false));
    const auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                            .getChildFile ("Sorato").getChildFile (baseName.isEmpty() ? juce::String ("Sorato export") : baseName);

    // export what you hear: the stretched copy when tempo sync made one (the pads index that sound)
    const auto r = exportProject (playingSample(), sampler, sequencer, o, folder);

    result->setProperty ("ok", r.error.isEmpty());
    result->setProperty ("folder", r.folder.getFullPathName());
    result->setProperty ("error", r.error);

    juce::Array<juce::var> files;

    for (const auto& f : r.files)
        files.add (juce::File (f).getFileName());

    result->setProperty ("files", files);
    return out;
}

SoratoProcessor::Snapshot SoratoProcessor::takeSnapshot() const
{
    Snapshot s;
    s.chops = chopStarts;

    for (int i = 0; i < numPads; ++i)
    {
        s.mode[i] = sampler.pads[i].mode.load();
        s.pitch[i] = sampler.pads[i].pitch.load();
        s.gain[i] = sampler.pads[i].gain.load();
        s.filter[i] = sampler.pads[i].filter.load();
        s.attack[i] = sampler.pads[i].attackMs.load();
        s.release[i] = sampler.pads[i].releaseMs.load();
        s.reverse[i] = sampler.pads[i].reverse.load();
        s.favorite[i] = sampler.pads[i].favorite.load();
        s.timePct[i] = sampler.pads[i].timePct.load();
        s.keyShift[i] = sampler.pads[i].keyShift.load();
        s.rows[i] = sequencer.getRow (i);
    }

    s.globalKey = sampler.getGlobalKey();
    s.steps = sequencer.getSteps();
    s.swing = sequencer.getSwing();
    return s;
}

void SoratoProcessor::applySnapshot (const Snapshot& s)
{
    chopStarts = s.chops;

    for (int i = 0; i < numPads; ++i)
    {
        sampler.pads[i].mode.store (s.mode[i]);
        sampler.pads[i].pitch.store (s.pitch[i]);
        sampler.pads[i].gain.store (s.gain[i]);
        sampler.pads[i].filter.store (s.filter[i]);
        sampler.pads[i].attackMs.store (s.attack[i]);
        sampler.pads[i].releaseMs.store (s.release[i]);
        sampler.pads[i].reverse.store (s.reverse[i]);
        sampler.pads[i].favorite.store (s.favorite[i]);
        sampler.pads[i].timePct.store (s.timePct[i] > 0.0f ? s.timePct[i] : 100.0f);
        sampler.pads[i].keyShift.store (s.keyShift[i]);
        sequencer.setRow (i, s.rows[i]);
    }

    sampler.setGlobalKey (s.globalKey);
    sequencer.setSteps (s.steps);
    sequencer.setSwing (s.swing);
    assignPads();
}

void SoratoProcessor::pushUndo (const juce::String& kind)
{
    const auto now = juce::Time::getMillisecondCounter();

    // dragging a slider makes many tiny edits: they count as one step
    if (kind == lastUndoKind && (juce::int32) (now - lastUndoTime) < 600)
    {
        lastUndoTime = now;
        return;
    }

    lastUndoKind = kind;
    lastUndoTime = now;
    undoStack.push_back (takeSnapshot());
    redoStack.clear();

    if (undoStack.size() > 100)
        undoStack.erase (undoStack.begin());
}

void SoratoProcessor::undo()
{
    if (undoStack.empty())
        return;

    redoStack.push_back (takeSnapshot());
    applySnapshot (undoStack.back());
    undoStack.pop_back();
    lastUndoKind = {};
    sendChangeMessage();
}

void SoratoProcessor::redo()
{
    if (redoStack.empty())
        return;

    undoStack.push_back (takeSnapshot());
    applySnapshot (redoStack.back());
    redoStack.pop_back();
    lastUndoKind = {};
    sendChangeMessage();
}

//==============================================================================  tempo sync

double SoratoProcessor::effectiveSampleBpm() const
{
    return sampleBpmOverride > 0.0 ? sampleBpmOverride : bpm;
}

void SoratoProcessor::refreshSyncAtomics()
{
    syncModeA.store (syncMode);
    sampleBpmA.store (effectiveSampleBpm());
}

void SoratoProcessor::clearSynced()
{
    if (synced == nullptr)
        return;

    synced = nullptr;
    syncScale = 1.0;
    syncedForBpm = 0.0;
    sampler.setSample (sample);
    assignPads();
    sendChangeMessage();
}

void SoratoProcessor::updateRenders()
{
    for (int pad = 0; pad < numPads; ++pad)
    {
        if ((renderPending.load() & (1u << pad)) != 0)
            continue;

        int64_t start = 0, end = 0;
        double speed = 100.0, semis = 0.0;

        if (! sampler.needsRender (pad, start, end, speed, semis))
            continue;

        auto from = sampler.getOwner();
        renderPending.fetch_or (1u << pad);

        renderPool.addJob ([weak = juce::WeakReference<SoratoProcessor> (this), pad, from, start, end, speed, semis]
        {
            auto result = renderSlice (*from, start, end, speed, semis);

            juce::MessageManager::callAsync ([weak, pad, from, result]
            {
                if (auto* self = weak.get())
                    self->finishRender (pad, from, result);
            });
        });
    }
}

void SoratoProcessor::finishRender (int pad, SampleData::Ptr from, SampleData::Ptr result)
{
    renderPending.fetch_and (~(1u << pad));

    if (result != nullptr && sampler.getOwner() == from)
        sampler.setRendered (pad, result);
}

void SoratoProcessor::setKeyShift (int semitones)
{
    pushUndo ("key");
    sampler.setGlobalKey (semitones);
    sendChangeMessage();
}

void SoratoProcessor::setMono (bool m)
{
    sampler.setMono (m);
    sendChangeMessage();
}

void SoratoProcessor::setSyncMode (int mode)
{
    syncMode = juce::jlimit (0, 2, mode);

    if (syncMode != 2)
        clearSynced();

    refreshSyncAtomics();
    updateSync();
    sendChangeMessage();
}

void SoratoProcessor::setSampleBpm (double bpmValue)
{
    sampleBpmOverride = bpmValue > 0.0 ? juce::jlimit (40.0, 260.0, bpmValue) : 0.0;
    clearSynced();   // the stretched copy was made for the old tempo
    refreshSyncAtomics();
    updateSync();
    sendChangeMessage();
}

/** "Keep pitch": when the host's tempo differs from the sample's, make a time-stretched copy in the background. */
void SoratoProcessor::updateSync()
{
    if (syncMode != 2 || sample == nullptr || digMode || stretching)
        return;

    const double host = hostBpmNow.load();
    const double base = effectiveSampleBpm();

    if (host <= 0.0 || base <= 0.0)
        return;

    const double factor = juce::jlimit (minStretchFactor, maxStretchFactor, base / host);

    if (std::abs (factor - 1.0) < 0.002)
    {
        clearSynced();   // already at the project's tempo
        return;
    }

    if (synced != nullptr && std::abs (syncedForBpm - host) < 0.05 && std::abs (syncedBaseBpm - base) < 0.01)
        return;   // up to date

    stretching = true;

    AnalysisWorker::Job job;
    job.kind = AnalysisWorker::Job::Kind::stretch;
    job.existing = sample;
    job.stretchFactor = factor;
    job.stretchTargetBpm = host;
    job.stretchBaseBpm = base;
    job.generation = ++stretchGeneration;
    worker->submit (std::move (job));
    sendChangeMessage();
}

void SoratoProcessor::triggerPad (int index, bool down, float velocity)
{
    if (index < 0 || index >= numPads)
        return;

    sampler.postTrigger (index, down, velocity);
}

//==============================================================================  state for the UI

juce::var SoratoProcessor::buildStateVar() const
{
    auto* o = new juce::DynamicObject();
    juce::var state (o);

    o->setProperty ("version", juce::String (SORATO_VERSION_STRING));
    o->setProperty ("loaded", sample != nullptr);
    o->setProperty ("mode", digMode ? "dig" : "chop");
    o->setProperty ("busy", busy);
    o->setProperty ("error", lastError);
    o->setProperty ("missingFile", missingFile);
    o->setProperty ("missingPath", missingPath);
    o->setProperty ("hasSource", source != nullptr);

    if (source != nullptr)
    {
        o->setProperty ("sourceName", source->name);
        o->setProperty ("sourceDuration", source->durationSeconds());
        o->setProperty ("regionStart", regionStart);
        o->setProperty ("regionEnd", regionEnd);
    }

    if (sample != nullptr)
    {
        o->setProperty ("name", sample->name);
        o->setProperty ("isDemo", sample->isDemo);
        o->setProperty ("duration", sample->durationSeconds());
        o->setProperty ("bpm", std::round (bpm * 10.0) / 10.0);
        o->setProperty ("bpmConfidence", std::round (bpmConfidence * 100.0) / 100.0);

        juce::Array<juce::var> pk;
        pk.ensureStorageAllocated ((int) peaks.size());

        for (float v : peaks)
            pk.add (std::round ((double) v * 100.0) / 100.0);

        o->setProperty ("peaks", pk);
    }

    juce::Array<juce::var> cands;

    for (const auto& c : candidates)
    {
        auto* co = new juce::DynamicObject();
        co->setProperty ("start", std::round (c.start * 1000.0) / 1000.0);
        co->setProperty ("end", std::round (c.end * 1000.0) / 1000.0);
        co->setProperty ("score", std::round ((double) c.score * 100.0) / 100.0);
        co->setProperty ("bars", c.bars);

        juce::Array<juce::var> tags;

        for (const auto& t : c.tags)
            tags.add (t);

        co->setProperty ("tags", tags);
        cands.add (juce::var (co));
    }

    o->setProperty ("candidates", cands);

    juce::Array<juce::var> chops;

    for (double c : chopStarts)
        chops.add (std::round (c * 10000.0) / 10000.0);

    o->setProperty ("chops", chops);

    juce::Array<juce::var> padArray;
    const double sr = sample != nullptr ? sample->sampleRate : 44100.0;
    const double padScale = synced != nullptr ? syncScale : 1.0;   // pads index the stretched copy; the UI talks in the original timeline

    for (int i = 0; i < numPads; ++i)
    {
        const auto& p = sampler.pads[i];
        auto* po = new juce::DynamicObject();
        po->setProperty ("index", i);
        po->setProperty ("assigned", p.assigned.load());
        po->setProperty ("start", (double) p.start.load() / (sr * padScale));
        po->setProperty ("end", (double) p.end.load() / (sr * padScale));
        po->setProperty ("mode", p.mode.load());
        po->setProperty ("pitch", (double) p.pitch.load());
        po->setProperty ("gain", (double) p.gain.load());
        po->setProperty ("filter", (double) p.filter.load());
        po->setProperty ("attack", (double) p.attackMs.load());
        po->setProperty ("release", (double) p.releaseMs.load());
        po->setProperty ("reverse", p.reverse.load());
        po->setProperty ("favorite", p.favorite.load());
        po->setProperty ("timePct", (double) p.timePct.load());
        po->setProperty ("keyShift", p.keyShift.load());
        padArray.add (juce::var (po));
    }

    o->setProperty ("pads", padArray);

    // the loop pattern
    auto* so = new juce::DynamicObject();
    const int steps = sequencer.getSteps();
    juce::Array<juce::var> rowsOut;

    for (int pad = 0; pad < numPads; ++pad)
    {
        juce::Array<juce::var> row;
        const auto bits = sequencer.getRow (pad);

        for (int s = 0; s < steps; ++s)
            row.add ((int) ((bits >> s) & 1ull));

        rowsOut.add (row);
    }

    so->setProperty ("steps", steps);
    so->setProperty ("swing", std::round ((double) sequencer.getSwing() * 100.0) / 100.0);
    so->setProperty ("pattern", rowsOut);
    so->setProperty ("playing", internalPlaying.load());
    o->setProperty ("seq", juce::var (so));
    o->setProperty ("tempo", std::round (fallbackBpm.load() * 10.0) / 10.0);

    auto* sy = new juce::DynamicObject();
    sy->setProperty ("mode", syncMode);
    sy->setProperty ("sampleBpm", std::round (effectiveSampleBpm() * 10.0) / 10.0);
    sy->setProperty ("detectedBpm", std::round (bpm * 10.0) / 10.0);
    sy->setProperty ("overridden", sampleBpmOverride > 0.0);
    sy->setProperty ("hostBpm", std::round (hostBpmNow.load() * 10.0) / 10.0);
    sy->setProperty ("stretching", stretching);
    sy->setProperty ("stretched", synced != nullptr);
    o->setProperty ("sync", juce::var (sy));
    if (sample != nullptr && keyOf != sample.get())
    {
        keyCache = detectKey (*sample);
        keyOf = sample.get();
    }

    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        auto* ko = new juce::DynamicObject();
        ko->setProperty ("name", keyCache.tonic >= 0 ? juce::String (names[keyCache.tonic]) + (keyCache.minor ? " minor" : " major") : juce::String());
        ko->setProperty ("tonic", keyCache.tonic);
        ko->setProperty ("minor", keyCache.minor);
        ko->setProperty ("confidence", (double) keyCache.confidence);
        ko->setProperty ("shift", sampler.getGlobalKey());
        o->setProperty ("key", juce::var (ko));
    }

    o->setProperty ("mono", sampler.isMono());
    o->setProperty ("canUndo", ! undoStack.empty());
    o->setProperty ("canRedo", ! redoStack.empty());
    return state;
}

//==============================================================================  saving and restoring

void SoratoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree tree ("SoratoState");
    tree.setProperty ("version", 2, nullptr);

    // When a part of a song is chopped, the song is what must be reloaded; the part is stored as a time range.
    const SampleData* base = source != nullptr ? source.get() : sample.get();

    if (base != nullptr)
    {
        tree.setProperty ("samplePath", base->path, nullptr);
        tree.setProperty ("demo", base->demoKind, nullptr);
    }
    else if (missingPath.isNotEmpty())
    {
        tree.setProperty ("samplePath", missingPath, nullptr);
    }

    if (source != nullptr && ! digMode)
    {
        tree.setProperty ("regionStart", regionStart, nullptr);
        tree.setProperty ("regionEnd", regionEnd, nullptr);
    }

    juce::StringArray chopStrings;

    for (double c : chopStarts)
        chopStrings.add (juce::String (c, 6));

    tree.setProperty ("chops", chopStrings.joinIntoString (","), nullptr);
    tree.setProperty ("maxChops", lastSettings.maxChops, nullptr);
    tree.setProperty ("sensitivity", (double) lastSettings.sensitivity, nullptr);

    juce::ValueTree padsTree ("Pads");

    for (int i = 0; i < numPads; ++i)
    {
        const auto& p = sampler.pads[i];
        juce::ValueTree pt ("Pad");
        pt.setProperty ("mode", p.mode.load(), nullptr);
        pt.setProperty ("pitch", (double) p.pitch.load(), nullptr);
        pt.setProperty ("gain", (double) p.gain.load(), nullptr);
        pt.setProperty ("filter", (double) p.filter.load(), nullptr);
        pt.setProperty ("attack", (double) p.attackMs.load(), nullptr);
        pt.setProperty ("release", (double) p.releaseMs.load(), nullptr);
        pt.setProperty ("reverse", p.reverse.load(), nullptr);
        pt.setProperty ("favorite", p.favorite.load(), nullptr);
        pt.setProperty ("timePct", (double) p.timePct.load(), nullptr);
        pt.setProperty ("keyShift", p.keyShift.load(), nullptr);
        padsTree.appendChild (pt, nullptr);
    }

    tree.appendChild (padsTree, nullptr);

    // loop pattern: one hex number per pad (bit n = step n)
    juce::StringArray rowStrings;

    for (int pad = 0; pad < numPads; ++pad)
        rowStrings.add (juce::String::toHexString ((juce::int64) sequencer.getRow (pad)));

    tree.setProperty ("seqRows", rowStrings.joinIntoString (","), nullptr);
    tree.setProperty ("seqSteps", sequencer.getSteps(), nullptr);
    tree.setProperty ("syncMode", syncMode, nullptr);
    tree.setProperty ("mono", sampler.isMono(), nullptr);
    tree.setProperty ("globalKey", sampler.getGlobalKey(), nullptr);
    tree.setProperty ("sampleBpmOverride", sampleBpmOverride, nullptr);
    tree.setProperty ("seqSwing", (double) sequencer.getSwing(), nullptr);

    tree.appendChild (apvts.copyState(), nullptr);

    juce::MemoryOutputStream stream (destData, false);
    tree.writeToStream (stream);
}

void SoratoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto tree = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);

    if (! tree.isValid() || ! tree.hasType ("SoratoState"))
        return;

    // Hosts may call this from any thread; the work itself belongs on the message thread.
    juce::MessageManager::callAsync ([weak = juce::WeakReference<SoratoProcessor> (this), tree]
    {
        if (auto* p = weak.get())
            p->restoreFromState (tree);
    });
}

void SoratoProcessor::applyPadSettingsFrom (const juce::ValueTree& padsTree)
{
    for (int i = 0; i < numPads && i < padsTree.getNumChildren(); ++i)
    {
        const auto pt = padsTree.getChild (i);
        auto& p = sampler.pads[i];
        p.mode.store (juce::jlimit (0, 2, (int) pt.getProperty ("mode", 0)));
        p.pitch.store ((float) (double) pt.getProperty ("pitch", 0.0));
        p.gain.store ((float) (double) pt.getProperty ("gain", 1.0));
        p.filter.store ((float) (double) pt.getProperty ("filter", 0.0));
        p.attackMs.store ((float) (double) pt.getProperty ("attack", 2.0));
        p.releaseMs.store ((float) (double) pt.getProperty ("release", 8.0));
        p.reverse.store ((bool) pt.getProperty ("reverse", false));
        p.favorite.store ((bool) pt.getProperty ("favorite", false));
        p.timePct.store ((float) (double) pt.getProperty ("timePct", 100.0));
        p.keyShift.store ((int) pt.getProperty ("keyShift", 0));
    }
}

void SoratoProcessor::restoreFromState (const juce::ValueTree& tree)
{
    if (auto params = tree.getChildWithName (apvts.state.getType()); params.isValid())
        apvts.replaceState (params);

    applyPadSettingsFrom (tree.getChildWithName ("Pads"));

    {
        const auto rows = juce::StringArray::fromTokens (tree["seqRows"].toString(), ",", "");

        for (int pad = 0; pad < numPads && pad < rows.size(); ++pad)
            sequencer.setRow (pad, (uint64_t) rows[pad].getHexValue64());

        if (tree.hasProperty ("seqSteps"))
            sequencer.setSteps ((int) tree["seqSteps"]);

        if (tree.hasProperty ("seqSwing"))
            sequencer.setSwing ((float) (double) tree["seqSwing"]);
    }

    syncMode = juce::jlimit (0, 2, (int) tree.getProperty ("syncMode", 0));
    sampler.setMono ((bool) tree.getProperty ("mono", false));
    sampler.setGlobalKey ((int) tree.getProperty ("globalKey", 0));
    pendingOverride = (double) tree.getProperty ("sampleBpmOverride", 0.0);
    refreshSyncAtomics();

    lastSettings.maxChops = juce::jlimit (1, numPads, (int) tree.getProperty ("maxChops", 8));
    lastSettings.sensitivity = juce::jlimit (0.0f, 1.0f, (float) (double) tree.getProperty ("sensitivity", 0.5));

    std::vector<double> restored;

    for (const auto& s : juce::StringArray::fromTokens (tree["chops"].toString(), ",", ""))
        if (s.isNotEmpty())
            restored.push_back (s.getDoubleValue());

    const juce::String demo = tree["demo"].toString();   // "", "loop", "song" ("1"/"true" from version 1 = loop)
    const juce::String path = tree["samplePath"].toString();
    const bool hasRegion = tree.hasProperty ("regionStart") && tree.hasProperty ("regionEnd");
    const double rs = (double) tree.getProperty ("regionStart", 0.0);
    const double re = (double) tree.getProperty ("regionEnd", 0.0);

    if (demo == "song")
    {
        submitDemoOrFile (2, {}, ! restored.empty() && hasRegion, restored, hasRegion, rs, re);
    }
    else if (demo.isNotEmpty() && demo != "0" && demo != "false")
    {
        submitDemoOrFile (1, {}, ! restored.empty(), restored, false, 0.0, 0.0);
    }
    else if (path.isNotEmpty())
    {
        const juce::File file (path);

        if (file.existsAsFile())
        {
            // chops only apply when the sound being chopped is the short file itself or the saved part of a song
            submitDemoOrFile (0, file, ! restored.empty(), restored, hasRegion, rs, re);
        }
        else
        {
            // The project is safe; the original file just moved. The UI offers to find it.
            missingFile = true;
            missingPath = path;
            chopStarts = restored;
            sendChangeMessage();
        }
    }
}

} // namespace sorato

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new sorato::SoratoProcessor();
}
