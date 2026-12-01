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
    std::vector<float> spectralFlux (const std::vector<float>& mono, int loBin = 1, int hiBin = fftSize / 2)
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

            for (int k = loBin; k <= hiBin; ++k)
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

//==============================================================================  digging: best loops of a song

namespace
{
    constexpr int numBands = 24;

    struct BeatGrid
    {
        bool valid = false;
        double bpm = 0.0;
        double barSeconds = 0.0;
        double firstBar = 0.0;   // seconds: start of a bar (the strongest beat of the four)
    };

    /** Tempo, then the beat phase that lines up best with the onset curve, then which of 4 beats is the "one". */
    BeatGrid buildBeatGrid (const std::vector<float>& flux, const std::vector<float>& lowFlux, double sampleRate)
    {
        BeatGrid grid;
        double bpm0 = 0.0, conf = 0.0;
        estimateTempo (flux, sampleRate, bpm0, conf);

        const int n = (int) flux.size();

        if (bpm0 <= 0.0 || n < 64)
            return grid;

        const double fr = sampleRate / (double) hopSize;

        auto F = [&] (double x)
        {
            if (x < 0.0 || x >= (double) n - 1.0)
                return 0.0;

            const int i = (int) x;
            const double f = x - (double) i;
            return (double) flux[(size_t) i] * (1.0 - f) + (double) flux[(size_t) i + 1] * f;
        };

        double bestScore = -1.0, bestBpm = bpm0, bestPhase = 0.0;

        for (double b = bpm0 * 0.97; b <= bpm0 * 1.03; b += 0.05)
        {
            const double p = 60.0 * fr / b;

            for (double ph = 0.0; ph < p; ph += 0.5)
            {
                double s = 0.0;
                int cnt = 0;

                for (double x = ph; x < (double) n - 1.0; x += p)
                {
                    s += F (x);
                    ++cnt;
                }

                s /= (double) std::max (1, cnt);

                if (s > bestScore)
                {
                    bestScore = s;
                    bestBpm = b;
                    bestPhase = ph;
                }
            }
        }

        const double p = 60.0 * fr / bestBpm;

        // Which beat of the four is the "one"? Bass drum and bass land there far more often than on the
        // snare beats, so the low band counts most; the full-range onset energy breaks ties.
        auto FL = [&] (double x)
        {
            if (lowFlux.size() < 2 || x < 0.0 || x >= (double) lowFlux.size() - 1.0)
                return 0.0;

            const int i = (int) x;
            const double f = x - (double) i;
            return (double) lowFlux[(size_t) i] * (1.0 - f) + (double) lowFlux[(size_t) i + 1] * f;
        };

        double fullSum[4] = {}, lowSum[4] = {}, classCount[4] = {};

        for (int k = 0;; ++k)
        {
            const double x = bestPhase + (double) k * p;

            if (x >= (double) n - 1.0)
                break;

            fullSum[k % 4] += F (x);
            lowSum[k % 4] += FL (x);
            classCount[k % 4] += 1.0;
        }

        double maxFull = 1.0e-9, maxLow = 1.0e-9;

        for (int c = 0; c < 4; ++c)
        {
            if (classCount[c] > 0.0)
            {
                fullSum[c] /= classCount[c];
                lowSum[c] /= classCount[c];
            }

            maxFull = std::max (maxFull, fullSum[c]);
            maxLow = std::max (maxLow, lowSum[c]);
        }

        int best = 0;
        double bestScore2 = -1.0;

        for (int c = 0; c < 4; ++c)
        {
            const double s = 0.7 * lowSum[c] / maxLow + 0.3 * fullSum[c] / maxFull;

            if (s > bestScore2)
            {
                bestScore2 = s;
                best = c;
            }
        }

        grid.valid = true;
        grid.bpm = bestBpm;
        grid.barSeconds = 4.0 * 60.0 / bestBpm;
        grid.firstBar = (bestPhase + (double) best * p + 1.0) / fr;   // +1 frame: frame f is centred at (f+1)*hop
        return grid;
    }

