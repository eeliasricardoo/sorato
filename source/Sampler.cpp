#include "Sampler.h"

#include <cmath>

namespace sorato
{

namespace
{
    // MIDI notes 36-51 play the 16 pads. The hidden preview slot is never reachable from MIDI.
    inline int padFromNote (int note) noexcept
    {
        const int p = note - firstPadNote;
        return p >= 0 && p < numPads ? p : -1;
    }
}

Sampler::Sampler() = default;

void Sampler::prepare (double sampleRate)
{
    hostRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    attackStep  = (float) (1.0 / (0.002 * hostRate));   // 2 ms fade in
    releaseStep = (float) (1.0 / (0.008 * hostRate));   // 8 ms fade out

    for (auto& v : voices)
        v = Voice();
}

//==============================================================================  message thread

void Sampler::setSample (SampleData::Ptr newSample)
{
    if (owner != nullptr)
        retired.add (Retired { owner, (juce::int64) juce::Time::getMillisecondCounter() });

    owner = std::move (newSample);
    active.store (owner.get(), std::memory_order_release);
    collectGarbage();
}

void Sampler::collectGarbage()
{
    const auto now = juce::Time::getMillisecondCounter();

    for (int i = retired.size(); --i >= 0;)
        if ((juce::int64) (now - (juce::uint32) retired.getReference (i).time) > 3000)
            retired.remove (i);
}

void Sampler::postTrigger (int pad, bool down, float velocity)
{
    if (pad < 0 || pad > numPads)
        return;

    const auto scope = fifo.write (1);

    if (scope.blockSize1 > 0)
        fifoData[scope.startIndex1] = { pad, down, velocity };
    else if (scope.blockSize2 > 0)
        fifoData[scope.startIndex2] = { pad, down, velocity };
}

//==============================================================================  audio thread

void Sampler::syncSample()
{
    const auto* now = active.load (std::memory_order_acquire);

    if (now != current)
    {
        for (auto& v : voices)
            v.active = false;

        current = now;
    }
}

Sampler::Voice* Sampler::findVoice()
{
    Voice* oldest = nullptr;

    for (auto& v : voices)
    {
        if (! v.active)
            return &v;

        if (oldest == nullptr || (v.releasing && ! oldest->releasing) || (v.releasing == oldest->releasing && v.age < oldest->age))
            oldest = &v;
    }

    return oldest;   // steal
}

void Sampler::releasePad (int pad)
{
    for (auto& v : voices)
        if (v.active && v.pad == pad)
            v.releasing = true;
}

void Sampler::handleTrigger (int pad, bool down, float velocity)
{
    if (pad < 0 || pad > numPads || current == nullptr)
        return;

    auto& p = pads[pad];

    if (! down)
    {
        if (p.mode.load() != (int) PadMode::hit)
            releasePad (pad);

        return;
    }

    if (! p.assigned.load())
        return;

    const int64_t total = current->numSamples();
    const int64_t start = juce::jlimit<int64_t> (0, total, p.start.load());
    const int64_t end   = juce::jlimit<int64_t> (0, total, p.end.load());

    if (end - start < 2)
        return;

    releasePad (pad);   // one voice per pad: re-triggering fades the old one out

    auto* v = findVoice();

    if (v == nullptr)
        return;

    const double ratio = (current->sampleRate / hostRate) * std::pow (2.0, (double) p.pitch.load() / 12.0) * tempoRatio.load();

    v->active = true;
    v->releasing = false;
    v->loop = p.mode.load() == (int) PadMode::loop;
    v->pad = pad;
    v->age = ++ageCounter;
    v->start = start;
    v->end = end;
    v->pos = (double) start;
    v->inc = ratio;
    v->gain = p.gain.load() * juce::jlimit (0.0f, 1.0f, velocity);
    v->env = 0.0f;
}

void Sampler::renderVoices (juce::AudioBuffer<float>& out, int startSample, int num)
{
    if (current == nullptr || num <= 0)
        return;

    const int64_t total = current->numSamples();
    const float* srcL = current->audio.getReadPointer (0);
    const float* srcR = current->audio.getReadPointer (current->audio.getNumChannels() > 1 ? 1 : 0);

    float* outL = out.getWritePointer (0, startSample);
    float* outR = out.getNumChannels() > 1 ? out.getWritePointer (1, startSample) : nullptr;

    const float master = masterGain.load();
    constexpr double tailSamples = 96.0;   // short fade at the end of a one-shot, avoids a click

    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        for (int i = 0; i < num; ++i)
        {
            if (v.releasing)
            {
                v.env -= releaseStep;

                if (v.env <= 0.0f)
                {
                    v.active = false;
                    break;
                }
            }
            else if (v.env < 1.0f)
            {
                v.env = juce::jmin (1.0f, v.env + attackStep);
            }

            if (v.pos >= (double) v.end)
            {
                if (v.loop)
                    v.pos -= (double) (v.end - v.start);
                else
                {
                    v.active = false;
                    break;
                }
            }

            const auto idx = (int64_t) v.pos;
            const auto next = juce::jmin (idx + 1, total - 1);
            const float frac = (float) (v.pos - (double) idx);

            float l = srcL[idx] + (srcL[next] - srcL[idx]) * frac;
            float r = srcR[idx] + (srcR[next] - srcR[idx]) * frac;

            float g = v.gain * v.env * master;

            if (! v.loop)
            {
                const double remaining = ((double) v.end - v.pos) / v.inc;

                if (remaining < tailSamples)
                    g *= (float) (remaining / tailSamples);
            }

            outL[i] += l * g;

            if (outR != nullptr)
                outR[i] += r * g;

            v.pos += v.inc;
        }
    }
}

