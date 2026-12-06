





#pragma once

#include <cmath>
#include <cstddef>

namespace radiomic::dsp
{



inline constexpr float kDenormalThreshold = 1.17549435e-38f;

[[nodiscard]] inline bool isFinite(float x) noexcept { return std::isfinite(x); }


[[nodiscard]] inline float sanitize(float x) noexcept { return std::isfinite(x) ? x : 0.0f; }


[[nodiscard]] inline float flushDenormal(float x) noexcept
{
    if (!std::isfinite(x))
        return 0.0f;
    if (x != 0.0f && std::fabs(x) < kDenormalThreshold)
        return 0.0f;
    return x;
}


[[nodiscard]] inline float sanitizeSample(float x) noexcept { return flushDenormal(sanitize(x)); }


inline void sanitizeBlock(float* samples, int numSamples) noexcept
{
    if (samples == nullptr || numSamples <= 0)
        return;
    for (int i = 0; i < numSamples; ++i)
        samples[i] = sanitizeSample(samples[i]);
}

} 
