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

    for (int i = 0; i < numPads; ++i)
    {
        rendered[i].store (nullptr, std::memory_order_release);

        if (renderedOwner[i] != nullptr)
            retired.add (Retired { renderedOwner[i], (juce::int64) juce::Time::getMillisecondCounter() });

        renderedOwner[i] = nullptr;
    }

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

bool Sampler::needsRender (int pad, int64_t& start, int64_t& end, double& speedPercent, double& semitones) const
{
    if (pad < 0 || pad >= numPads || owner == nullptr)
        return false;

    const auto& p = pads[pad];

    if (! p.assigned.load())
        return false;

    const int64_t total = owner->numSamples();
    start = juce::jlimit<int64_t> (0, total, p.start.load());
    end   = juce::jlimit<int64_t> (0, total, p.end.load());
    speedPercent = (double) p.timePct.load();
    semitones = (double) (p.keyShift.load() + globalKey.load());

    if (end - start < 64 || (std::abs (speedPercent - 100.0) < 0.5 && semitones == 0.0))
        return false;

    const auto* r = rendered[pad].load (std::memory_order_acquire);
    return ! (r != nullptr && r->renderStart == start && r->renderEnd == end && std::abs ((double) r->renderTime - speedPercent) < 0.01 && (double) r->renderKey == semitones);
}

void Sampler::setRendered (int pad, SampleData::Ptr data)
{
    if (pad < 0 || pad >= numPads)
        return;

    if (renderedOwner[pad] != nullptr)
        retired.add (Retired { renderedOwner[pad], (juce::int64) juce::Time::getMillisecondCounter() });

    renderedOwner[pad] = std::move (data);
    rendered[pad].store (renderedOwner[pad].get(), std::memory_order_release);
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

    for (auto& v : voices)
        if (v.active && v.src != current && (v.pad < 0 || v.pad >= numPads || v.src != rendered[v.pad].load (std::memory_order_acquire)))
            v.active = false;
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
    int64_t start = juce::jlimit<int64_t> (0, total, p.start.load());
    int64_t end   = juce::jlimit<int64_t> (0, total, p.end.load());

    if (end - start < 2)
        return;

    const SampleData* src = current;

    if (pad < numPads)
    {
        const double speed = (double) p.timePct.load();
        const double semis = (double) (p.keyShift.load() + globalKey.load());
        const auto* r = rendered[pad].load (std::memory_order_acquire);

        if (r != nullptr && r->renderStart == start && r->renderEnd == end && std::abs ((double) r->renderTime - speed) < 0.01 && (double) r->renderKey == semis)
        {
            src = r;
            start = 0;
            end = r->numSamples();
        }
    }

    if (mono.load() && pad != numPads)
    {
        for (int q = 0; q < numPads; ++q)
            releasePad (q);
    }
    else
    {
        releasePad (pad);   // one voice per pad: re-triggering fades the old one out
    }

    auto* v = findVoice();

    if (v == nullptr)
        return;

    const double ratio = (src->sampleRate / hostRate) * std::pow (2.0, (double) p.pitch.load() / 12.0) * tempoRatio.load();

    v->active = true;
    v->releasing = false;
    v->src = src;
    v->loop = p.mode.load() == (int) PadMode::loop;
    v->pad = pad;
    v->age = ++ageCounter;
    v->start = start;
    v->end = end;
    v->pos = 0.0;
    v->reverse = p.reverse.load();
    v->inc = ratio;
    v->gain = p.gain.load() * juce::jlimit (0.0f, 1.0f, velocity);
    v->env = 0.0f;
    v->atkStep = (float) (1.0 / (juce::jmax (0.5, (double) p.attackMs.load()) * 0.001 * hostRate));
    v->relStep = (float) (1.0 / (juce::jmax (1.0, (double) p.releaseMs.load()) * 0.001 * hostRate));

    // one-knob filter: left of centre = low-pass, right = high-pass (TPT state-variable filter)
    const float f = juce::jlimit (-1.0f, 1.0f, p.filter.load());
    v->ic1[0] = v->ic1[1] = v->ic2[0] = v->ic2[1] = 0.0f;
    v->fmode = f < -0.02f ? 1 : (f > 0.02f ? 2 : 0);

    if (v->fmode != 0)
    {
        const double t = std::abs ((double) f);
        const double cutoff = v->fmode == 1 ? 20000.0 * std::pow (0.01, t) : 20.0 * std::pow (200.0, t);
        const double g = std::tan (juce::MathConstants<double>::pi * juce::jmin (cutoff, hostRate * 0.45) / hostRate);
        const double k = 1.2;
        v->fk = (float) k;
        v->fa1 = (float) (1.0 / (1.0 + g * (g + k)));
        v->fa2 = (float) (g * v->fa1);
        v->fa3 = (float) (g * v->fa2);
    }
}

void Sampler::renderVoices (juce::AudioBuffer<float>& out, int startSample, int num)
{
    if (current == nullptr || num <= 0)
        return;

    float* outL = out.getWritePointer (0, startSample);
    float* outR = out.getNumChannels() > 1 ? out.getWritePointer (1, startSample) : nullptr;

    const float master = masterGain.load();
    constexpr double tailSamples = 96.0;   // short fade at the end of a one-shot, avoids a click

    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        const int64_t total = v.src->numSamples();
        const float* srcL = v.src->audio.getReadPointer (0);
        const float* srcR = v.src->audio.getReadPointer (v.src->audio.getNumChannels() > 1 ? 1 : 0);

        for (int i = 0; i < num; ++i)
        {
            if (v.releasing)
            {
                v.env -= v.relStep;

                if (v.env <= 0.0f)
                {
                    v.active = false;
                    break;
                }
            }
            else if (v.env < 1.0f)
            {
                v.env = juce::jmin (1.0f, v.env + v.atkStep);
            }

            const double len = (double) (v.end - v.start);

            if (v.pos >= len)
            {
                if (v.loop)
                    v.pos -= len;
                else
                {
                    v.active = false;
                    break;
                }
            }

            const double absPos = v.reverse ? (double) (v.end - 1) - v.pos : (double) v.start + v.pos;
            const auto idx = juce::jmax<int64_t> (0, (int64_t) absPos);
            const auto next = juce::jmin (idx + 1, total - 1);
            const float frac = (float) (absPos - (double) idx);

            float l = srcL[idx] + (srcL[next] - srcL[idx]) * frac;
            float r = srcR[idx] + (srcR[next] - srcR[idx]) * frac;

            if (v.fmode != 0)
            {
                float in[2] = { l, r };

                for (int c = 0; c < 2; ++c)
                {
                    const float v3 = in[c] - v.ic2[c];
                    const float v1 = v.fa1 * v.ic1[c] + v.fa2 * v3;
                    const float v2 = v.ic2[c] + v.fa2 * v.ic1[c] + v.fa3 * v3;
                    v.ic1[c] = 2.0f * v1 - v.ic1[c];
                    v.ic2[c] = 2.0f * v2 - v.ic2[c];
                    in[c] = v.fmode == 1 ? v2 : in[c] - v.fk * v1 - v2;
                }

                l = in[0];
                r = in[1];
            }

            float g = v.gain * v.env * master;

            if (! v.loop)
            {
                const double remaining = (len - v.pos) / v.inc;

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
