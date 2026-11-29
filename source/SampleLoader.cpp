#include "SampleLoader.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>

namespace sorato
{

SampleData::Ptr loadSampleFile (const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "The file doesn't exist any more.";
        return nullptr;
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
    {
        error = "Sorato reads WAV, MP3, FLAC, AIFF and OGG files. \"" + file.getFileName() + "\" is not one of those.";
        return nullptr;
    }

    const double seconds = reader->sampleRate > 0.0 ? (double) reader->lengthInSamples / reader->sampleRate : 0.0;

    if (reader->lengthInSamples < 256 || seconds <= 0.0)
    {
        error = "That file is empty.";
        return nullptr;
    }

    if (seconds > maxSampleSeconds)
    {
        error = "That file is longer than 10 minutes. Cut out the part you want first.";
        return nullptr;
    }

    // MP3 (and some other compressed files) only know an *estimated* length, which can be longer than what
    // can really be decoded. So read in blocks and keep whatever decodes, instead of failing on the tail.
    const auto estimated = (int) reader->lengthInSamples;

    juce::AudioBuffer<float> raw ((int) juce::jmax<unsigned int> (reader->numChannels, 2u), estimated);
    raw.clear();

    constexpr int block = 1 << 16;
    int length = 0;

    while (length < estimated)
    {
        const int n = juce::jmin (block, estimated - length);

        if (! reader->read (&raw, length, n, (juce::int64) length, true, true))
            break;

        length += n;
    }

    if (length < (int) (reader->sampleRate * 0.5))
    {
        error = "Sorato couldn't read that file.";
        return nullptr;
    }

    SampleData::Ptr data (new SampleData());
    data->audio.setSize (2, length);
    data->audio.copyFrom (0, 0, raw, 0, 0, length);
    data->audio.copyFrom (1, 0, raw, reader->numChannels > 1 ? 1 : 0, 0, length);   // mono -> both channels
    data->sampleRate = reader->sampleRate;
    data->name = file.getFileName();
    data->path = file.getFullPathName();
    return data;
}

SampleData::Ptr trimSample (const SampleData& source, double startSeconds, double endSeconds)
{
    const auto total = source.numSamples();
    const auto a = juce::jlimit<int64_t> (0, total, (int64_t) std::llround (startSeconds * source.sampleRate));
    const auto b = juce::jlimit<int64_t> (0, total, (int64_t) std::llround (endSeconds * source.sampleRate));

    if (b - a < 64)
        return nullptr;

    SampleData::Ptr part (new SampleData());
    part->audio.setSize (2, (int) (b - a));

    for (int c = 0; c < 2; ++c)
        part->audio.copyFrom (c, 0, source.audio, juce::jmin (c, source.audio.getNumChannels() - 1), (int) a, (int) (b - a));

    auto stamp = [] (double s)
    {
        const int m = (int) (s / 60.0);
        return juce::String (m) + ":" + juce::String ((int) s % 60).paddedLeft ('0', 2);
    };

    part->sampleRate = source.sampleRate;
    part->name = source.name.upToLastOccurrenceOf (".", false, false) + " [" + stamp (startSeconds) + "-" + stamp (endSeconds) + "]";
    part->path = source.path;
    part->isDemo = source.isDemo;
    part->demoKind = source.demoKind;
    return part;
}

//==============================================================================  synthesised demos

namespace
{
    constexpr double demoRate = 44100.0;
    constexpr double demoBpm  = 92.0;
    constexpr double demoBeat = 60.0 / demoBpm;

    struct Synth
    {
        juce::AudioBuffer<float>& buf;
        juce::Random rng { 12345 };

        void add (int startSample, int i, float v, float pan)
        {
            const int p = startSample + i;

            if (p >= 0 && p < buf.getNumSamples())
            {
                buf.getWritePointer (0)[p] += v * (1.0f - 0.5f * pan);
                buf.getWritePointer (1)[p] += v * (1.0f + 0.5f * pan);
            }
        }

        void kick (double t, float level = 1.0f)
        {
            const int s = (int) (t * demoRate), len = (int) (0.28 * demoRate);
            double phase = 0.0;

            for (int i = 0; i < len; ++i)
            {
                const double x = (double) i / demoRate;
                phase += juce::MathConstants<double>::twoPi * (48.0 + 110.0 * std::exp (-x * 28.0)) / demoRate;
                add (s, i, (float) (std::sin (phase) * std::exp (-x * 11.0) * 0.9) * level, 0.0f);
            }
        }

        void snare (double t, float level = 1.0f)
        {
            const int s = (int) (t * demoRate), len = (int) (0.22 * demoRate);

            for (int i = 0; i < len; ++i)
            {
                const double x = (double) i / demoRate;
                const float noise = rng.nextFloat() * 2.0f - 1.0f;
                const float tone = (float) std::sin (juce::MathConstants<double>::twoPi * 190.0 * x);
                add (s, i, (noise * 0.55f + tone * 0.35f) * (float) std::exp (-x * 22.0) * level, 0.1f);
            }
        }

        void hat (double t, float level)
        {
            const int s = (int) (t * demoRate), len = (int) (0.05 * demoRate);
            float prev = 0.0f;

            for (int i = 0; i < len; ++i)
            {
                const double x = (double) i / demoRate;
                const float noise = rng.nextFloat() * 2.0f - 1.0f;
                const float hp = noise - prev;
                prev = noise;
                add (s, i, hp * 0.35f * level * (float) std::exp (-x * 70.0), -0.2f);
            }
        }

