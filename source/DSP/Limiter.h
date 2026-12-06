#pragma once

#include <array>
#include <atomic>
#include <string_view>

#include "Denormal.h"
#include "DspModule.h"

namespace radiomic::dsp
{

class Limiter final : public DspModule
{
public:
    static constexpr ParameterId kParamCeiling = "limiter.ceiling";
    static constexpr ParameterId kParamRelease = "limiter.release";

    static constexpr float kMinCeilingDb = -24.0f;
    static constexpr float kMaxCeilingDb = 0.0f;
    static constexpr float kDefaultCeilingDb = -1.0f;
    static constexpr float kMinReleaseMs = 1.0f;
    static constexpr float kMaxReleaseMs = 2000.0f;
    static constexpr float kDefaultReleaseMs = 50.0f;
    static constexpr float kSilenceDb = -120.0f;
    static constexpr float kMinLinear = 1e-9f;
    static constexpr float kLog2_10 = 3.321928094887362f;

    Limiter() = default;
    ~Limiter() override = default;

    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void process(AudioBlock& block) noexcept override;
    void setParameter(ParameterId id, float value) noexcept override;
    [[nodiscard]] std::string_view moduleId() const noexcept override { return "limiter"; }
    [[nodiscard]] float getParameter(ParameterId id, float fallback = 0.0f) const noexcept override;
    [[nodiscard]] std::span<const parameters::ParameterDef> parameters() const noexcept override;

    [[nodiscard]] float gainReductionDb() const noexcept { return gainReductionDb_.load(std::memory_order_relaxed); }
    [[nodiscard]] float outputPeak() const noexcept { return outputPeak_.load(std::memory_order_relaxed); }
    [[nodiscard]] float ceilingLinear() const noexcept { return ceilingLin_; }
    [[nodiscard]] float currentGain() const noexcept { return gain_; }

    [[nodiscard]] static float clampf(float v, float lo, float hi) noexcept;
    [[nodiscard]] static float dbToLinear(float db) noexcept;
    [[nodiscard]] static float linearToDb(float lin) noexcept;

    static const std::array<parameters::ParameterDef, 2> kParameters;

private:
    void updateRelease() noexcept;

    double sampleRate_ = 48000.0;
    bool prepared_ = false;

    float gain_ = 1.0f;
    float ceilingLin_ = 0.8912509f;
    float releaseCoeff_ = 1.0f;

    std::atomic<float> ceilingDb_{kDefaultCeilingDb};
    std::atomic<float> releaseMs_{kDefaultReleaseMs};
    std::atomic<float> gainReductionDb_{0.0f};
    std::atomic<float> outputPeak_{0.0f};

    Limiter(const Limiter&) = delete;
    Limiter& operator=(const Limiter&) = delete;
};

} 
