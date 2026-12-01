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

/** A good place in a long song to take a sample from: a bar-aligned loop of 2 or 4 bars. */
struct Candidate
{
    double start = 0.0, end = 0.0;   // seconds
    float  score = 0.0f;             // 0..1, higher = better
    int    bars  = 4;
    std::vector<juce::String> tags;  // e.g. "Steady loop", "Strong groove"
};

/** Songs longer than this are treated as "digging" material: Sorato proposes parts instead of chopping it all. */
constexpr double songThresholdSeconds = 20.0;

/** Number of columns the waveform overview is reduced to. */
constexpr int numPeakColumns = 1600;

/** Heavy: run on a background thread. */
AnalysisResult analyse (const SampleData& sample, const AnalysisSettings& settings);

/** Only the chop points (used when the user asks for a re-chop). */
std::vector<double> findChops (const SampleData& sample, const AnalysisSettings& settings, double* bpmOut = nullptr, double* bpmConfidenceOut = nullptr);

std::vector<float> computePeaks (const SampleData& sample, int columns);

/** Finds the best bar-aligned loops in a song (steady tempo assumed). Heavy: background thread. */
std::vector<Candidate> findCandidates (const SampleData& sample, int maxCandidates, double* bpmOut = nullptr);

/** Musical key of a sound: tonic 0..11 (C = 0), major/minor, and how sure we are (0..1). tonic < 0 = unknown. */
struct KeyResult
{
    int   tonic = -1;
    bool  minor = false;
    float confidence = 0.0f;
};

/** Chromagram + Krumhansl key profiles. Analyses up to the first 90 s. Background thread. */
KeyResult detectKey (const SampleData& sample);

} // namespace sorato
