// Phase 2 — Finite-value + denormal safeguards (docs/architecture.md §6;
// plan §5 "Add finite-value and denormal safeguards"). Real-time safe.
//
// Portable: flush subnormal outputs + sanitize non-finite. (FTZ/DAZ CPU flags
// are not set here — not portable across toolchains; software flush is used.)

#pragma once

#include <cmath>
#include <cstddef>

namespace radiomic::dsp
{

// Smallest normal positive float (~1.17549435e-38). Values with smaller
// magnitude (subnormals) or zero are flushed to 0 to avoid denormal slowdown.
inline constexpr float kDenormalThreshold = 1.17549435e-38f;

[[nodiscard]] inline bool isFinite(float x) noexcept { return std::isfinite(x); }

// NaN / ±Inf -> 0.0f. Real-time safe.
[[nodiscard]] inline float sanitize(float x) noexcept { return std::isfinite(x) ? x : 0.0f; }

// Flush denormals (subnormals) to 0; sanitize non-finite. Real-time safe.
[[nodiscard]] inline float flushDenormal(float x) noexcept
{
    if (!std::isfinite(x))
        return 0.0f;
    if (x != 0.0f && std::fabs(x) < kDenormalThreshold)
        return 0.0f;
    return x;
}

// Combined: sanitize + flush denormal. Real-time safe.
[[nodiscard]] inline float sanitizeSample(float x) noexcept { return flushDenormal(sanitize(x)); }

// Sanitize a block in place; no allocation; noexcept.
inline void sanitizeBlock(float* samples, int numSamples) noexcept
{
    if (samples == nullptr || numSamples <= 0)
        return;
    for (int i = 0; i < numSamples; ++i)
        samples[i] = sanitizeSample(samples[i]);
}

} // namespace radiomic::dsp
