// End-to-end check of the song flow through the real processor (no host, no web view):
// open a song -> suggested parts -> pick one -> pads -> back to the song -> save and restore the project.

#include "PluginProcessor.h"

#include <juce_events/juce_events.h>

#include <cstdio>
#include <functional>

using namespace sorato;

static int failures = 0;

#define CHECK(cond, ...)                                              \
    do {                                                              \
        if (! (cond)) { ++failures; std::printf ("FAIL  %s  (", #cond); std::printf (__VA_ARGS__); std::printf (")\n"); } \
        else          { std::printf ("ok    %s\n", #cond); }          \
    } while (0)

/** Runs the message loop (where the background results arrive) until `done` is true or time runs out. */
static bool waitFor (const std::function<bool()>& done, int timeoutMs = 60000)
{
    const auto start = juce::Time::getMillisecondCounter();

    while (! done())
    {
        if ((int) (juce::Time::getMillisecondCounter() - start) > timeoutMs)
            return false;

        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }

    return true;
}

static juce::var field (const juce::var& v, const char* name) { return v.getProperty (name, {}); }

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    {
        SoratoProcessor p;
        p.prepareToPlay (48000.0, 256);

        // 1. open a whole song
        p.loadDemoSong();
        CHECK (waitFor ([&] { return (bool) field (p.buildStateVar(), "loaded"); }), "song never loaded");

        auto s = p.buildStateVar();
        CHECK (field (s, "mode").toString() == "dig", "mode is %s", field (s, "mode").toString().toRawUTF8());
        CHECK (field (s, "hasSource"), "song should be kept as the source");
        CHECK (field (s, "candidates").size() >= 2, "candidates %d", (int) field (s, "candidates").size());
        CHECK ((double) field (s, "duration") > 60.0, "duration");
        CHECK (field (s, "peaks").size() == numPeakColumns * 2, "overview peaks");
        CHECK (! (bool) field (field (s, "pads")[0], "assigned"), "no pads before a part is chosen");

        // 2. hear a part (preview), then stop
        const auto best = field (s, "candidates")[0];
        const double start = (double) field (best, "start"), end = (double) field (best, "end");
        p.previewRegion (start, end);
        juce::AudioBuffer<float> out (2, 512);
        juce::MidiBuffer midi;
        float peak = 0.0f;

        for (int i = 0; i < 100; ++i)
        {
            midi.clear();
            p.processBlock (out, midi);
            peak = std::max (peak, out.getMagnitude (0, 512));
        }

        CHECK (peak > 0.05f, "preview should make sound, peak %.3f", peak);
        CHECK ((p.getSampler().getPlayingMask() & (1u << numPads)) != 0, "preview voice should be active");
        p.stopPreview();
        for (int i = 0; i < 20; ++i) { midi.clear(); p.processBlock (out, midi); }
        CHECK (p.getSampler().getPlayingMask() == 0, "preview should stop");

        // 3. choose it: it becomes chops on the pads
        p.pickRegion (start, end);
        CHECK (waitFor ([&] { return field (p.buildStateVar(), "mode").toString() == "chop"; }), "never switched to chop mode");
        s = p.buildStateVar();

        int assigned = 0;
        for (int i = 0; i < numPads; ++i)
            if ((bool) field (field (s, "pads")[i], "assigned")) ++assigned;

        CHECK (assigned >= 3, "assigned pads %d", assigned);
        CHECK (std::abs ((double) field (s, "duration") - (end - start)) < 0.01, "duration of the chosen part");
        CHECK (field (s, "hasSource"), "song should still be available");
        CHECK (std::abs ((double) field (s, "regionStart") - start) < 0.01, "region start");

        // play a pad through MIDI
        midi.clear();
        midi.addEvent (juce::MidiMessage::noteOn (1, firstPadNote, (juce::uint8) 120), 0);
        float padPeak = 0.0f;

        for (int i = 0; i < 40; ++i)
        {
            p.processBlock (out, midi);
            midi.clear();
            padPeak = std::max (padPeak, out.getMagnitude (0, 512));
        }

        CHECK (padPeak > 0.02f, "pad 1 should sound, peak %.3f", padPeak);

        // 3b. the loop: write a pattern, hear it on Sorato's own clock, undo it, redo it, export it
        auto makePattern = [] (bool filled)
        {
            juce::Array<juce::var> rows;

            for (int pad = 0; pad < numPads; ++pad)
            {
                juce::Array<juce::var> row;

                for (int s = 0; s < 16; ++s)
                    row.add ((filled && pad < 2 && s % 4 == (pad == 0 ? 0 : 2)) ? 1 : 0);

                rows.add (row);
            }

            auto* o = new juce::DynamicObject();
            o->setProperty ("steps", 16);
            o->setProperty ("swing", 0.0);
            o->setProperty ("pattern", rows);
            return juce::var (o);
        };

        p.setSequence (makePattern (true));
        CHECK ((int) field (p.buildStateVar(), "seq")["pattern"][0][0] == 1, "step 0 of pad 1 should be on");
        CHECK ((int) field (p.buildStateVar(), "seq")["pattern"][1][2] == 1, "step 2 of pad 2 should be on");
        CHECK ((bool) field (p.buildStateVar(), "canUndo"), "a pattern edit should be undoable");

        p.setSeqPlaying (true);
        float loopPeak = 0.0f;

        for (int i = 0; i < 400; ++i)
        {
            midi.clear();
            p.processBlock (out, midi);
            loopPeak = std::max (loopPeak, out.getMagnitude (0, 512));
        }

        CHECK (loopPeak > 0.02f, "the loop should sound on Sorato's clock, peak %.3f", loopPeak);
        CHECK (p.isSequencerRunning(), "sequencer should be running");
        p.setSeqPlaying (false);
        for (int i = 0; i < 40; ++i) { midi.clear(); p.processBlock (out, midi); }
        CHECK (! p.isSequencerRunning(), "sequencer should have stopped");

        p.undo();
        CHECK ((int) field (p.buildStateVar(), "seq")["pattern"][0][0] == 0, "undo should remove the pattern");
        p.redo();
        CHECK ((int) field (p.buildStateVar(), "seq")["pattern"][0][0] == 1, "redo should bring it back");

        const auto exported = p.exportNow (juce::var());
        CHECK ((bool) field (exported, "ok"), "export failed: %s", field (exported, "error").toString().toRawUTF8());
        CHECK ((int) field (exported, "files").size() >= assigned + 2, "exported files %d", (int) field (exported, "files").size());
        juce::File (field (exported, "folder").toString()).deleteRecursively();

        // 4. save the project and restore it into a fresh plugin
        juce::MemoryBlock saved;
        p.getStateInformation (saved);
        CHECK (saved.getSize() > 50, "state size %d", (int) saved.getSize());

        SoratoProcessor q;
        q.prepareToPlay (48000.0, 256);
        q.setStateInformation (saved.getData(), (int) saved.getSize());
        CHECK (waitFor ([&] { auto v = q.buildStateVar(); return (bool) field (v, "loaded") && ! (bool) field (v, "busy"); }), "restore never finished");

        const auto r = q.buildStateVar();
        CHECK (field (r, "mode").toString() == "chop", "restored mode %s", field (r, "mode").toString().toRawUTF8());
        CHECK (std::abs ((double) field (r, "regionStart") - start) < 0.01, "restored region start");
        CHECK (field (r, "chops").size() == field (s, "chops").size(), "restored chops %d vs %d", (int) field (r, "chops").size(), (int) field (s, "chops").size());
        CHECK (field (r, "candidates").size() >= 2, "restored suggestions");
        CHECK ((int) field (r, "seq")["pattern"][0][0] == 1 && (int) field (r, "seq")["pattern"][1][2] == 1, "the loop pattern should be saved with the project");

        // 5. back to the song
        q.backToSong();
        auto b = q.buildStateVar();
        CHECK (field (b, "mode").toString() == "dig", "back to dig mode");
        CHECK ((double) field (b, "duration") > 60.0, "song duration back");

        // 6. a short sound goes straight to chops
        q.loadDemoLoop();
        CHECK (waitFor ([&] { auto v = q.buildStateVar(); return (bool) field (v, "loaded") && field (v, "mode").toString() == "chop" && ! (bool) field (v, "hasSource"); }), "loop never loaded");

        // 7. a file that is not audio fails with a readable message
        const auto bad = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sorato_not_audio.txt");
        bad.replaceWithText ("hello");
        q.loadFile (bad);
        CHECK (waitFor ([&] { return field (q.buildStateVar(), "error").toString().isNotEmpty(); }), "no error message for a bad file");
        std::printf ("error text: %s\n", field (q.buildStateVar(), "error").toString().toRawUTF8());
        bad.deleteFile();
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL GOOD" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
