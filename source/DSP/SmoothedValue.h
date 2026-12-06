// Phase 2 — Smoothing utility for continuous parameter changes
// (docs/architecture.md §5.3/§5.6 "Smooth parameter changes to avoid zipper
// noise and clicks"; §6 "Smooth parameters that can change during playback";
// plan §5). Real-time safe: no allocation; noexcept.
//
// One-pole smoothing toward a target. `setTarget` from any thread (target is
// atomic); `getNext` consumes on the audio thread. `setImmediate` snaps.
// Used by DSP modules in later phases. NOT applied here (Phase 2 framework).
//
// Non-finite targets are rejected (keep previous). 

#pragma once

#include <atomic>
#include <cmath>

namespace radiomic::dsp
{

class SmoothedValue
{
public:
    SmoothedValue() = default;

    // Reset current + target to `value`; no allocation. `sampleRate` +
    // `rampMilliseconds` set smoothing coefficient. Not noexcept-critical
    // but written to be safe. Called off audio thread / prepare.
    void reset(float value, double sampleRate, double rampMilliseconds = 20.0) noexcept
    {
        const float v = std::isfinite(value) ? value : 0.0f;
        current_ = v;
        target_.store(v, std::memory_order_relaxed);
        setRamp(sampleRate, rampMilliseconds);
    }

    void setRamp(double sampleRate, double rampMilliseconds) noexcept
    {
        const double rampSamples = (sampleRate > 0.0 ? sampleRate : 48000.0) * (rampMilliseconds / 1000.0);
        if (rampSamples <= 1.0)
        {
            coeff_ = 0.0f;  // snap immediately
        }
        else
        {
            // one-pole: approach target in ~rampSamples. coeff in (0,1).
            coeff_ = static_cast<float>(1.0 - std::exp(-1.0 / rampSamples));
            if (!(coeff_ > 0.0f && coeff_ <= 1.0f))
                coeff_ = 0.0f;
        }
    }

    // Set target. Non-finite rejected. Thread-safe (atomic). noexcept.
    void setTarget(float target) noexcept
    {
        if (std::isfinite(target))
            target_.store(target, std::memory_order_relaxed);
    }

    // Snap current to target (no ramp). noexcept.
    void setImmediate(float value) noexcept
    {
        const float v = std::isfinite(value) ? value : current_;
        current_ = v;
        target_.store(v, std::memory_order_relaxed);
    }

    [[nodiscard]] float target() const noexcept { return target_.load(std::memory_order_relaxed); }
    [[nodiscard]] float current() const noexcept { return current_; }
    [[nodiscard]] bool isSmoothing() const noexcept
    {
        return std::fabs(current_ - target_.load(std::memory_order_relaxed)) > 1e-4f && coeff_ > 0.0f;
    }

    // Advance one sample toward target; return new current. noexcept.
    [[nodiscard]] float getNext() noexcept
    {
        const float t = target_.load(std::memory_order_relaxed);
        if (coeff_ <= 0.0f)
        {
            current_ = t;
        }
        else
        {
            current_ += (t - current_) * coeff_;
            if (std::fabs(current_ - t) < 1e-7f)
                current_ = t;
            if (!std::isfinite(current_))
                current_ = t;  // safe fallback
        }
        return current_;
    }

    // Fill `numSamples` with smoothed values into `out` (no alloc). noexcept.
    void getNextBlock(float* out, int numSamples) noexcept
    {
        if (out == nullptr || numSamples <= 0)
            return;
        for (int i = 0; i < numSamples; ++i)
            out[i] = getNext();
    }

    // Jump over `n` samples toward target (advance smoothing without output). noexcept.
    void skip(int n) noexcept
    {
        for (int i = 0; i < n; ++i)
            (void) getNext();
    }

private:
    float current_ = 0.0f;
    std::atomic<float> target_{0.0f};
    float coeff_ = 0.0f;
};

} // namespace radiomic::dsp
