// Offline checks for the audio engine: no plugin host, no UI. Run: SoratoTests (exit code 0 = all good).

#include "Analysis.h"
#include "SampleLoader.h"
#include "Sampler.h"

#include <juce_audio_basics/juce_audio_basics.h>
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

int main()
{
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
