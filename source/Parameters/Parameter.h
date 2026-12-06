// Phase 2 — Parameter model (docs/architecture.md §7; plan §5).
// Stable string id, display name, unit, range, step/skew, default,
// validation. Invalid values are clamped or rejected before DSP.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace radiomic::parameters
{

inline constexpr int kParameterSchemaVersion = 1;

struct ParameterDef
{
    std::string id;            // stable, automation-ready (e.g. "hpf.cutoff")
    std::string name;          // display name
    std::string unit;          // e.g. "Hz", "dB", "ms", "ratio", ""
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultValue = 0.0f;
    float step = 0.0f;         // 0 = continuous
    float skew = 1.0f;         // 1 = linear; reserved for skewed ranges
    bool automatable = true;

    [[nodiscard]] float clamp(float value) const noexcept
    {
        if (!std::isfinite(value))
            return defaultValue;  // reject non-finite -> default
        if (maxValue < minValue)
            return value;
        return std::min(std::max(value, minValue), maxValue);
    }

    [[nodiscard]] bool isValid(float value) const noexcept
    {
        return std::isfinite(value) && value >= minValue && value <= maxValue;
    }
};

struct ParameterValue
{
    std::string id;
    float value = 0.0f;
};

} // namespace radiomic::parameters
