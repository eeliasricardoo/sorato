#include "Analysis.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace sorato
{

namespace
{
    constexpr int fftOrder = 10;
    constexpr int fftSize  = 1 << fftOrder;   // 1024
    constexpr int hopSize  = fftSize / 2;     // 512

    std::vector<float> mixToMono (const SampleData& s)
    {
        const int n = s.audio.getNumSamples();
        std::vector<float> mono ((size_t) n, 0.0f);
        const int channels = s.audio.getNumChannels();

        for (int c = 0; c < channels; ++c)
        {
            const float* src = s.audio.getReadPointer (c);

            for (int i = 0; i < n; ++i)
                mono[(size_t) i] += src[i];
        }

        if (channels > 1)
            for (auto& x : mono)
                x /= (float) channels;

        return mono;
    }

    /** Spectral flux: how much the (log) spectrum grows from one frame to the next. Peaks = note/drum attacks. */
    std::vector<float> spectralFlux (const std::vector<float>& mono)
    {
        const int numFrames = mono.size() > (size_t) fftSize ? (int) ((mono.size() - (size_t) fftSize) / (size_t) hopSize) + 1 : 0;
        std::vector<float> flux ((size_t) std::max (numFrames, 0), 0.0f);

        if (numFrames < 3)
            return flux;

        juce::dsp::FFT fft (fftOrder);

        std::vector<float> window ((size_t) fftSize);

        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (fftSize - 1));

        std::vector<float> frame ((size_t) fftSize * 2, 0.0f);
        std::vector<float> prev ((size_t) fftSize / 2 + 1, 0.0f);

        for (int f = 0; f < numFrames; ++f)
        {
            const float* src = mono.data() + (size_t) f * (size_t) hopSize;

            std::fill (frame.begin(), frame.end(), 0.0f);

            for (int i = 0; i < fftSize; ++i)
                frame[(size_t) i] = src[i] * window[(size_t) i];

            fft.performFrequencyOnlyForwardTransform (frame.data());

            float sum = 0.0f;

            for (int k = 1; k <= fftSize / 2; ++k)
            {
                const float mag = std::log1p (frame[(size_t) k] * 10.0f);
                sum += std::max (0.0f, mag - prev[(size_t) k]);
                prev[(size_t) k] = mag;
            }

            flux[(size_t) f] = sum;
        }

        return flux;
    }

    /** Local average of the flux: a peak must stand out above this to count as an attack. */
    std::vector<float> adaptiveThreshold (const std::vector<float>& flux, int radius, float sensitivity)
    {
        const int n = (int) flux.size();
        std::vector<float> thr ((size_t) n, 0.0f);

        // Prefix sums for a fast moving average.
        std::vector<double> prefix ((size_t) n + 1, 0.0);

        for (int i = 0; i < n; ++i)
            prefix[(size_t) i + 1] = prefix[(size_t) i] + (double) flux[(size_t) i];

        const float global = n > 0 ? (float) (prefix[(size_t) n] / (double) n) : 0.0f;

        // sensitivity 0 -> peaks need to be 2.4x the local average, 1 -> 1.15x.
        const float factor = 2.4f - 1.25f * juce::jlimit (0.0f, 1.0f, sensitivity);

        for (int i = 0; i < n; ++i)
        {
            const int a = std::max (0, i - radius);
            const int b = std::min (n, i + radius + 1);
            const float local = (float) ((prefix[(size_t) b] - prefix[(size_t) a]) / (double) (b - a));
            thr[(size_t) i] = local * factor + global * 0.15f;
        }

        return thr;
    }

    /** Moves a sample position back to the quietest point just before an attack, then to a zero crossing. */
    int64_t snapToClean (const std::vector<float>& mono, int64_t pos, int backSamples, int zeroSearch)
    {
        const int64_t n = (int64_t) mono.size();
        pos = juce::jlimit<int64_t> (0, n - 1, pos);

        // 1. back up to the lowest short-term level within backSamples
        const int win = 64;
        int64_t best = pos;
        float bestLevel = 1.0e9f;
        const int64_t from = std::max<int64_t> (0, pos - backSamples);

        for (int64_t p = from; p <= pos; p += 32)
        {
            const int64_t e = std::min<int64_t> (n, p + win);
            float level = 0.0f;

            for (int64_t i = p; i < e; ++i)
                level += std::abs (mono[(size_t) i]);

            if (level < bestLevel)
            {
                bestLevel = level;
                best = p;
            }
        }

        // 2. nearest zero crossing
        int64_t nearest = best;

        for (int d = 0; d <= zeroSearch; ++d)
        {
            for (int sign : { 1, -1 })
            {
                const int64_t p = best + (int64_t) sign * d;

                if (p <= 0 || p >= n)
                    continue;

                if ((mono[(size_t) p - 1] <= 0.0f && mono[(size_t) p] > 0.0f) || (mono[(size_t) p - 1] >= 0.0f && mono[(size_t) p] < 0.0f))
                    return p;
            }
        }

        return nearest;
    }

    /** Tempo from the autocorrelation of the onset curve (60-180 BPM). Returns BPM and a 0..1 confidence. */
    void estimateTempo (const std::vector<float>& flux, double sampleRate, double& bpm, double& confidence)
    {
        bpm = 0.0;
        confidence = 0.0;

        const double frameRate = sampleRate / (double) hopSize;
        const int n = (int) flux.size();

        if (n < 64)
            return;

        // Remove the mean so the autocorrelation measures rhythm, not loudness.
        const double mean = std::accumulate (flux.begin(), flux.end(), 0.0) / (double) n;
        std::vector<double> x ((size_t) n);

        for (int i = 0; i < n; ++i)
            x[(size_t) i] = (double) flux[(size_t) i] - mean;

        const int minLag = std::max (1, (int) std::floor (frameRate * 60.0 / 180.0));
        const int maxLag = std::min (n - 1, (int) std::ceil (frameRate * 60.0 / 60.0));

        if (maxLag <= minLag)
            return;

        double bestScore = -1.0e30, sumScore = 0.0;
        int bestLag = minLag;
        int count = 0;

        for (int lag = minLag; lag <= maxLag; ++lag)
        {
            double acc = 0.0;

            for (int i = lag; i < n; ++i)
                acc += x[(size_t) i] * x[(size_t) (i - lag)];

            acc /= (double) (n - lag);

            // gentle preference for common tempi around 90-130 BPM
            const double b = 60.0 * frameRate / (double) lag;
            const double prior = std::exp (-0.5 * std::pow (std::log2 (b / 110.0) / 0.9, 2.0));
            const double score = acc * (0.6 + 0.4 * prior);

            sumScore += std::abs (score);
            ++count;

            if (score > bestScore)
            {
                bestScore = score;
                bestLag = lag;
            }
        }

        if (count == 0 || bestScore <= 0.0)
            return;

        bpm = 60.0 * frameRate / (double) bestLag;
        confidence = juce::jlimit (0.0, 1.0, (bestScore / (sumScore / (double) count)) / 6.0);
    }
}

