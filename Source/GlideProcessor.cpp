#include "GlideProcessor.h"
#include <cmath>
#include <algorithm>

void GlideProcessor::prepare(double sr)
{
    sampleRate   = static_cast<float>(sr);
    currentValue = 0.0f;
    targetValue  = 0.0f;
}

void GlideProcessor::reset(float value) noexcept
{
    currentValue = value;
    targetValue  = value;
}

float GlideProcessor::process(float newTarget, int numSamples) noexcept
{
    targetValue = newTarget;

    if (steppedMode || glideTimeMs <= 0.0f)
    {
        currentValue = targetValue;
        return currentValue;
    }

    if (currentValue == targetValue)
        return currentValue;

    // How many samples does the full glide take?
    float samplesForGlide = glideTimeMs * 0.001f * sampleRate;
    if (samplesForGlide < 1.0f)
    {
        currentValue = targetValue;
        return currentValue;
    }

    float totalDelta   = targetValue - currentValue;
    float advance      = totalDelta / samplesForGlide * static_cast<float>(numSamples);

    // Don't overshoot
    if (std::abs(advance) >= std::abs(totalDelta))
        currentValue = targetValue;
    else
        currentValue += advance;

    return currentValue;
}