    struct BarFeature
    {
        float profile[numBands] = {};
        float rms = 0.0f;
        float onsets = 0.0f;   // onset energy per second
    };

    float cosine (const float* a, const float* b, const float* mean)
    {
        double ab = 0.0, aa = 0.0, bb = 0.0;

        for (int i = 0; i < numBands; ++i)
        {
            const double x = (double) a[i] - (double) mean[i];
            const double y = (double) b[i] - (double) mean[i];
            ab += x * y;
            aa += x * x;
            bb += y * y;
        }

        return (aa > 1.0e-12 && bb > 1.0e-12) ? (float) (ab / std::sqrt (aa * bb)) : 0.0f;
    }

    float percentile (std::vector<float> v, float q)
    {
        if (v.empty())
            return 0.0f;

        const size_t k = std::min (v.size() - 1, (size_t) std::floor (q * (float) (v.size() - 1)));
        std::nth_element (v.begin(), v.begin() + (long) k, v.end());
        return v[k];
    }
}

std::vector<Candidate> findCandidates (const SampleData& sample, int maxCandidates, double* bpmOut)
{
    std::vector<Candidate> result;

    if (bpmOut != nullptr)
        *bpmOut = 0.0;

    const double sr = sample.sampleRate;
    const auto mono = mixToMono (sample);
    const auto flux = spectralFlux (mono);
    const auto lowFlux = spectralFlux (mono, 1, 8);   // bass drum and bass: below about 350 Hz
    const auto grid = buildBeatGrid (flux, lowFlux, sr);

    if (! grid.valid)
        return result;

    if (bpmOut != nullptr)
        *bpmOut = grid.bpm;

    const double duration = sample.durationSeconds();
    const double bar = grid.barSeconds;

    // 4 bars when that is a handy length (about 6-12 s), otherwise 2.
    const int barsPerLoop = bar * 4.0 <= 12.5 ? 4 : 2;

    // bar boundaries across the whole song
    std::vector<double> starts;
    double t = grid.firstBar;

    while (t - bar >= 0.0)
        t -= bar;

    for (; t + bar <= duration; t += bar)
        starts.push_back (t);

    if ((int) starts.size() < barsPerLoop + 1)
        return result;

    // per-bar features
    juce::dsp::FFT fft (fftOrder);
    std::vector<float> window ((size_t) fftSize);

    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (fftSize - 1));

    int edges[numBands + 1];

    for (int i = 0; i <= numBands; ++i)
    {
        edges[i] = (int) std::lround (2.0 * std::pow (256.0, (double) i / (double) numBands));

        if (i > 0 && edges[i] <= edges[i - 1])
            edges[i] = edges[i - 1] + 1;
    }

    edges[numBands] = std::min (edges[numBands], fftSize / 2);

    const int numBars = (int) starts.size();
    std::vector<BarFeature> bars ((size_t) numBars);
    std::vector<float> frame ((size_t) fftSize * 2);

    for (int b = 0; b < numBars; ++b)
    {
        const int64_t a = (int64_t) std::llround (starts[(size_t) b] * sr);
        const int64_t e = std::min<int64_t> ((int64_t) mono.size(), (int64_t) std::llround ((starts[(size_t) b] + bar) * sr));
        auto& f = bars[(size_t) b];

        double energy = 0.0;

        for (int64_t i = a; i < e; ++i)
            energy += (double) mono[(size_t) i] * (double) mono[(size_t) i];

        f.rms = (float) std::sqrt (energy / (double) std::max<int64_t> (1, e - a));

        int frames = 0;

        for (int64_t pos = a; pos + fftSize <= e; pos += fftSize)
        {
            std::fill (frame.begin(), frame.end(), 0.0f);

            for (int i = 0; i < fftSize; ++i)
                frame[(size_t) i] = mono[(size_t) (pos + i)] * window[(size_t) i];

            fft.performFrequencyOnlyForwardTransform (frame.data());

            for (int band = 0; band < numBands; ++band)
            {
                float sum = 0.0f;
                const int lo = edges[band], hi = std::max (edges[band + 1], edges[band] + 1);

                for (int k = lo; k < hi && k < fftSize / 2; ++k)
                    sum += std::log1p (frame[(size_t) k] * 10.0f);

                f.profile[band] += sum / (float) (hi - lo);
            }

            ++frames;
        }

        if (frames > 0)
            for (auto& v : f.profile)
                v /= (float) frames;

        const int f0 = (int) (a / hopSize), f1 = std::min ((int) flux.size(), (int) (e / hopSize));
        double fs = 0.0;

        for (int i = f0; i < f1; ++i)
            fs += (double) flux[(size_t) i];

        f.onsets = (float) (fs / bar);
    }

    // song-wide references so scores are relative to this song
    float mean[numBands] = {};
    std::vector<float> rmsAll, onsetAll;

    for (const auto& f : bars)
    {
        for (int i = 0; i < numBands; ++i)
            mean[i] += f.profile[i] / (float) numBars;

        rmsAll.push_back (f.rms);
        onsetAll.push_back (f.onsets);
    }

    const float rmsRef = std::max (1.0e-6f, percentile (rmsAll, 0.9f));
    const float onsetRef = std::max (1.0e-6f, percentile (onsetAll, 0.9f));
    const float rmsMedian = percentile (rmsAll, 0.5f);

    struct Scored { int firstBar; float score, groove, energy, repetition, stability; };
    std::vector<Scored> scored;

    for (int b = 0; b + barsPerLoop <= numBars; ++b)
    {
        float energy = 0.0f, groove = 0.0f;
        std::vector<float> rmsWin;

        for (int j = 0; j < barsPerLoop; ++j)
        {
            const auto& f = bars[(size_t) (b + j)];
            energy += f.rms / rmsRef / (float) barsPerLoop;
            groove += f.onsets / onsetRef / (float) barsPerLoop;
            rmsWin.push_back (f.rms);
        }

        energy = std::min (1.0f, energy);
        groove = std::min (1.0f, groove);

        // does the window repeat itself? compare bars two apart, and the end with the start (the loop seam)
        float repetition = 0.0f;

        if (barsPerLoop == 4)
        {
            repetition = 0.35f * std::max (0.0f, cosine (bars[(size_t) b].profile, bars[(size_t) b + 2].profile, mean))
                       + 0.35f * std::max (0.0f, cosine (bars[(size_t) b + 1].profile, bars[(size_t) b + 3].profile, mean))
                       + 0.30f * std::max (0.0f, cosine (bars[(size_t) b + 3].profile, bars[(size_t) b].profile, mean));
        }
        else
        {
            repetition = std::max (0.0f, cosine (bars[(size_t) b].profile, bars[(size_t) b + 1].profile, mean));
        }

        double m = 0.0, v = 0.0;

        for (float r : rmsWin) m += (double) r / (double) rmsWin.size();
        for (float r : rmsWin) v += ((double) r - m) * ((double) r - m) / (double) rmsWin.size();

        const float cv = m > 1.0e-9 ? (float) (std::sqrt (v) / m) : 1.0f;
        const float stability = std::max (0.0f, 1.0f - cv * 2.0f);

        float score = 0.30f * groove + 0.25f * energy + 0.30f * repetition + 0.15f * stability;

        const double s = starts[(size_t) b], e = starts[(size_t) b] + bar * barsPerLoop;

        if (s < 6.0 || e > duration - 6.0)
            score *= 0.85f;   // intros and outros are rarely the good part

        if (rmsAll[(size_t) b] < 0.25f * rmsMedian || energy < 0.12f)
            score *= 0.3f;    // near silence

        scored.push_back ({ b, score, groove, energy, repetition, stability });
    }

    std::sort (scored.begin(), scored.end(), [] (const Scored& a, const Scored& b) { return a.score > b.score; });

    // Only offer parts that are worth hearing: not near-silence, not far behind the best one.
    const float minScore = scored.empty() ? 0.0f : std::max (0.25f, 0.3f * scored.front().score);

    for (const auto& c : scored)
    {
        if ((int) result.size() >= maxCandidates || c.score < minScore)
            break;

        const double s = starts[(size_t) c.firstBar];
        const double e = s + bar * barsPerLoop;

        const bool overlaps = std::any_of (result.begin(), result.end(), [&] (const Candidate& r) { return s < r.end && e > r.start; });

        if (overlaps)
            continue;

        Candidate cand;
        // land on clean spots: back up to a quiet point and a zero crossing
        const int back = (int) (0.02 * sr), zero = (int) (0.002 * sr);
        cand.start = (double) snapToClean (mono, (int64_t) std::llround (s * sr), back, zero) / sr;
        cand.end   = std::min (duration, (double) snapToClean (mono, (int64_t) std::llround (e * sr), back, zero) / sr);
        cand.score = juce::jlimit (0.0f, 1.0f, c.score);
        cand.bars = barsPerLoop;

        if (c.repetition > 0.75f) cand.tags.push_back ("Steady loop");
        if (c.groove > 0.75f)     cand.tags.push_back ("Strong groove");
        if (c.energy > 0.85f)     cand.tags.push_back ("Loud");
        else if (c.energy < 0.45f && c.stability > 0.6f) cand.tags.push_back ("Mellow");

        result.push_back (std::move (cand));
    }

    return result;
}

