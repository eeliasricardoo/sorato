// Offline checks for the audio engine: no plugin host, no UI. Run: SoratoTests (exit code 0 = all good).

#include "Analysis.h"
#include "SampleLoader.h"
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

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL GOOD" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
