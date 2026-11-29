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

    const auto length = (int) reader->lengthInSamples;

    juce::AudioBuffer<float> raw ((int) juce::jmax<unsigned int> (reader->numChannels, 2u), length);
    raw.clear();

    if (! reader->read (&raw, 0, length, 0, true, true))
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

SampleData::Ptr makeDemoLoop()
{
    constexpr double sr  = 44100.0;
    constexpr double bpm = 92.0;
    constexpr double beat = 60.0 / bpm;
    constexpr int beats = 8;   // two bars of 4/4

    const int length = (int) std::round (sr * beat * beats);

    SampleData::Ptr data (new SampleData());
    data->audio.setSize (2, length);
    data->audio.clear();
    data->sampleRate = sr;
    data->name = "Demo loop.wav";
    data->isDemo = true;

    auto* L = data->audio.getWritePointer (0);
    auto* R = data->audio.getWritePointer (1);

    juce::Random rng (12345);

    auto add = [&] (int startSample, int i, float v, float pan)
    {
        const int p = startSample + i;

        if (p >= 0 && p < length)
        {
            L[p] += v * (1.0f - 0.5f * pan);
            R[p] += v * (1.0f + 0.5f * pan);
        }
    };

    auto kick = [&] (double t)
    {
        const int s = (int) (t * sr), len = (int) (0.28 * sr);
        double phase = 0.0;

        for (int i = 0; i < len; ++i)
        {
            const double x = (double) i / sr;
            const double freq = 48.0 + 110.0 * std::exp (-x * 28.0);
            phase += juce::MathConstants<double>::twoPi * freq / sr;
            add (s, i, (float) (std::sin (phase) * std::exp (-x * 11.0) * 0.9), 0.0f);
        }
    };

    auto snare = [&] (double t)
    {
        const int s = (int) (t * sr), len = (int) (0.22 * sr);

        for (int i = 0; i < len; ++i)
        {
            const double x = (double) i / sr;
            const float noise = rng.nextFloat() * 2.0f - 1.0f;
            const float tone = (float) std::sin (juce::MathConstants<double>::twoPi * 190.0 * x);
            add (s, i, (noise * 0.55f + tone * 0.35f) * (float) std::exp (-x * 22.0), 0.1f);
        }
    };

    auto hat = [&] (double t, float level)
    {
        const int s = (int) (t * sr), len = (int) (0.05 * sr);
        float prev = 0.0f;

        for (int i = 0; i < len; ++i)
        {
            const double x = (double) i / sr;
            const float noise = rng.nextFloat() * 2.0f - 1.0f;
            const float hp = noise - prev;   // crude high-pass
            prev = noise;
            add (s, i, hp * 0.35f * level * (float) std::exp (-x * 70.0), -0.2f);
        }
    };

    auto chord = [&] (double t, double len, double root)
    {
        const int s = (int) (t * sr), n = (int) (len * sr);
        const double ratios[] = { 1.0, 1.189207, 1.498307 };   // minor triad

        for (int i = 0; i < n; ++i)
        {
            const double x = (double) i / sr;
            float v = 0.0f;

            for (double r : ratios)
                v += (float) std::sin (juce::MathConstants<double>::twoPi * root * r * x);

            add (s, i, v * 0.11f * (float) std::exp (-x * 3.0), 0.3f);
        }
    };

    for (int b = 0; b < beats; ++b)
    {
        const double t = b * beat;

        if (b % 4 == 0 || b == 2 || b == 6) kick (t);
        if (b % 4 == 2 || b % 4 == 3) snare (t + (b % 4 == 3 ? 0.5 * beat : 0.0));
        hat (t, 1.0f);
        hat (t + 0.5 * beat, 0.6f);
    }

    kick (3.5 * beat);
    kick (7.5 * beat);
    chord (0.0, 2.0 * beat, 220.0);
    chord (4.0 * beat, 2.0 * beat, 196.0);

    // gentle limiter
    for (int i = 0; i < length; ++i)
    {
        L[i] = std::tanh (L[i]);
        R[i] = std::tanh (R[i]);
    }

    return data;
}

} // namespace sorato
