#pragma once

#include "Common.h"

namespace sorato
{

constexpr double maxSampleSeconds = 600.0;   // 10 minutes: longer files need the "pick a part" step (not built yet)

/** Reads WAV/MP3/FLAC/AIFF/OGG into a stereo buffer. Returns nullptr and fills `error` on failure. Background thread. */
SampleData::Ptr loadSampleFile (const juce::File& file, juce::String& error);

/** A synthesised two-bar drum loop at 92 BPM, so there is always something to try. */
SampleData::Ptr makeDemoLoop();

/** A synthesised ~70 s "song" at 92 BPM: sparse intro, two different loops, a break, an outro.
    Used to try the "find the best parts" flow without a file. */
SampleData::Ptr makeDemoSong();

/** Copies the part between two times into a new sample (keeps the path, so it can be reloaded). */
SampleData::Ptr trimSample (const SampleData& source, double startSeconds, double endSeconds);

} // namespace sorato
