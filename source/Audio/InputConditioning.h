





#pragma once

#include <cmath>

namespace radiomic
{


struct InputSelection
{
    int inputChannel = 0;             
    bool mixAllInputsToMono = false;  
};


[[nodiscard]] inline float toFinite(float x) noexcept
{
    return std::isfinite(x) ? x : 0.0f;
}









[[nodiscard]] inline float extractMonoSample(const float* const* inputChannelData,
                                             int numInputChannels,
                                             int sampleIndex,
                                             const InputSelection& sel) noexcept
{
    if (inputChannelData == nullptr || numInputChannels <= 0)
        return 0.0f;

    if (sel.mixAllInputsToMono)
    {
        float sum = 0.0f;
        int count = 0;
        for (int ch = 0; ch < numInputChannels; ++ch)
        {
            const float* channel = inputChannelData[ch];
            if (channel == nullptr)
                continue;
            sum += toFinite(channel[sampleIndex]);
            ++count;
        }
        if (count == 0)
            return 0.0f;
        return toFinite(sum / static_cast<float>(count));
    }

    int ch = sel.inputChannel;
    if (ch < 0 || ch >= numInputChannels)
        ch = 0;  

    const float* channel = inputChannelData[ch];
    if (channel == nullptr)
        return 0.0f;

    return toFinite(channel[sampleIndex]);
}

} 
