#include "Exporter.h"
#include "Stretcher.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>

namespace sorato
{

namespace
{
    bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer, double sampleRate)
    {
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();

        if (stream == nullptr)
            return false;

        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sampleRate)
                                                                                   .withNumChannels (buffer.getNumChannels())
                                                                                   .withBitsPerSample (24));

        if (writer == nullptr)
            return false;

        return writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    }
}

juce::AudioBuffer<float> renderLoop (const SampleData::Ptr& sample, const Sampler& pads, const Sequencer& pattern, double bpm)
{
    juce::AudioBuffer<float> empty (2, 0);

    if (sample == nullptr || bpm <= 0.0)
        return empty;

    const double sr = sample->sampleRate;
    const int steps = pattern.getSteps();
    const double samplesPerPpq = 60.0 / bpm * sr;
    const int total = (int) std::llround ((double) steps * 0.25 * samplesPerPpq);

    // a private player with the same pads and the same pattern
    Sampler player;
    player.prepare (sr);
    player.setSample (sample);

    for (int i = 0; i < numPads; ++i)
    {
        player.pads[i].start.store (pads.pads[i].start.load());
        player.pads[i].end.store (pads.pads[i].end.load());
        player.pads[i].gain.store (pads.pads[i].gain.load());
        player.pads[i].pitch.store (pads.pads[i].pitch.load());
        player.pads[i].mode.store (pads.pads[i].mode.load());
        player.pads[i].filter.store (pads.pads[i].filter.load());
        player.pads[i].attackMs.store (pads.pads[i].attackMs.load());
        player.pads[i].releaseMs.store (pads.pads[i].releaseMs.load());
        player.pads[i].reverse.store (pads.pads[i].reverse.load());
        player.pads[i].timePct.store (pads.pads[i].timePct.load());
        player.pads[i].keyShift.store (pads.pads[i].keyShift.load());
        player.pads[i].assigned.store (pads.pads[i].assigned.load());
    }

    player.setGlobalKey (pads.getGlobalKey());

    // time-stretched and key-shifted pads are rendered here, in place, since this runs off the audio thread
    for (int i = 0; i < numPads; ++i)
    {
        int64_t s = 0, e = 0;
        double speed = 100.0, semis = 0.0;

        if (player.needsRender (i, s, e, speed, semis))
            player.setRendered (i, renderSlice (*sample, s, e, speed, semis));
    }

    Sequencer seq;
    seq.setSteps (steps);
    seq.setSwing (pattern.getSwing());

    for (int i = 0; i < numPads; ++i)
        seq.setRow (i, pattern.getRow (i));

    juce::AudioBuffer<float> result (2, total);
    result.clear();

    constexpr int block = 512;
    juce::AudioBuffer<float> chunk (2, block);
    juce::MidiBuffer noMidi;

    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        juce::AudioBuffer<float> view (chunk.getArrayOfWritePointers(), 2, n);

        seq.process (player, (double) pos / samplesPerPpq, bpm, n, sr);
        player.process (view, noMidi);

        for (int c = 0; c < 2; ++c)
            result.copyFrom (c, pos, view, c, 0, n);
    }

    return result;
}

ExportResult exportProject (const SampleData::Ptr& sample, const Sampler& pads, const Sequencer& pattern,
                            const ExportOptions& options, const juce::File& folder)
{
    ExportResult r;
    r.folder = folder;

    if (sample == nullptr)
    {
        r.error = "There is nothing to export yet.";
        return r;
    }

    if (! folder.createDirectory())
    {
        r.error = "Sorato couldn't create the folder " + folder.getFullPathName();
        return r;
    }

    const double sr = sample->sampleRate;
    const int64_t total = sample->numSamples();

    if (options.chops)
    {
        for (int i = 0; i < numPads; ++i)
        {
            if (! pads.pads[i].assigned.load())
                continue;

            const auto a = juce::jlimit<int64_t> (0, total, pads.pads[i].start.load());
            const auto b = juce::jlimit<int64_t> (0, total, pads.pads[i].end.load());

            if (b - a < 2)
                continue;

            juce::AudioBuffer<float> slice (2, (int) (b - a));

            for (int c = 0; c < 2; ++c)
                slice.copyFrom (c, 0, sample->audio, c, (int) a, (int) (b - a));

            const auto file = folder.getChildFile (juce::String (i + 1).paddedLeft ('0', 2) + " Chop " + juce::String (i + 1) + ".wav");

            if (writeWav (file, slice, sr))
                r.files.add (file.getFullPathName());
            else
                r.error = "Sorato couldn't write " + file.getFileName();
        }
    }

    const bool hasPattern = ! pattern.isEmpty();

    if (options.loopMidi && hasPattern)
    {
        constexpr int ticksPerQuarter = 960;
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::llround (60000000.0 / options.bpm)), 0.0);

        const double stepTicks = ticksPerQuarter * 0.25;
        const double swingDelay = (double) pattern.getSwing() * 0.5 * stepTicks;

        for (int pad = 0; pad < numPads; ++pad)
        {
            for (int s = 0; s < pattern.getSteps(); ++s)
            {
                if (((pattern.getRow (pad) >> s) & 1ull) == 0)
                    continue;

                const double on = s * stepTicks + ((s & 1) != 0 ? swingDelay : 0.0);
                seq.addEvent (juce::MidiMessage::noteOn (1, firstPadNote + pad, (juce::uint8) ((s % 4 == 0) ? 127 : 108)), on);
                seq.addEvent (juce::MidiMessage::noteOff (1, firstPadNote + pad), on + stepTicks * 0.9);
            }
        }

        seq.updateMatchedPairs();

        juce::MidiFile mf;
        mf.setTicksPerQuarterNote (ticksPerQuarter);
        mf.addTrack (seq);

        const auto file = folder.getChildFile ("Loop.mid");
        file.deleteFile();

        if (auto out = file.createOutputStream())
        {
            mf.writeTo (*out);
            out->flush();
            r.files.add (file.getFullPathName());
        }
        else
        {
            r.error = "Sorato couldn't write Loop.mid";
        }
    }

    if (options.loopAudio && hasPattern)
    {
        const auto audio = renderLoop (sample, pads, pattern, options.bpm);
        const auto file = folder.getChildFile ("Loop.wav");

        if (audio.getNumSamples() > 0 && writeWav (file, audio, sr))
            r.files.add (file.getFullPathName());
        else
            r.error = "Sorato couldn't write Loop.wav";
    }

    if (r.files.isEmpty() && r.error.isEmpty())
        r.error = "Nothing was exported. Pick at least one item, and make sure there are chops or a loop pattern.";

    return r;
}

} // namespace sorato