void Sampler::schedule (int pad, bool down, float velocity, int samplePosition) noexcept
{
    if (schedCount < maxScheduled)
        sched[schedCount++] = { samplePosition, pad, down, velocity, 1 };
}

void Sampler::process (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi)
{
    out.clear();
    syncSample();

    const int numSamples = out.getNumSamples();

    // Every source of "play this pad now/then" goes into one small list, sorted by time, so the UI,
    // the host's MIDI and the step sequencer interleave sample-accurately. Fixed size: no allocation.
    constexpr int capacity = maxScheduled + 256;
    Event events[capacity];
    int n = 0;

    auto add = [&] (const Event& e) { if (n < capacity) events[n++] = e; };

    // Triggers from the UI take effect at the start of the block.
    {
        const int ready = fifo.getNumReady();

        if (ready > 0)
        {
            const auto scope = fifo.read (ready);

            for (int i = 0; i < scope.blockSize1; ++i)
            {
                const auto& t = fifoData[scope.startIndex1 + i];
                add ({ 0, t.pad, t.down, t.velocity, 0 });
            }

            for (int i = 0; i < scope.blockSize2; ++i)
            {
                const auto& t = fifoData[scope.startIndex2 + i];
                add ({ 0, t.pad, t.down, t.velocity, 0 });
            }
        }
    }

    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        const int t = juce::jlimit (0, numSamples, metadata.samplePosition);

        if (msg.isNoteOn())
            add ({ t, padFromNote (msg.getNoteNumber()), true, msg.getFloatVelocity(), 2 });
        else if (msg.isNoteOff())
            add ({ t, padFromNote (msg.getNoteNumber()), false, 0.0f, 2 });
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            add ({ t, releaseAllPad, false, 0.0f, 2 });
    }

    for (int i = 0; i < schedCount; ++i)
    {
        auto e = sched[i];
        e.pos = juce::jlimit (0, numSamples, e.pos);
        add (e);
    }

    schedCount = 0;

    // insertion sort by time (stable: UI, then MIDI, then sequencer for equal times)
    for (int i = 1; i < n; ++i)
    {
        const Event key = events[i];
        int j = i - 1;

        while (j >= 0 && (events[j].pos > key.pos || (events[j].pos == key.pos && events[j].order > key.order)))
        {
            events[j + 1] = events[j];
            --j;
        }

        events[j + 1] = key;
    }

    int pos = 0;

    for (int i = 0; i < n; ++i)
    {
        const auto& e = events[i];

        if (e.pos > pos)
        {
            renderVoices (out, pos, e.pos - pos);
            pos = e.pos;
        }

        if (e.pad == releaseAllPad)
        {
            for (int p = 0; p < numPads; ++p)
                releasePad (p);
        }
        else
        {
            handleTrigger (e.pad, e.down, e.velocity);
        }
    }

    if (pos < numSamples)
        renderVoices (out, pos, numSamples - pos);

    // Meters for the UI
    uint32_t mask = 0;
    const Voice* newest = nullptr;

    for (const auto& v : voices)
    {
        if (! v.active)
            continue;

        mask |= (1u << v.pad);

        if (newest == nullptr || v.age > newest->age)
            newest = &v;
    }

    playingMask.store (mask);
    playhead.store (newest != nullptr && current != nullptr && current->numSamples() > 0
                        ? (float) (newest->pos / (double) current->numSamples())
                        : -1.0f);
}

} // namespace sorato