AnalysisResult analyse (const SampleData& sample, const AnalysisSettings& settings)
{
    AnalysisResult r;
    r.peaks = computePeaks (sample, numPeakColumns);
    r.chops = findChops (sample, settings, &r.bpm, &r.bpmConfidence);
    return r;
}

} // namespace sorato

namespace sorato
{

KeyResult detectKey (const SampleData& sample)
{
    KeyResult result;
    const auto mono = mixToMono (sample);
    const int maxN = (int) std::min<double> ((double) mono.size(), 90.0 * sample.sampleRate);

    constexpr int order = 13, size = 1 << order, hop = size;   // 8192-point frames, no overlap: enough for pitch classes
    if (maxN < size * 2 || sample.sampleRate <= 0.0)
        return result;

    juce::dsp::FFT fft (order);
    std::vector<float> frame ((size_t) size * 2), window ((size_t) size);

    for (int i = 0; i < size; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);

    double chroma[12] = {};
    const double binHz = sample.sampleRate / size;

    for (int pos = 0; pos + size <= maxN; pos += hop)
    {
        std::fill (frame.begin(), frame.end(), 0.0f);

        for (int i = 0; i < size; ++i)
            frame[(size_t) i] = mono[(size_t) (pos + i)] * window[(size_t) i];

        fft.performFrequencyOnlyForwardTransform (frame.data());

        for (int b = 1; b < size / 2; ++b)
        {
            const double hz = b * binHz;

            if (hz < 65.0 || hz > 2100.0)
                continue;

            const double midi = 69.0 + 12.0 * std::log2 (hz / 440.0);
            const int pc = ((int) std::lround (midi) % 12 + 12) % 12;
            chroma[pc] += (double) frame[(size_t) b] * (double) frame[(size_t) b];
        }
    }

    static const double major[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double minor[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    auto correlate = [&] (const double* profile, int shift)
    {
        double mc = 0, mp = 0;

        for (int i = 0; i < 12; ++i) { mc += chroma[i]; mp += profile[i]; }

        mc /= 12; mp /= 12;
        double num = 0, dc = 0, dp = 0;

        for (int i = 0; i < 12; ++i)
        {
            const double c = chroma[(i + shift) % 12] - mc, p = profile[i] - mp;
            num += c * p; dc += c * c; dp += p * p;
        }

        return dc > 0 && dp > 0 ? num / std::sqrt (dc * dp) : 0.0;
    };

    double best = -2.0, second = -2.0;

    for (int t = 0; t < 12; ++t)
        for (int m = 0; m < 2; ++m)
        {
            const double r = correlate (m ? minor : major, t);

            if (r > best) { second = best; best = r; result.tonic = t; result.minor = m == 1; }
            else if (r > second) second = r;
        }

    result.confidence = (float) juce::jlimit (0.0, 1.0, (best - second) * 6.0 + (best - 0.4));
    return result;
}

} // namespace sorato
