











#pragma once

#include <algorithm>
#include <cmath>

#include "InputConditioning.h"

namespace radiomic
{

struct PassThroughConfig
{
    bool monitoringEnabled = false;   
    bool masterMute = true;           
    bool globalBypass = false;        
    float masterGain = 1.0f;          
    float outputCeiling = 1.0f;       
    InputSelection input{};
};


inline constexpr float kMaxMasterGain = 8.0f;   
inline constexpr float kMaxOutputCeiling = 1.0f; 

struct BlockMeterResult
{
    float inPeak = 0.0f;
    float outPeak = 0.0f;
    double inSumSq = 0.0;   
    double outSumSq = 0.0;  
    int count = 0;          
};

[[nodiscard]] inline float clampFinite(float value, float lo, float hi) noexcept
{
    if (!std::isfinite(value))
        return 0.0f;
    return std::min(std::max(value, lo), hi);
}




inline BlockMeterResult renderMonoPassThrough(const float* const* inputChannelData,
                                              int numInputChannels,
                                              float* const* outputChannelData,
                                              int numOutputChannels,
                                              int numSamples,
                                              const PassThroughConfig& cfg) noexcept
{
    BlockMeterResult m;

    
    if (outputChannelData != nullptr && numOutputChannels > 0 && numSamples > 0)
    {
        for (int ch = 0; ch < numOutputChannels; ++ch)
        {
            float* out = outputChannelData[ch];
            if (out == nullptr)
                continue;
            for (int i = 0; i < numSamples; ++i)
                out[i] = 0.0f;
        }
    }

    if (numSamples <= 0)
        return m;  

    const bool emit = cfg.monitoringEnabled && !cfg.masterMute;
    const float gain = clampFinite(cfg.masterGain, 0.0f, kMaxMasterGain);
    const float ceiling = clampFinite(cfg.outputCeiling, 0.0f, kMaxOutputCeiling);

    for (int i = 0; i < numSamples; ++i)
    {
        const float inMono = extractMonoSample(inputChannelData, numInputChannels, i, cfg.input);

        m.inPeak = std::max(m.inPeak, std::fabs(inMono));
        m.inSumSq += static_cast<double>(inMono) * static_cast<double>(inMono);

        float y = 0.0f;
        if (emit)
        {
            y = clampFinite(inMono * gain, -ceiling, ceiling);
        }

        m.outPeak = std::max(m.outPeak, std::fabs(y));
        m.outSumSq += static_cast<double>(y) * static_cast<double>(y);

        if (outputChannelData != nullptr && numOutputChannels > 0)
        {
            for (int ch = 0; ch < numOutputChannels; ++ch)
            {
                float* out = outputChannelData[ch];
                if (out != nullptr)
                    out[i] = y;
            }
        }
    }

    m.count = numSamples;
    return m;
}

} 
