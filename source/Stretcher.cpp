#include "Stretcher.h"

#include <signalsmith-stretch/signalsmith-stretch.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace sorato
{

SampleData::Ptr stretchSample (const SampleData& source, double factor)
{
    const int inLength = source.audio.getNumSamples();

    if (inLength < 64 || factor <= 0.0)
        return nullptr;

    factor = juce::jlimit (minStretchFactor, maxStretchFactor, factor);

    signalsmith::stretch::SignalsmithStretch<float> stretch;
    stretch.presetDefault (2, (float) source.sampleRate);

    // The stretcher delays what it produces: by its output latency, plus its input latency scaled to the new timeline.
    // Ask for that much extra and drop it from the front so the beats stay where they were.
    const int latency = stretch.outputLatency() + (int) std::llround ((double) stretch.inputLatency() * factor);
    const int outLength = (int) std::llround ((double) inLength * factor);

    // The stretcher delays its output by `latency` samples, so ask for that much extra and drop it from the front.
    std::vector<float> outL ((size_t) outLength + (size_t) latency + 8192, 0.0f), outR (outL.size(), 0.0f);

    const float* inPtr[2] = { source.audio.getReadPointer (0), source.audio.getReadPointer (source.audio.getNumChannels() > 1 ? 1 : 0) };
    float* outPtr[2] = { outL.data(), outR.data() };

    constexpr int block = 4096;
    int inPos = 0, outPos = 0;

    while (inPos < inLength)
    {
        const int n = std::min (block, inLength - inPos);
        const int target = (int) std::llround ((double) (inPos + n) * factor);
        const int m = std::max (1, target - outPos);

        const float* in[2] = { inPtr[0] + inPos, inPtr[1] + inPos };
        float* out[2] = { outPtr[0] + outPos, outPtr[1] + outPos };
        stretch.process (in, n, out, m);

        inPos += n;
        outPos += m;
    }

    // the tail still inside the stretcher
    {
        float* out[2] = { outPtr[0] + outPos, outPtr[1] + outPos };
        const int room = (int) outL.size() - outPos;
        stretch.flush (out, std::min (latency, room));
    }

    SampleData::Ptr result (new SampleData());
    result->audio.setSize (2, outLength);

    for (int i = 0; i < outLength; ++i)
    {
        result->audio.setSample (0, i, outL[(size_t) (i + latency)]);
        result->audio.setSample (1, i, outR[(size_t) (i + latency)]);
    }

    result->sampleRate = source.sampleRate;
    result->name = source.name;
    result->path = source.path;
    result->isDemo = source.isDemo;
    result->demoKind = source.demoKind;
    return result;
}

} // namespace sorato
