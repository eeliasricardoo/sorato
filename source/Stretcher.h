#pragma once

#include "Common.h"

namespace sorato
{

/** Smallest and largest change that still sounds acceptable. Outside this range tempo sync falls back to the nearest value. */
constexpr double minStretchFactor = 0.5;
constexpr double maxStretchFactor = 2.0;

/** Changes the length of a sound without changing its pitch. `factor` = new length / old length
    (0.8 makes it shorter and faster). Heavy for long sounds: background thread. Returns nullptr if the input is empty. */
SampleData::Ptr stretchSample (const SampleData& source, double factor);

} // namespace sorato