std::vector<float> computePeaks (const SampleData& sample, int columns)
{
    std::vector<float> peaks ((size_t) columns * 2, 0.0f);
    const int64_t n = sample.numSamples();

    if (n <= 0 || columns <= 0)
        return peaks;

    const int channels = sample.audio.getNumChannels();
    float maxAbs = 1.0e-6f;

    for (int c = 0; c < columns; ++c)
    {
        const int64_t a = n * c / columns;
        const int64_t b = std::max<int64_t> (a + 1, n * (c + 1) / columns);
        float lo = 0.0f, hi = 0.0f;

        for (int ch = 0; ch < channels; ++ch)
        {
            const float* s = sample.audio.getReadPointer (ch);

            for (int64_t i = a; i < b && i < n; ++i)
            {
                lo = std::min (lo, s[i]);
                hi = std::max (hi, s[i]);
            }
        }

        peaks[(size_t) c * 2]     = lo;
        peaks[(size_t) c * 2 + 1] = hi;
        maxAbs = std::max ({ maxAbs, std::abs (lo), std::abs (hi) });
    }

    for (auto& p : peaks)
        p /= maxAbs;

    return peaks;
}

std::vector<double> findChops (const SampleData& sample, const AnalysisSettings& settings, double* bpmOut, double* bpmConfidenceOut)
{
    const auto mono = mixToMono (sample);
    const auto flux = spectralFlux (mono);
    const double sr = sample.sampleRate;

    if (bpmOut != nullptr)
    {
        double bpm = 0.0, conf = 0.0;
        estimateTempo (flux, sr, bpm, conf);
        *bpmOut = bpm;

        if (bpmConfidenceOut != nullptr)
            *bpmConfidenceOut = conf;
    }

    const int maxChops = juce::jlimit (1, numPads, settings.maxChops);
    std::vector<double> chops { 0.0 };

    if (flux.size() < 5 || maxChops == 1)
        return chops;

    const auto thr = adaptiveThreshold (flux, 21, settings.sensitivity);
    const int n = (int) flux.size();

    struct Peak { int frame; float strength; };
    std::vector<Peak> peaks;

    for (int i = 2; i < n - 2; ++i)
    {
        const float v = flux[(size_t) i];

        if (v > thr[(size_t) i] && v >= flux[(size_t) i - 1] && v >= flux[(size_t) i - 2]
            && v > flux[(size_t) i + 1] && v > flux[(size_t) i + 2])
            peaks.push_back ({ i, v - thr[(size_t) i] });
    }

    // Strongest first, keep them at least 90 ms apart.
    std::sort (peaks.begin(), peaks.end(), [] (const Peak& a, const Peak& b) { return a.strength > b.strength; });

    const int minGapFrames = std::max (1, (int) std::ceil (0.09 * sr / (double) hopSize));
    std::vector<int> kept;

    for (const auto& p : peaks)
    {
        if ((int) kept.size() >= maxChops - 1)
            break;

        const bool tooClose = std::any_of (kept.begin(), kept.end(), [&] (int k) { return std::abs (k - p.frame) < minGapFrames; });

        if (! tooClose)
            kept.push_back (p.frame);
    }

    std::sort (kept.begin(), kept.end());

    const int backSamples = (int) (0.035 * sr);
    const int zeroSearch  = (int) (0.002 * sr);

    for (int frame : kept)
    {
        // a frame covers fftSize samples; the attack sits near the start of the frame's window centre
        const int64_t rough = (int64_t) frame * hopSize + fftSize / 4;
        const int64_t pos = snapToClean (mono, rough, backSamples, zeroSearch);
        const double t = (double) pos / sr;

        if (t - chops.back() > 0.05)
            chops.push_back (t);
    }

    return chops;
}

AnalysisResult analyse (const SampleData& sample, const AnalysisSettings& settings)
{
    AnalysisResult r;
    r.peaks = computePeaks (sample, numPeakColumns);
    r.chops = findChops (sample, settings, &r.bpm, &r.bpmConfidence);
    return r;
}

} // namespace sorato
