










#pragma once

#include <atomic>
#include <cmath>

namespace radiomic::dsp
{

class SmoothedValue
{
public:
    SmoothedValue() = default;

    
    
    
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
            coeff_ = 0.0f;  
        }
        else
        {
            
            coeff_ = static_cast<float>(1.0 - std::exp(-1.0 / rampSamples));
            if (!(coeff_ > 0.0f && coeff_ <= 1.0f))
                coeff_ = 0.0f;
        }
    }

    
    void setTarget(float target) noexcept
    {
        if (std::isfinite(target))
            target_.store(target, std::memory_order_relaxed);
    }

    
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
                current_ = t;  
        }
        return current_;
    }

    
    void getNextBlock(float* out, int numSamples) noexcept
    {
        if (out == nullptr || numSamples <= 0)
            return;
        for (int i = 0; i < numSamples; ++i)
            out[i] = getNext();
    }

    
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

} 
