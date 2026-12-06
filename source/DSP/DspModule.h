

















#pragma once

#include <atomic>
#include <cstddef>
#include <span>
#include <string_view>

#include "Parameters/Parameter.h"

namespace radiomic::dsp
{



using ParameterId = std::string_view;

struct ProcessSpec
{
    double sampleRate = 48000.0;  
    int maxBlockSize = 0;         
    int numChannels = 1;          
};



struct AudioBlock
{
    float* samples = nullptr;  
    int numSamples = 0;

    [[nodiscard]] bool empty() const noexcept { return samples == nullptr || numSamples <= 0; }
};

class DspModule
{
public:
    virtual ~DspModule() = default;

    
    
    
    
    virtual void prepare(const ProcessSpec& spec) = 0;

    
    virtual void reset() noexcept = 0;

    
    
    virtual void process(AudioBlock& block) noexcept = 0;

    
    
    virtual void setParameter(ParameterId id, float value) noexcept = 0;

    
    
    [[nodiscard]] virtual std::string_view moduleId() const noexcept = 0;

    [[nodiscard]] virtual std::span<const parameters::ParameterDef> parameters() const noexcept { return {}; }

    
    [[nodiscard]] virtual float gainReductionDb() const noexcept { return 0.0f; }

    [[nodiscard]] virtual int latencySamples() const noexcept { return 0; }

    [[nodiscard]] virtual float getParameter(ParameterId id, float fallback = 0.0f) const noexcept
    {
        (void) id;
        return fallback;
    }

    
    
    void setEnabled(bool enabled) noexcept { enabled_.store(enabled, std::memory_order_relaxed); }
    [[nodiscard]] bool isEnabled() const noexcept { return enabled_.load(std::memory_order_relaxed); }

    
    void setBypass(bool bypass) noexcept { setEnabled(!bypass); }
    [[nodiscard]] bool isBypassed() const noexcept { return !isEnabled(); }

private:
    std::atomic<bool> enabled_{true};
};

} 
