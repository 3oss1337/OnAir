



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
    std::string id;            
    std::string name;          
    std::string unit;          
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultValue = 0.0f;
    float step = 0.0f;         
    float skew = 1.0f;         
    bool automatable = true;

    [[nodiscard]] float clamp(float value) const noexcept
    {
        if (!std::isfinite(value))
            return defaultValue;  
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

} 
