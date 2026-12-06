// Phase 1 — Input conditioning (architecture §4: "channel selection, mono
// conversion, finite-value guard").
//
// Real-time safe: noexcept, no allocation, no locks, no I/O, no exceptions.
// Kept independent of any DSP module and of JUCE so it is trivially testable.

#pragma once

#include <cmath>

namespace radiomic
{

// Which physical input channel(s) feed the mono microphone path.
struct InputSelection
{
    int inputChannel = 0;             // 0-based channel index; ignored if mixAllInputsToMono
    bool mixAllInputsToMono = false;  // average all available channels
};

// Map a non-finite sample (NaN / ±Inf) to silence. Real-time safe.
[[nodiscard]] inline float toFinite(float x) noexcept
{
    return std::isfinite(x) ? x : 0.0f;
}

// Extract one mono sample from `sampleIndex` across `numInputChannels`.
//
// - Null channel pointers (channels not opened) are treated as silence.
// - `sampleIndex` outside [0, numSamples) is the caller's responsibility;
//   this function only reads channel `sampleIndex`. Caller guarantees validity.
// - Channel selection: `inputChannel` if in range, else fall back to channel 0.
// - `mixAllInputsToMono`: average all non-null channels (equal weight).
// - Finite-value guard applied to the result.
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
        ch = 0;  // safe fallback; never out-of-bounds

    const float* channel = inputChannelData[ch];
    if (channel == nullptr)
        return 0.0f;

    return toFinite(channel[sampleIndex]);
}

} // namespace radiomic
