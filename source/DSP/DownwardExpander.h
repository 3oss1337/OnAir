#pragma once

#include <array>

#include <atomic>
#include <string_view>

#include "Denormal.h"
#include "DspModule.h"

namespace radiomic::dsp
{

class DownwardExpander final : public DspModule
{
public:
    static constexpr ParameterId kParamThreshold = "expander.threshold";
    static constexpr ParameterId kParamRatio = "expander.ratio";
    static constexpr ParameterId kParamAttack = "expander.attack";
    static constexpr ParameterId kParamRelease = "expander.release";
    static constexpr ParameterId kParamRange = "expander.range";

    static constexpr float kMinThresholdDb = -80.0f;
    static constexpr float kMaxThresholdDb = 0.0f;
    static constexpr float kDefaultThresholdDb = -45.0f;
    static constexpr float kMinRatio = 1.0f;
    static constexpr float kMaxRatio = 20.0f;
    static constexpr float kDefaultRatio = 2.0f;
    static constexpr float kMinAttackMs = 0.1f;
    static constexpr float kMaxAttackMs = 200.0f;
    static constexpr float kDefaultAttackMs = 5.0f;
    static constexpr float kMinReleaseMs = 1.0f;
    static constexpr float kMaxReleaseMs = 2000.0f;
    static constexpr float kDefaultReleaseMs = 50.0f;
    static constexpr float kMinRangeDb = 0.0f;
    static constexpr float kMaxRangeDb = 60.0f;
    static constexpr float kDefaultRangeDb = 12.0f;
    static constexpr float kSilenceDb = -120.0f;
    static constexpr float kMinLinear = 1e-9f;

    DownwardExpander() = default;
    ~DownwardExpander() override = default;

    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void process(AudioBlock& block) noexcept override;
    void setParameter(ParameterId id, float value) noexcept override;
    [[nodiscard]] std::string_view moduleId() const noexcept override { return "expander"; }

    [[nodiscard]] std::span<const parameters::ParameterDef> parameters() const noexcept override;

    static const std::array<parameters::ParameterDef, 5> kParameters;
    [[nodiscard]] float getParameter(ParameterId id, float fallback = 0.0f) const noexcept override;

    [[nodiscard]] float gainReductionDb() const noexcept { return gainReductionDb_.load(std::memory_order_relaxed); }
    [[nodiscard]] float envelope() const noexcept { return envelope_; }
    [[nodiscard]] float currentGain() const noexcept { return gain_; }

    [[nodiscard]] static float clampf(float v, float lo, float hi) noexcept;
    [[nodiscard]] static float dbToLinear(float db) noexcept;
    [[nodiscard]] static float linearToDb(float lin) noexcept;
    [[nodiscard]] static float computeReductionDb(float levelDb, float thresholdDb, float ratio, float rangeDb) noexcept;

private:
    void updateCoefficients() noexcept;

    double sampleRate_ = 48000.0;
    bool prepared_ = false;

    float envelope_ = 0.0f;
    float gain_ = 1.0f;
    float attackCoeff_ = 1.0f;
    float releaseCoeff_ = 1.0f;

    std::atomic<float> thresholdDb_{kDefaultThresholdDb};
    std::atomic<float> ratio_{kDefaultRatio};
    std::atomic<float> attackMs_{kDefaultAttackMs};
    std::atomic<float> releaseMs_{kDefaultReleaseMs};
    std::atomic<float> rangeDb_{kDefaultRangeDb};
    std::atomic<float> gainReductionDb_{0.0f};

    DownwardExpander(const DownwardExpander&) = delete;
    DownwardExpander& operator=(const DownwardExpander&) = delete;
};

} 
