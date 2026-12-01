// Offline checks for the audio engine: no plugin host, no UI. Run: SoratoTests (exit code 0 = all good).

#include "Analysis.h"
#include "Exporter.h"
#include "SampleLoader.h"
#include "Sequencer.h"
#include "Stretcher.h"
#include "Sampler.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include <cmath>
#include <cstdio>

using namespace sorato;

static int failures = 0;

#define CHECK(cond, ...)                                              \
    do {                                                              \
        if (! (cond)) { ++failures; std::printf ("FAIL  %s  (", #cond); std::printf (__VA_ARGS__); std::printf (")\n"); } \
        else          { std::printf ("ok    %s\n", #cond); }          \
    } while (0)

static float peakOf (const juce::AudioBuffer<float>& b)
{
    return b.getMagnitude (0, b.getNumSamples());
}

static bool hasNaN (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i)))
                return true;

    return false;
}

int main (int argc, char** argv)
{
    if (argc > 1)   // diagnose one file:  SoratoTests path\to\song.mp3
    {
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (juce::String::fromUTF8 (argv[1]))));
            std::printf ("reader: %s\n", r != nullptr ? r->getFormatName().toRawUTF8() : "none");

            if (r != nullptr)
            {
                std::printf ("  channels %u  rate %.0f  length %lld samples (%.1f s)  bits %u\n", r->numChannels, r->sampleRate, (long long) r->lengthInSamples, (double) r->lengthInSamples / r->sampleRate, r->bitsPerSample);
                juce::AudioBuffer<float> b (2, 44100);

                for (juce::int64 pos : { (juce::int64) 0, (juce::int64) 44100, r->lengthInSamples / 2, r->lengthInSamples - 44100 })
                    std::printf ("  read 1 s at %lld: %s\n", (long long) pos, r->read (&b, 0, 44100, pos, true, true) ? "ok" : "FAILED");
            }
        }

        juce::String error;
        const auto song = loadSampleFile (juce::File (juce::String::fromUTF8 (argv[1])), error);
        std::printf ("load: %s\n", song != nullptr ? "ok" : error.toRawUTF8());

        if (song != nullptr)
        {
            std::printf ("duration %.1f s, %.0f Hz\n", song->durationSeconds(), song->sampleRate);
            double bpm = 0.0;
            const auto t0 = juce::Time::getMillisecondCounter();
            const auto cands = findCandidates (*song, 8, &bpm);
            std::printf ("analysis %.1f s, bpm %.1f, %d parts\n", (juce::Time::getMillisecondCounter() - t0) / 1000.0, bpm, (int) cands.size());

            for (const auto& c : cands)
                std::printf ("  %.2f - %.2f  score %.2f\n", c.start, c.end, c.score);
        }

        return song != nullptr ? 0 : 1;
    }

    // ---- demo loop and analysis -----------------------------------------------------------
    auto demo = makeDemoLoop();
    CHECK (demo != nullptr, "demo loop missing");
    CHECK (std::abs (demo->durationSeconds() - 5.217) < 0.01, "duration %.3f", demo->durationSeconds());

    AnalysisSettings settings;
    settings.maxChops = 8;
    const auto result = analyse (*demo, settings);

    std::printf ("chops (%d):", (int) result.chops.size());
    for (double c : result.chops) std::printf (" %.3f", c);
    std::printf ("\nbpm %.1f  confidence %.2f\n", result.bpm, result.bpmConfidence);

    CHECK (result.peaks.size() == (size_t) numPeakColumns * 2, "peaks %d", (int) result.peaks.size());
    CHECK (! result.chops.empty() && result.chops.front() == 0.0, "first chop must start at 0");
    CHECK (result.chops.size() >= 4 && result.chops.size() <= 8, "found %d chops", (int) result.chops.size());
    CHECK (std::is_sorted (result.chops.begin(), result.chops.end()), "chops not sorted");

    // 92 BPM, but tempo estimation may land on half or double time.
    const double b = result.bpm;
    CHECK ((std::abs (b - 92.0) < 6.0) || (std::abs (b - 46.0) < 4.0) || (std::abs (b - 184.0) < 8.0), "bpm %.1f", b);

    // fewer chops when asked for fewer
    settings.maxChops = 3;
    const auto few = findChops (*demo, settings);
    CHECK (few.size() <= 3, "asked for 3, got %d", (int) few.size());

    // ---- digging: best parts of a song -------------------------------------------------------------
    {
        auto song = makeDemoSong();
        CHECK (song != nullptr && song->durationSeconds() > songThresholdSeconds, "demo song should count as a long song");

        double songBpm = 0.0;
        const auto cands = findCandidates (*song, 8, &songBpm);
        const double bar = 4.0 * 60.0 / 92.0;

        std::printf ("song bpm %.2f, %d candidates:\n", songBpm, (int) cands.size());
        for (const auto& c : cands)
        {
            std::printf ("  %.2f - %.2f  (%d bars)  score %.2f  tags:", c.start, c.end, c.bars, c.score);
            for (const auto& t : c.tags) std::printf (" [%s]", t.toRawUTF8());
            std::printf ("\n");
        }

        CHECK (std::abs (songBpm - 92.0) < 3.0, "song bpm %.2f", songBpm);
        CHECK (cands.size() >= 2, "found %d candidates", (int) cands.size());

        // sections with a real beat: bars 4-11 (10.4-31.3 s) and bars 16-23 (41.7-62.6 s)
        auto inLoop = [&] (const Candidate& c)
        {
            const double mid = 0.5 * (c.start + c.end);
            return (mid > 4 * bar && mid < 12 * bar) || (mid > 16 * bar && mid < 24 * bar);
        };

        bool allWorthHearing = true, allInLoops = true, aligned = true, lengthOk = true, disjoint = true;

        for (size_t i = 0; i < cands.size(); ++i)
        {
            if (i < 2) allInLoops = allInLoops && inLoop (cands[i]);   // the two best parts must be real loops
            allWorthHearing = allWorthHearing && cands[i].score >= 0.25f;
            const double k = cands[i].start / (bar / 4.0);   // on the beat grid at least; which beat is "one" is a best guess
            aligned = aligned && std::abs (k - std::round (k)) * (bar / 4.0) < 0.15;
            lengthOk = lengthOk && cands[i].end - cands[i].start > 5.0 && cands[i].end - cands[i].start < 13.0;

            for (size_t j = i + 1; j < cands.size(); ++j)
                disjoint = disjoint && (cands[i].end <= cands[j].start + 1.0e-6 || cands[j].end <= cands[i].start + 1.0e-6);
        }

        CHECK (allInLoops, "one of the two best parts sits in the intro, the break or the outro");
        CHECK (allWorthHearing, "a weak part was suggested");
        CHECK (aligned, "suggested parts should start on a beat");
        CHECK (lengthOk, "suggested parts should be 5-13 s");
        CHECK (disjoint, "suggested parts overlap");
        CHECK (! cands.empty() && cands.front().score > 0.4f, "best score %.2f", cands.empty() ? 0.0f : cands.front().score);

        if (! cands.empty())
        {
            auto part = trimSample (*song, cands.front().start, cands.front().end);
            CHECK (part != nullptr && std::abs (part->durationSeconds() - (cands.front().end - cands.front().start)) < 0.01, "trim length");
            const auto chopped = analyse (*part, AnalysisSettings());
            CHECK (chopped.chops.size() >= 3, "a chosen part should chop into several pads, got %d", (int) chopped.chops.size());
        }
    }

    // ---- sampler: notes, pads, modes ----------------------------------------------------------
    Sampler sampler;
    sampler.prepare (48000.0);   // host rate differs from the sample's 44.1 kHz on purpose
    sampler.setSample (demo);

    const double sr = demo->sampleRate;
    for (int i = 0; i < (int) result.chops.size() && i < numPads; ++i)
    {
        sampler.pads[i].start.store ((int64_t) std::llround (result.chops[(size_t) i] * sr));
        sampler.pads[i].end.store (i + 1 < (int) result.chops.size() ? (int64_t) std::llround (result.chops[(size_t) i + 1] * sr) : demo->numSamples());
        sampler.pads[i].assigned.store (true);
    }

    juce::AudioBuffer<float> out (2, 256);
    juce::MidiBuffer midi;

    // silence before anything is played
    sampler.process (out, midi);
    CHECK (peakOf (out) == 0.0f, "should be silent");

    // MIDI note 36 = pad 1, at sample 100 of the block
    midi.addEvent (juce::MidiMessage::noteOn (1, firstPadNote, (juce::uint8) 110), 100);
    sampler.process (out, midi);
    float firstHalf = 0.0f;
    for (int i = 0; i < 100; ++i) firstHalf = std::max (firstHalf, std::abs (out.getSample (0, i)));
    CHECK (firstHalf == 0.0f, "note arrived at sample 100 but audio started earlier (%.4f)", firstHalf);
    CHECK (peakOf (out) > 0.0f, "no audio after note-on");

    float loudest = 0.0f;
    for (int block = 0; block < 40; ++block)
    {
        midi.clear();
        sampler.process (out, midi);
        loudest = std::max (loudest, peakOf (out));
        CHECK (! hasNaN (out), "NaN in block %d", block);
    }
    CHECK (loudest > 0.05f, "kick should be audible, peak %.3f", loudest);
    CHECK ((sampler.getPlayingMask() & 1u) != 0 || sampler.getPlayhead() < 0.0f, "meters consistent");

    // Hit mode ignores note-off; the chop plays to its end, then goes silent.
    for (int block = 0; block < 2000 && sampler.getPlayingMask() != 0; ++block)
    {
        midi.clear();
        sampler.process (out, midi);
    }
    CHECK (sampler.getPlayingMask() == 0, "voice never ended");

    // Hold mode stops on note-off (with a short fade).
    sampler.pads[1].mode.store ((int) PadMode::hold);
    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOn (1, firstPadNote + 1, (juce::uint8) 127), 0);
    sampler.process (out, midi);
    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOff (1, firstPadNote + 1), 0);
    for (int block = 0; block < 4; ++block) { sampler.process (out, midi); midi.clear(); }
    CHECK (sampler.getPlayingMask() == 0, "hold voice should stop after note-off");

    // Loop mode keeps sounding for far longer than the chop itself.
    sampler.pads[2].mode.store ((int) PadMode::loop);
    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOn (1, firstPadNote + 2, (juce::uint8) 127), 0);
    sampler.process (out, midi);
    midi.clear();
    for (int block = 0; block < 3000; ++block) sampler.process (out, midi);   // ~16 s
    CHECK ((sampler.getPlayingMask() & 4u) != 0, "loop voice should still be playing");
    sampler.postTrigger (2, false, 0.0f);
    for (int block = 0; block < 10; ++block) sampler.process (out, midi);
    CHECK (sampler.getPlayingMask() == 0, "loop voice should stop on release");

    // UI trigger path (lock-free queue)
    sampler.postTrigger (0, true, 1.0f);
    sampler.process (out, midi);
    CHECK (peakOf (out) > 0.0f, "UI trigger produced no audio");

    // the hidden preview slot loops a region and is not reachable from MIDI
    sampler.pads[numPads].start.store (0);
    sampler.pads[numPads].end.store (44100);
    sampler.pads[numPads].mode.store ((int) PadMode::loop);
    sampler.pads[numPads].assigned.store (true);
    sampler.postTrigger (numPads, true, 1.0f);
    for (int block = 0; block < 600; ++block) sampler.process (out, midi);
    CHECK ((sampler.getPlayingMask() & (1u << numPads)) != 0, "preview should keep looping");
    sampler.postTrigger (numPads, false, 0.0f);
    for (int block = 0; block < 10; ++block) sampler.process (out, midi);
    CHECK (sampler.getPlayingMask() == 0, "preview should stop");

    juce::MidiBuffer m3;
    m3.addEvent (juce::MidiMessage::noteOn (1, firstPadNote + numPads, (juce::uint8) 100), 0);   // note 52 must not hit the preview slot
    sampler.process (out, m3);
    CHECK (sampler.getPlayingMask() == 0, "note above the pads must be ignored");

    // unassigned pad and out-of-range notes are ignored
    juce::MidiBuffer m2;
    m2.addEvent (juce::MidiMessage::noteOn (1, firstPadNote + 15, (juce::uint8) 100), 0);
    m2.addEvent (juce::MidiMessage::noteOn (1, 20, (juce::uint8) 100), 0);
    m2.addEvent (juce::MidiMessage::noteOn (1, 100, (juce::uint8) 100), 0);
    Sampler s2;
    s2.prepare (44100.0);
    s2.setSample (demo);
    s2.process (out, m2);
    CHECK (peakOf (out) == 0.0f, "unassigned or out-of-range notes should be silent");

    // ---- step sequencer: exact timing against the host's position -----------------------------------
    {
        // A sound that is silent except for a short burst of constant level: its start shows exactly when a pad fired.
        SampleData::Ptr burst (new SampleData());
        burst->audio.setSize (2, 4000);
        burst->audio.clear();
        burst->sampleRate = 48000.0;

        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 2000; ++i)
                burst->audio.setSample (c, i, 1.0f);

        auto makeSampler = [&] (PadMode mode)
        {
            auto s = std::make_unique<Sampler>();
            s->prepare (48000.0);
            s->setSample (burst);
            s->pads[0].start.store (0);
            s->pads[0].end.store (2000);
            s->pads[0].mode.store ((int) mode);
            s->pads[0].assigned.store (true);
            return s;
        };

        // Runs the sequencer over `bars` bars at 120 BPM (a 16th = 6000 samples) with the given block size and returns
        // the sample positions where the pad started to sound.
        auto onsets = [&] (Sequencer& seq, Sampler& sampler, int blockSize, int totalSamples, double startPpq = 0.0)
        {
            std::vector<int> found;
            juce::AudioBuffer<float> out (2, blockSize);
            juce::MidiBuffer noMidi;
            bool sounding = false;
            double ppq = startPpq;

            for (int pos = 0; pos < totalSamples; pos += blockSize)
            {
                seq.process (sampler, ppq, 120.0, blockSize, 48000.0);
                sampler.process (out, noMidi);
                ppq = startPpq + (double) (pos + blockSize) / 24000.0;

                for (int i = 0; i < blockSize; ++i)
                {
                    const bool on = std::abs (out.getSample (0, i)) > 0.0f;

                    if (on && ! sounding && pos + i < totalSamples)
                        found.push_back (pos + i);

                    sounding = on;
                }
            }

            return found;
        };

        // four on the floor: steps 0, 4, 8, 12 of a 16-step bar = every 24000 samples
        {
            auto sampler = makeSampler (PadMode::hit);
            Sequencer seq;
            seq.setSteps (16);
            seq.setRow (0, (1ull << 0) | (1ull << 4) | (1ull << 8) | (1ull << 12));

            const auto a = onsets (seq, *sampler, 512, 96000 * 2);
            std::printf ("onsets (512-sample blocks):");
            for (int x : a) std::printf (" %d", x);
            std::printf ("\n");

            CHECK (a.size() == 8, "expected 8 hits in 2 bars, got %d", (int) a.size());
            bool exact = a.size() == 8;
            for (size_t i = 0; i < a.size() && exact; ++i) exact = std::abs (a[i] - (int) i * 24000) <= 1;
            CHECK (exact, "hits are not on the beat");

            // the block size must not change anything, and nothing may fire twice at a block edge
            auto sampler2 = makeSampler (PadMode::hit);
            Sequencer seq2;
            seq2.setSteps (16);
            seq2.setRow (0, (1ull << 0) | (1ull << 4) | (1ull << 8) | (1ull << 12));
            const auto b = onsets (seq2, *sampler2, 331, 96000 * 2);
            CHECK (b == a, "odd block sizes changed the timing (%d vs %d hits)", (int) b.size(), (int) a.size());
        }

        // swing delays the odd 16ths by up to half a step (3000 samples at full swing)
        {
            auto sampler = makeSampler (PadMode::hit);
            Sequencer seq;
            seq.setSteps (16);
            seq.setSwing (1.0f);
            seq.setRow (0, (1ull << 1) | (1ull << 3));
            const auto a = onsets (seq, *sampler, 256, 48000);
            CHECK (a.size() == 2 && std::abs (a[0] - 9000) <= 1 && std::abs (a[1] - 21000) <= 1, "swing onsets: %d hits", (int) a.size());
        }

        // a pattern shorter than the bar repeats: 4 steps = every 24000 samples
        {
            auto sampler = makeSampler (PadMode::hit);
            Sequencer seq;
            seq.setSteps (4);
            seq.setRow (0, 1ull << 0);
            const auto a = onsets (seq, *sampler, 512, 24000 * 5);
            CHECK (a.size() == 5, "short pattern should repeat, got %d hits", (int) a.size());
        }

        // Hold mode: the sound ends with its step instead of playing on
        {
            auto sampler = makeSampler (PadMode::hold);
            sampler->pads[0].end.store (4000);

            Sequencer seq;
            seq.setSteps (16);
            seq.setRow (0, 1ull << 0);

            juce::AudioBuffer<float> out (2, 512);
            juce::MidiBuffer noMidi;
            bool endedEarly = false;
            double ppq = 0.0;

            // fill the whole sound with level so only the release can end it
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 4000; ++i)
                    burst->audio.setSample (c, i, 1.0f);

            for (int pos = 0; pos < 24000; pos += 512)
            {
                seq.process (*sampler, ppq, 120.0, 512, 48000.0);
                sampler->process (out, noMidi);
                ppq += 512.0 / 24000.0;

                if (pos > 8000 && sampler->getPlayingMask() == 0)
                    endedEarly = true;   // a 4000-sample sound released after one 16th (6000 samples)
            }

            CHECK (endedEarly, "hold pad should stop at the end of its step");
        }

        // the host loops or jumps: no crash, and the new position plays from its own step
        {
            auto sampler = makeSampler (PadMode::hit);
            Sequencer seq;
            seq.setSteps (16);
            seq.setRow (0, 1ull << 0);
            juce::AudioBuffer<float> out (2, 512);
            juce::MidiBuffer noMidi;
            seq.process (*sampler, 0.0, 120.0, 512, 48000.0);
            sampler->process (out, noMidi);
            seq.process (*sampler, 100.0, 120.0, 512, 48000.0);   // jump to bar 26 (step 0 of the pattern)
            sampler->process (out, noMidi);
            CHECK (std::abs (out.getSample (0, 0)) > 0.0f || sampler->getPlayingMask() != 0, "jump to a step should still play it");
            CHECK (seq.getCurrentStep() == 0, "current step %d", seq.getCurrentStep());
        }
    }

    // ---- tempo sync: time-stretch keeps the beats where they should be and the pitch where it was -----------
    {
        // 4 s of clicks at 4 per second: a noise burst every 12000 samples at 48 kHz
        SampleData::Ptr clicks (new SampleData());
        clicks->audio.setSize (2, 48000 * 4);
        clicks->audio.clear();
        clicks->sampleRate = 48000.0;
        juce::Random rng (7);

        for (int k = 0; k < 16; ++k)
            for (int i = 0; i < 300; ++i)
                for (int c = 0; c < 2; ++c)
                    clicks->audio.setSample (c, k * 12000 + i, (rng.nextFloat() * 2.0f - 1.0f) * 0.9f);

        auto clickOnsets = [] (const SampleData& s)
        {
            std::vector<int> found;
            int quiet = 100000;

            for (int i = 0; i < s.audio.getNumSamples(); ++i)
            {
                if (std::abs (s.audio.getSample (0, i)) > 0.15f)
                {
                    if (quiet > 2500)
                        found.push_back (i);

                    quiet = 0;
                }
                else
                {
                    ++quiet;
                }
            }

            return found;
        };

        for (double factor : { 0.6, 1.0, 1.4 })
        {
            const auto out = stretchSample (*clicks, factor);
            CHECK (out != nullptr, "stretch returned nothing for %.2f", factor);

            if (out == nullptr)
                continue;

            const auto on = clickOnsets (*out);
            std::printf ("stretch x%.2f: length %d (expected %d), %d clicks, first at %d\n", factor, (int) out->numSamples(), (int) std::llround (192000 * factor), (int) on.size(), on.empty() ? -1 : on[0]);
            CHECK (std::abs ((double) out->numSamples() - 192000.0 * factor) < 2.0, "length");
            CHECK (on.size() >= 14, "clicks survive the stretch: %d", (int) on.size());

            // every click lands where the stretched timeline says (within 15 ms)
            bool aligned = on.size() >= 14;

            for (size_t k = 0; k < on.size() && k < 15 && aligned; ++k)
                aligned = std::abs ((double) on[k] - (double) k * 12000.0 * factor) < 720.0;

            CHECK (aligned, "clicks are not where the stretched timeline puts them (x%.2f)", factor);
        }

        // a steady tone keeps its pitch: count zero crossings per second before and after
        SampleData::Ptr tone (new SampleData());
        tone->audio.setSize (2, 48000 * 2);
        tone->sampleRate = 48000.0;

        for (int i = 0; i < tone->audio.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c)
                tone->audio.setSample (c, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * i / 48000.0));

        auto crossingsPerSecond = [] (const SampleData& s)
        {
            int n = 0;
            const int from = s.audio.getNumSamples() / 4, to = s.audio.getNumSamples() * 3 / 4;

            for (int i = from + 1; i < to; ++i)
                if ((s.audio.getSample (0, i - 1) <= 0.0f) != (s.audio.getSample (0, i) <= 0.0f))
                    ++n;

            return n / ((double) (to - from) / s.sampleRate);
        };

        const auto slowTone = stretchSample (*tone, 1.5);
        const double hz = slowTone != nullptr ? crossingsPerSecond (*slowTone) / 2.0 : 0.0;
        CHECK (std::abs (hz - 440.0) < 6.0, "pitch after stretch %.1f Hz", hz);

        // a tempo change in the other direction and out-of-range requests are clamped, never a crash
        const auto clamped = stretchSample (*tone, 9.0);
        CHECK (clamped != nullptr && std::abs ((double) clamped->numSamples() / tone->numSamples() - maxStretchFactor) < 0.01, "factor should clamp to the maximum");
    }

    // ---- the sampler can play at a tempo ratio (varispeed sync) ------------------------------------------------
    {
        SampleData::Ptr ramp (new SampleData());
        ramp->audio.setSize (2, 48000);
        ramp->sampleRate = 48000.0;

        for (int i = 0; i < 48000; ++i)
            for (int c = 0; c < 2; ++c)
                ramp->audio.setSample (c, i, 0.5f);

        auto lengthOfPlay = [&] (double ratio)
        {
            Sampler s;
            s.prepare (48000.0);
            s.setSample (ramp);
            s.pads[0].start.store (0);
            s.pads[0].end.store (48000);
            s.pads[0].assigned.store (true);
            s.setTempoRatio (ratio);
            s.postTrigger (0, true, 1.0f);

            juce::AudioBuffer<float> out (2, 512);
            juce::MidiBuffer noMidi;
            int blocks = 0;

            do { s.process (out, noMidi); ++blocks; } while (s.getPlayingMask() != 0 && blocks < 1000);

            return blocks * 512;
        };

        const int normal = lengthOfPlay (1.0), faster = lengthOfPlay (2.0), slower = lengthOfPlay (0.5);
        std::printf ("varispeed lengths: x1 %d, x2 %d, x0.5 %d\n", normal, faster, slower);
        CHECK (std::abs (faster - normal / 2) < 1100, "ratio 2 should play in half the time");
        CHECK (std::abs (slower - normal * 2) < 1100, "ratio 0.5 should play in double the time");
    }

    // ---- export: chops, MIDI clip, rendered loop ------------------------------------------------------------
    {
        const auto loop = makeDemoLoop();
        const auto result = analyse (*loop, AnalysisSettings());

        Sampler pads;
        pads.prepare (loop->sampleRate);
        pads.setSample (loop);

        for (int i = 0; i < (int) result.chops.size() && i < numPads; ++i)
        {
            pads.pads[i].start.store ((int64_t) std::llround (result.chops[(size_t) i] * loop->sampleRate));
            pads.pads[i].end.store (i + 1 < (int) result.chops.size() ? (int64_t) std::llround (result.chops[(size_t) i + 1] * loop->sampleRate) : loop->numSamples());
            pads.pads[i].assigned.store (true);
        }

        Sequencer seq;
        seq.setSteps (16);
        seq.setRow (0, (1ull << 0) | (1ull << 8));
        seq.setRow (1, (1ull << 4) | (1ull << 12));
        seq.setRow (2, 0x5555ull);

        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sorato_export_test");
        folder.deleteRecursively();

        ExportOptions opts;
        opts.bpm = 92.0;
        const auto r = exportProject (loop, pads, seq, opts, folder);
        std::printf ("export: %d files, error '%s'\n", r.files.size(), r.error.toRawUTF8());

        CHECK (r.error.isEmpty(), "%s", r.error.toRawUTF8());
        CHECK (r.files.size() == (int) result.chops.size() + 2, "files %d", r.files.size());
        CHECK (folder.getChildFile ("Loop.mid").existsAsFile(), "Loop.mid missing");
        CHECK (folder.getChildFile ("Loop.wav").existsAsFile(), "Loop.wav missing");

        // MIDI: 2 + 2 + 8 note-ons on notes 36, 37, 38
        juce::MidiFile mf;
        juce::FileInputStream in (folder.getChildFile ("Loop.mid"));
        CHECK (in.openedOk() && mf.readFrom (in), "Loop.mid unreadable");
        int noteOns = 0, kicks = 0;

        if (const auto* track = mf.getTrack (0))
            for (int i = 0; i < track->getNumEvents(); ++i)
            {
                const auto& m = track->getEventPointer (i)->message;

                if (m.isNoteOn()) { ++noteOns; if (m.getNoteNumber() == firstPadNote) ++kicks; }
            }

        CHECK (noteOns == 12 && kicks == 2, "MIDI note-ons %d (kicks %d)", noteOns, kicks);

        // audio: exactly the length of 16 sixteenths at 92 BPM, and not silent
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (folder.getChildFile ("Loop.wav")));
        const double expectedSeconds = 16 * 0.25 * 60.0 / 92.0;
        CHECK (rd != nullptr && std::abs ((double) rd->lengthInSamples / rd->sampleRate - expectedSeconds) < 0.01, "loop length");

        if (rd != nullptr)
        {
            juce::AudioBuffer<float> b (2, (int) rd->lengthInSamples);
            rd->read (&b, 0, (int) rd->lengthInSamples, 0, true, true);
            CHECK (b.getMagnitude (0, b.getNumSamples()) > 0.05f, "loop audio is silent");
        }

        // a project with no pattern exports chops only, and an empty one reports it
        Sequencer none;
        ExportOptions chopsOnly;
        const auto r2 = exportProject (loop, pads, none, chopsOnly, folder.getChildFile ("chops only"));
        CHECK (r2.files.size() == (int) result.chops.size(), "chops only: %d files", r2.files.size());

        Sampler empty;
        ExportOptions all;
        const auto r3 = exportProject (loop, empty, none, all, folder.getChildFile ("empty"));
        CHECK (r3.error.isNotEmpty(), "exporting nothing must say so");

        folder.deleteRecursively();
    }

    // ---- pad shaping: reverse, filter, attack, mono; key detection ----------------------------
    {
        const double rate = 44100.0;
        SampleData::Ptr ramp (new SampleData());
        ramp->sampleRate = rate;
        ramp->audio.setSize (2, 20000);

        for (int i = 0; i < 20000; ++i)
            for (int c = 0; c < 2; ++c)
                ramp->audio.setSample (c, i, (float) i / 20000.0f);

        auto run = [&] (Sampler& s, int blocks)
        {
            juce::AudioBuffer<float> o (2, 512);
            juce::MidiBuffer m;
            juce::AudioBuffer<float> all (2, 512 * blocks);

            for (int b = 0; b < blocks; ++b)
            {
                s.process (o, m);
                all.copyFrom (0, b * 512, o, 0, 0, 512);
                all.copyFrom (1, b * 512, o, 1, 0, 512);
            }

            return all;
        };

        auto setup = [&] (Sampler& s, int pad)
        {
            s.prepare (rate);
            s.setSample (ramp);
            s.pads[pad].start.store (0);
            s.pads[pad].end.store (20000);
            s.pads[pad].assigned.store (true);
            s.pads[pad].attackMs.store (0.5f);
            s.pads[pad].releaseMs.store (1.0f);
        };

        Sampler fwd, rev;
        setup (fwd, 0);
        setup (rev, 0);
        rev.pads[0].reverse.store (true);
        fwd.postTrigger (0, true, 1.0f);
        rev.postTrigger (0, true, 1.0f);
        const auto a = run (fwd, 4), b = run (rev, 4);
        CHECK (a.getSample (0, 1000) < 0.2f && a.getSample (0, 1000) > 0.0f, "forward ramp starts low: %f", a.getSample (0, 1000));
        CHECK (b.getSample (0, 1000) > 0.8f, "reverse ramp starts high: %f", b.getSample (0, 1000));
        CHECK (b.getSample (0, 1500) < b.getSample (0, 1000), "reverse ramp falls");

        // attack: a slow attack is quieter at the start
        Sampler slow;
        setup (slow, 0);
        slow.pads[0].attackMs.store (200.0f);
        slow.postTrigger (0, true, 1.0f);
        const auto s1 = run (slow, 4);
        CHECK (std::abs (s1.getSample (0, 300)) < 0.5f * std::abs (a.getSample (0, 300)) + 0.001f, "slow attack is gentler");

        // filter: a 10 kHz sine through the low-pass is much quieter; through the high-pass it stays
        SampleData::Ptr sine (new SampleData());
        sine->sampleRate = rate;
        sine->audio.setSize (2, 30000);

        for (int i = 0; i < 30000; ++i)
            for (int c = 0; c < 2; ++c)
                sine->audio.setSample (c, i, std::sin (juce::MathConstants<float>::twoPi * 10000.0f * (float) i / (float) rate));

        auto rms = [&] (float filter)
        {
            Sampler s;
            s.prepare (rate);
            s.setSample (sine);
            s.pads[0].start.store (0);
            s.pads[0].end.store (30000);
            s.pads[0].assigned.store (true);
            s.pads[0].filter.store (filter);
            s.postTrigger (0, true, 1.0f);
            const auto o = run (s, 20);
            return o.getRMSLevel (0, 4000, 4000);
        };

        const float dry = rms (0.0f), lp = rms (-0.8f), hp = rms (0.5f);
        CHECK (lp < dry * 0.2f, "low-pass cuts 10 kHz: dry %f, lp %f", dry, lp);
        CHECK (hp > dry * 0.7f, "high-pass keeps 10 kHz: dry %f, hp %f", dry, hp);

        // mono: a second pad cuts the first
        Sampler mono;
        setup (mono, 0);
        mono.pads[1].start.store (0);
        mono.pads[1].end.store (20000);
        mono.pads[1].assigned.store (true);
        mono.pads[0].mode.store ((int) PadMode::loop);
        mono.pads[1].mode.store ((int) PadMode::loop);
        mono.setMono (true);
        mono.postTrigger (0, true, 1.0f);
        run (mono, 2);
        mono.postTrigger (1, true, 1.0f);
        run (mono, 4);
        CHECK ((mono.getPlayingMask() & 1u) == 0 && (mono.getPlayingMask() & 2u) != 0, "mono: pad 2 cut pad 1, mask %u", mono.getPlayingMask());

        // key: a C major chord, then A minor
        auto chord = [&] (std::initializer_list<double> hz)
        {
            SampleData::Ptr c (new SampleData());
            c->sampleRate = rate;
            c->audio.setSize (2, (int) (rate * 6));

            for (int i = 0; i < c->audio.getNumSamples(); ++i)
            {
                float v = 0.0f;

                for (auto f : hz)
                    v += 0.2f * std::sin ((float) (juce::MathConstants<double>::twoPi * f * i / rate));

                c->audio.setSample (0, i, v);
                c->audio.setSample (1, i, v);
            }

            return c;
        };

        const auto kc = detectKey (*chord ({ 261.63, 329.63, 392.0 }));
        CHECK (kc.tonic == 0 && ! kc.minor, "C major detected as %d %s", kc.tonic, kc.minor ? "minor" : "major");
        const auto ka = detectKey (*chord ({ 220.0, 261.63, 329.63 }));
        CHECK (ka.tonic == 9 && ka.minor, "A minor detected as %d %s", ka.tonic, ka.minor ? "minor" : "major");
    }

    // ---- per-pad time stretch and key shift ---------------------------------------------------
    {
        const double rate = 44100.0;
        SampleData::Ptr tone (new SampleData());
        tone->sampleRate = rate;
        tone->audio.setSize (2, 44100);

        for (int i = 0; i < 44100; ++i)
            for (int c = 0; c < 2; ++c)
                tone->audio.setSample (c, i, 0.5f * std::sin (juce::MathConstants<float>::twoPi * 440.0f * (float) i / (float) rate));

        const auto fast = renderSlice (*tone, 0, 44100, 200.0, 0.0);
        CHECK (fast != nullptr && std::abs ((int) fast->numSamples() - 22050) < 8, "200%% speed halves the length: %d", fast ? (int) fast->numSamples() : -1);
        const auto up = renderSlice (*tone, 0, 44100, 100.0, 12.0);
        CHECK (up != nullptr && std::abs ((int) up->numSamples() - 44100) < 8, "key shift keeps the length");

        auto zeroCrossings = [] (const SampleData& s, int from, int to)
        {
            int n = 0;
            for (int i = from + 1; i < to; ++i)
                if ((s.audio.getSample (0, i - 1) < 0.0f) != (s.audio.getSample (0, i) < 0.0f))
                    ++n;
            return n;
        };

        const int base = zeroCrossings (*tone, 10000, 20000), shifted = up ? zeroCrossings (*up, 10000, 20000) : 0;
        CHECK (shifted > base * 1.8 && shifted < base * 2.2, "+12 st doubles the pitch: %d vs %d", base, shifted);

        Sampler s;
        s.prepare (rate);
        s.setSample (tone);
        s.pads[0].start.store (0);
        s.pads[0].end.store (44100);
        s.pads[0].assigned.store (true);
        s.pads[0].timePct.store (200.0f);
        int64_t a0 = 0, a1 = 0;
        double sp = 0, se = 0;
        CHECK (s.needsRender (0, a0, a1, sp, se), "a stretched pad asks for a render");
        s.setRendered (0, renderSlice (*tone, a0, a1, sp, se));
        CHECK (! s.needsRender (0, a0, a1, sp, se), "no render needed once it exists");
        s.postTrigger (0, true, 1.0f);
        juce::AudioBuffer<float> o (2, 512);
        juce::MidiBuffer m;
        int blocks = 0;

        do { s.process (o, m); ++blocks; } while (s.getPlayingMask() != 0 && blocks < 200);

        CHECK (blocks * 512 < 25000 && blocks * 512 > 20000, "the pad ended after ~half the time: %d samples", blocks * 512);
    }


    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL GOOD" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
