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
        enum class Kind { file, demoLoop, demoSong, rechop, region };

        Kind kind = Kind::demoLoop;
        juce::File file;
        SampleData::Ptr existing;        // rechop: the working sound; region: the whole song
        AnalysisSettings settings;
        bool useRestore = false;         // keep these chops instead of detecting new ones
        std::vector<double> restoreChops;
        bool hasRegion = false;          // after loading a long song, go straight to this part of it
        double regionStart = 0.0, regionEnd = 0.0;
        uint64_t generation = 0;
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
            pending = std::move (job);
            hasPending = true;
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
    Job pending;
    bool hasPending = false;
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
    startTimer (1000);
}

SoratoProcessor::~SoratoProcessor()
{
    stopTimer();
    worker.reset();   // joins the thread before anything else goes away
}

void SoratoProcessor::timerCallback()
{
    sampler.collectGarbage();
}

//==============================================================================  audio

void SoratoProcessor::prepareToPlay (double sampleRate, int)
{
    sampler.prepare (sampleRate);
}

bool SoratoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SoratoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    sampler.setMasterGain (juce::Decibels::decibelsToGain (gainParam->load()));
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

    sample = r.data;
    digMode = r.digMode;
    regionStart = r.regionStart;
    regionEnd = r.regionEnd;
    sampler.setSample (sample);

    peaks = std::move (r.analysis.peaks);
    chopStarts = std::move (r.analysis.chops);
    bpm = r.analysis.bpm;
    bpmConfidence = r.analysis.bpmConfidence;

    assignPads();
    sendChangeMessage();
}

void SoratoProcessor::assignPads()
{
    const int64_t total = sample != nullptr ? sample->numSamples() : 0;
    const double sr = sample != nullptr ? sample->sampleRate : 44100.0;
    const int count = (int) chopStarts.size();

    for (int i = 0; i < numPads; ++i)
    {
        auto& p = sampler.pads[i];

        if (sample != nullptr && i < count)
        {
            const auto s = (int64_t) std::llround (chopStarts[(size_t) i] * sr);
            const auto e = i + 1 < count ? (int64_t) std::llround (chopStarts[(size_t) i + 1] * sr) : total;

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

    auto& p = sampler.pads[index];

    if (settings.hasProperty ("mode"))
        p.mode.store (juce::jlimit (0, 2, (int) settings["mode"]));

    if (settings.hasProperty ("pitch"))
        p.pitch.store (juce::jlimit (-24.0f, 24.0f, (float) (double) settings["pitch"]));

    if (settings.hasProperty ("gain"))
        p.gain.store (juce::jlimit (0.0f, 1.5f, (float) (double) settings["gain"]));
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

    for (int i = 0; i < numPads; ++i)
    {
        const auto& p = sampler.pads[i];
        auto* po = new juce::DynamicObject();
        po->setProperty ("index", i);
        po->setProperty ("assigned", p.assigned.load());
        po->setProperty ("start", (double) p.start.load() / sr);
        po->setProperty ("end", (double) p.end.load() / sr);
        po->setProperty ("mode", p.mode.load());
        po->setProperty ("pitch", (double) p.pitch.load());
        po->setProperty ("gain", (double) p.gain.load());
        padArray.add (juce::var (po));
    }

    o->setProperty ("pads", padArray);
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
        padsTree.appendChild (pt, nullptr);
    }

    tree.appendChild (padsTree, nullptr);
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
    }
}

void SoratoProcessor::restoreFromState (const juce::ValueTree& tree)
{
    if (auto params = tree.getChildWithName (apvts.state.getType()); params.isValid())
        apvts.replaceState (params);

    applyPadSettingsFrom (tree.getChildWithName ("Pads"));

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