        void chord (double t, double len, double root, float level = 1.0f, bool minor = true)
        {
            const int s = (int) (t * demoRate), n = (int) (len * demoRate);
            const double ratios[] = { 1.0, minor ? 1.189207 : 1.259921, 1.498307 };

            for (int i = 0; i < n; ++i)
            {
                const double x = (double) i / demoRate;
                float v = 0.0f;

                for (double r : ratios)
                    v += (float) std::sin (juce::MathConstants<double>::twoPi * root * r * x);

                add (s, i, v * 0.11f * level * (float) std::exp (-x * 3.0), 0.3f);
            }
        }

        void bass (double t, double len, double freq, float level = 1.0f)
        {
            const int s = (int) (t * demoRate), n = (int) (len * demoRate);

            for (int i = 0; i < n; ++i)
            {
                const double x = (double) i / demoRate;
                add (s, i, (float) (std::sin (juce::MathConstants<double>::twoPi * freq * x) * std::exp (-x * 4.0) * 0.35) * level, 0.0f);
            }
        }

        /** One bar (4 beats) of a basic beat. `variant` changes the pattern so loops differ. */
        void barOfBeat (double t0, int variant, float level = 1.0f)
        {
            for (int b = 0; b < 4; ++b)
            {
                const double t = t0 + b * demoBeat;

                if (variant == 0)
                {
                    if (b == 0 || b == 2) kick (t, level);
                    if (b == 1 || b == 3) snare (t, level);
                    hat (t, level);
                    hat (t + 0.5 * demoBeat, 0.6f * level);
                }
                else
                {
                    if (b == 0) kick (t, level);
                    if (b == 2) { kick (t, level); kick (t + 0.5 * demoBeat, 0.7f * level); }
                    if (b == 1 || b == 3) snare (t, level);
                    hat (t, 0.8f * level);
                    hat (t + 0.25 * demoBeat, 0.4f * level);
                    hat (t + 0.5 * demoBeat, 0.8f * level);
                    hat (t + 0.75 * demoBeat, 0.4f * level);
                }
            }
        }
    };

    void finish (juce::AudioBuffer<float>& buf)
    {
        for (int c = 0; c < 2; ++c)
        {
            auto* d = buf.getWritePointer (c);

            for (int i = 0; i < buf.getNumSamples(); ++i)
                d[i] = std::tanh (d[i]);
        }
    }
}

SampleData::Ptr makeDemoLoop()
{
    const int length = (int) std::round (demoRate * demoBeat * 8);   // two bars

    SampleData::Ptr data (new SampleData());
    data->audio.setSize (2, length);
    data->audio.clear();
    data->sampleRate = demoRate;
    data->name = "Demo loop.wav";
    data->isDemo = true;
    data->demoKind = "loop";

    Synth s { data->audio };

    for (int b = 0; b < 8; ++b)
    {
        const double t = b * demoBeat;

        if (b % 4 == 0 || b == 2 || b == 6) s.kick (t);
        if (b % 4 == 2 || b % 4 == 3) s.snare (t + (b % 4 == 3 ? 0.5 * demoBeat : 0.0));
        s.hat (t, 1.0f);
        s.hat (t + 0.5 * demoBeat, 0.6f);
    }

    s.kick (3.5 * demoBeat);
    s.kick (7.5 * demoBeat);
    s.chord (0.0, 2.0 * demoBeat, 220.0);
    s.chord (4.0 * demoBeat, 2.0 * demoBeat, 196.0);

    finish (data->audio);
    return data;
}

SampleData::Ptr makeDemoSong()
{
    // 28 bars at 92 BPM (~73 s):
    //   bars 0-3   sparse intro (chords only)
    //   bars 4-11  loop A (beat + minor chords + bass)
    //   bars 12-15 break (hats and chords, no kick)
    //   bars 16-23 loop B (busier beat, different chords)
    //   bars 24-27 outro (chords fade)
    const double bar = 4.0 * demoBeat;
    const int length = (int) std::round (demoRate * bar * 28);

    SampleData::Ptr data (new SampleData());
    data->audio.setSize (2, length);
    data->audio.clear();
    data->sampleRate = demoRate;
    data->name = "Demo song.wav";
    data->isDemo = true;
    data->demoKind = "song";

    Synth s { data->audio };

    for (int b = 0; b < 4; ++b)
        s.chord (b * bar, bar, b % 2 == 0 ? 220.0 : 196.0, 0.5f);

    for (int b = 4; b < 12; ++b)
    {
        const double t = b * bar;
        s.barOfBeat (t, 0);
        s.chord (t, bar, (b / 2) % 2 == 0 ? 220.0 : 196.0, 1.0f);
        s.bass (t, 2.0 * demoBeat, (b / 2) % 2 == 0 ? 55.0 : 49.0);
        s.bass (t + 2.0 * demoBeat, 2.0 * demoBeat, (b / 2) % 2 == 0 ? 55.0 : 49.0);
    }

    for (int b = 12; b < 16; ++b)
    {
        const double t = b * bar;

        for (int k = 0; k < 8; ++k)
            s.hat (t + k * 0.5 * demoBeat, 0.7f);

        s.chord (t, bar, 233.0, 0.8f);
    }

    for (int b = 16; b < 24; ++b)
    {
        const double t = b * bar;
        s.barOfBeat (t, 1);
        s.chord (t, bar, (b / 2) % 2 == 0 ? 261.6 : 233.1, 1.0f, false);
        s.bass (t, bar, (b / 2) % 2 == 0 ? 65.4 : 58.3);
    }

    for (int b = 24; b < 28; ++b)
        s.chord (b * bar, bar, 220.0, 0.6f - 0.12f * (float) (b - 24));

    finish (data->audio);
    return data;
}

} // namespace sorato
