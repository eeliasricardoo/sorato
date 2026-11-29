#pragma once

#include "Common.h"

namespace sorato
{

constexpr double maxSampleSeconds = 600.0;   // 10 minutes: longer files need the "pick a part" step (not built yet)

/** Reads WAV/MP3/FLAC/AIFF/OGG into a stereo buffer. Returns nullptr and fills `error` on failure. Background thread. */
SampleData::Ptr loadSampleFile (const juce::File& file, juce::String& error);

/** A synthesised two-bar drum loop at 92 BPM, so there is always something to try. */
SampleData::Ptr makeDemoLoop();

} // namespace sorato
