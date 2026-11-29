#include "Sequencer.h"

#include <cmath>

namespace sorato
{

bool Sequencer::isEmpty() const noexcept
{
    for (int p = 0; p < numPads; ++p)
        if (rows[p].load() != 0)
            return false;

    return true;
}

void Sequencer::releaseAll (Sampler& sampler) noexcept
{
    for (auto& p : pending)
    {
        if (p.pad >= 0)
            sampler.schedule (p.pad, false, 0.0f, 0);

        p.pad = -1;
    }
}

void Sequencer::process (Sampler& sampler, double ppqStart, double bpm, int numSamples, double sampleRate) noexcept
{
    if (bpm <= 0.0 || sampleRate <= 0.0 || numSamples <= 0)
        return;

    constexpr double stepPpq = 0.25;                                   // one 16th note
    constexpr double eps = 1.0e-7;                                     // absorbs floating-point error at block edges
    const double samplesPerPpq = 60.0 / bpm * sampleRate;
    const double ppqEnd = ppqStart + (double) numSamples / samplesPerPpq;

    // the host jumped (loop, locate) or this is the first block: forget what was already played
    if (lastEnd < 0.0 || ppqStart < lastEnd - 0.05 || ppqStart > lastEnd + 1.0)
    {
        lastStepTriggered = -1;
        releaseAll (sampler);
    }

    lastEnd = ppqEnd;

    const int total = steps.load();
    const double delay = (double) swing.load() * 0.5 * stepPpq;        // odd 16ths arrive late: swing

    currentStep.store ((int) (((long long) std::floor (ppqStart / stepPpq) % total + total) % total));

    // note-offs that were waiting from earlier blocks (pads in Hold / Loop mode end with their step)
    for (auto& p : pending)
    {
        if (p.pad >= 0 && p.ppq < ppqEnd)
        {
            sampler.schedule (p.pad, false, 0.0f, juce::jmax (0, (int) ((p.ppq - ppqStart) * samplesPerPpq)));
            p.pad = -1;
        }
    }

    // every step whose (possibly swung) start time lies in [ppqStart, ppqEnd)
    const long long first = (long long) std::floor ((ppqStart - delay) / stepPpq);
    const long long last  = (long long) std::floor (ppqEnd / stepPpq);

    for (long long n = juce::jmax<long long> (0, first); n <= last; ++n)
    {
        const double t = (double) n * stepPpq + ((n & 1) != 0 ? delay : 0.0);

        if (t < ppqStart - eps || t >= ppqEnd - eps)
            continue;

        if (n <= lastStepTriggered)
            continue;

        lastStepTriggered = n;
        const int index = (int) (n % total);
        const int offset = juce::jlimit (0, numSamples - 1, (int) std::llround ((t - ppqStart) * samplesPerPpq));
        const float velocity = (index % 4 == 0) ? 1.0f : 0.85f;           // gentle accent on the beat

        for (int pad = 0; pad < numPads; ++pad)
        {
            if (((rows[pad].load() >> index) & 1ull) == 0)
                continue;

            sampler.schedule (pad, true, velocity, offset);

            if (sampler.pads[pad].mode.load() != (int) PadMode::hit)
            {
                for (auto& p : pending)
                {
                    if (p.pad < 0)
                    {
                        p.pad = pad;
                        p.ppq = t + stepPpq * 0.95;
                        break;
                    }
                }
            }
        }
    }
}

} // namespace sorato
