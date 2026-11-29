#pragma once

#include "Common.h"

#include <vector>

namespace sorato
{

struct AnalysisSettings
{
    int   maxChops    = 8;       // 1..numPads
    float sensitivity = 0.5f;    // 0 = only the strongest hits, 1 = many small ones
};

struct AnalysisResult
{
    std::vector<float>  peaks;   // [min0, max0, min1, max1, ...] normalised to -1..1, for drawing
    std::vector<double> chops;   // start of each chop in seconds, always starts with 0
    double bpm = 0.0;
    double bpmConfidence = 0.0;  // 0..1
};

/** Number of columns the waveform overview is reduced to. */
constexpr int numPeakColumns = 1600;

/** Heavy: run on a background thread. */
AnalysisResult analyse (const SampleData& sample, const AnalysisSettings& settings);

/** Only the chop points (used when the user asks for a re-chop). */
std::vector<double> findChops (const SampleData& sample, const AnalysisSettings& settings, double* bpmOut = nullptr, double* bpmConfidenceOut = nullptr);

std::vector<float> computePeaks (const SampleData& sample, int columns);

} // namespace sorato
