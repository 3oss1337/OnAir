









#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string_view>

#include "DspModule.h"

#include <juce_core/juce_core.h>

namespace radiomic::dsp
{

class DspProcessor
{
public:
    
    static constexpr int kNumStages = 6;

    enum class Stage : int
    {
        HPF = 0,
        Expander = 1,
        DeEsser = 2,
        EQ = 3,
        Compressor = 4,
        Limiter = 5
    };

    
    static constexpr std::array<std::string_view, kNumStages> kStageIds = {
        "hpf", "expander", "deesser", "eq", "compressor", "limiter"
    };

    
    static constexpr std::array<std::string_view, kNumStages> kStageNames = {
        "High-pass filter", "Downward expander", "De-esser",
        "Parametric EQ", "Compressor", "Limiter"
    };

    
    static constexpr std::string_view kProcessingOrder =
        "HPF -> Expander -> De-esser -> EQ -> Compressor -> Limiter";

    
    
    
    
    void prepare(const ProcessSpec& spec);
    void reset() noexcept;
    [[nodiscard]] bool isPrepared() const noexcept { return prepared_; }
    [[nodiscard]] ProcessSpec processSpec() const noexcept { return spec_; }
    [[nodiscard]] int latencySamples() const noexcept;

    
    
    
    
    void process(AudioBlock& block) noexcept;

    
    
    
    
    void setModule(Stage stage, std::unique_ptr<DspModule> module);
    [[nodiscard]] DspModule* module(Stage stage) noexcept;
    [[nodiscard]] const DspModule* module(Stage stage) const noexcept;

    
    void setStageEnabled(Stage stage, bool enabled) noexcept;
    [[nodiscard]] bool isStageEnabled(Stage stage) const noexcept;
    void setGlobalBypass(bool bypass) noexcept { globalBypass_.store(bypass, std::memory_order_relaxed); }
    [[nodiscard]] bool isGlobalBypass() const noexcept { return globalBypass_.load(std::memory_order_relaxed); }

    
    void setParameter(Stage stage, ParameterId id, float value) noexcept;
    [[nodiscard]] float getParameter(Stage stage, ParameterId id, float fallback = 0.0f) const noexcept;

    
    [[nodiscard]] static int stageIndex(Stage s) noexcept { return static_cast<int>(s); }

    [[nodiscard]] juce::String saveState() const;
    bool loadState(const juce::String& jsonText);

private:
    [[nodiscard]] static bool validStage(Stage s) noexcept
    {
        const int i = static_cast<int>(s);
        return i >= 0 && i < kNumStages;
    }

    std::array<std::unique_ptr<DspModule>, kNumStages> stages_{};
    ProcessSpec spec_{};
    std::atomic<bool> globalBypass_{false};
    bool prepared_ = false;
};

} 
