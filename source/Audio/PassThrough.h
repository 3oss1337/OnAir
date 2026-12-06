// Phase 1 — Minimal real-time-safe pass-through rendering.
//
// No DSP chain yet (that is Phase 2+). When monitoring is explicitly enabled
// and not muted, the conditioned mono input is copied to all active output
// channels; otherwise outputs are silenced. Conservative output ceiling +
// finite-value guard; non-destructive; no allocation; noexcept.
//
// `globalBypass` plumbing is accepted now; with no DSP stages it currently
// does not change output (documented Phase 1 limitation).
//
// Pure function: no JUCE dependency, fully unit-testable. Used by AudioEngine.

#pragma once

#include <algorithm>
#include <cmath>

#include "InputConditioning.h"

namespace radiomic
{

struct PassThroughConfig
{
    bool monitoringEnabled = false;   // no output monitoring unless explicitly enabled
    bool masterMute = true;           // safe default; user must unmute (architecture §9)
    bool globalBypass = false;        // plumbing (no DSP in Phase 1)
    float masterGain = 1.0f;          // clamped to [0, kMaxMasterGain]
    float outputCeiling = 1.0f;       // conservative ceiling; clamped to [0, kMaxCeiling]
    InputSelection input{};
};

// Upper bounds for safety validation (clamped; never negative gain/ceiling).
inline constexpr float kMaxMasterGain = 8.0f;   // +18 dB headroom cap
inline constexpr float kMaxOutputCeiling = 1.0f; // Phase 1 hard safe ceiling; limiter is Phase 8

struct BlockMeterResult
{
    float inPeak = 0.0f;
    float outPeak = 0.0f;
    double inSumSq = 0.0;   // sum of squares of mono input samples
    double outSumSq = 0.0;  // sum of squares of mono output samples (pre-duplication)
    int count = 0;          // number of samples counted
};

[[nodiscard]] inline float clampFinite(float value, float lo, float hi) noexcept
{
    if (!std::isfinite(value))
        return 0.0f;
    return std::min(std::max(value, lo), hi);
}

// Render one block. Clears all active outputs first (never leaves garbage),
// then conditionally writes mono to every non-null output channel.
// Handles numSamples <= 0 and null pointers safely. noexcept; no allocation.
inline BlockMeterResult renderMonoPassThrough(const float* const* inputChannelData,
                                              int numInputChannels,
                                              float* const* outputChannelData,
                                              int numOutputChannels,
                                              int numSamples,
                                              const PassThroughConfig& cfg) noexcept
{
    BlockMeterResult m;

    // 1) Clear outputs (silence) — output buffer contents are undefined on entry.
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
        return m;  // zero-length block: nothing to do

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

} // namespace radiomic
