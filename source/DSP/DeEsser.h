#pragma once

#include <array>

#include <atomic>
#include <string_view>

#include "Denormal.h"
#include "DspModule.h"

namespace radiomic::dsp
{

class DeEsser final : public DspModule
{
public:
    static constexpr ParameterId kParamFrequency = "deesser.frequency";
    static constexpr ParameterId kParamBandwidth = "deesser.bandwidth";
    static constexpr ParameterId kParamThreshold = "deesser.threshold";
    static constexpr ParameterId kParamMaxReduction = "deesser.maxReduction";
    static constexpr ParameterId kParamAttack = "deesser.attack";
    static constexpr ParameterId kParamRelease = "deesser.release";

    static constexpr float kMinFrequencyHz = 500.0f;
    static constexpr float kMaxFrequencyFractionOfNyquist = 0.45f;
    static constexpr float kDefaultFrequencyHz = 6500.0f;
    static constexpr float kMinBandwidthHz = 50.0f;
    static constexpr float kMaxBandwidthHz = 12000.0f;
    static constexpr float kDefaultBandwidthHz = 1000.0f;
    static constexpr float kMinThresholdDb = -60.0f;
    static constexpr float kMaxThresholdDb = 0.0f;
    static constexpr float kDefaultThresholdDb = -30.0f;
    static constexpr float kMinMaxReductionDb = 0.0f;
    static constexpr float kMaxMaxReductionDb = 24.0f;
    static constexpr float kDefaultMaxReductionDb = 4.0f;
    static constexpr float kMinAttackMs = 0.1f;
    static constexpr float kMaxAttackMs = 50.0f;
    static constexpr float kDefaultAttackMs = 1.0f;
    static constexpr float kMinReleaseMs = 1.0f;
    static constexpr float kMaxReleaseMs = 500.0f;
    static constexpr float kDefaultReleaseMs = 50.0f;
    static constexpr float kSilenceDb = -120.0f;
    static constexpr float kMinLinear = 1e-9f;
    static constexpr double kPi = 3.14159265358979323846;

    DeEsser() = default;
    ~DeEsser() override = default;

    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void process(AudioBlock& block) noexcept override;
    void setParameter(ParameterId id, float value) noexcept override;
    [[nodiscard]] std::string_view moduleId() const noexcept override { return "deesser"; }

    [[nodiscard]] std::span<const parameters::ParameterDef> parameters() const noexcept override;

    static const std::array<parameters::ParameterDef, 6> kParameters;
    [[nodiscard]] float getParameter(ParameterId id, float fallback = 0.0f) const noexcept override;

    [[nodiscard]] float gainReductionDb() const noexcept { return gainReductionDb_.load(std::memory_order_relaxed); }
    [[nodiscard]] float currentGain() const noexcept { return gain_; }

    [[nodiscard]] static float clampf(float v, float lo, float hi) noexcept;
    [[nodiscard]] static float dbToLinear(float db) noexcept;
    [[nodiscard]] static float linearToDb(float lin) noexcept;
    [[nodiscard]] float clampFrequency(float hz) const noexcept;
    [[nodiscard]] float safeMaxFrequencyHz() const noexcept;

    struct BiquadCoeffs { float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f; };
    [[nodiscard]] static BiquadCoeffs designBandPass(double sampleRate, double centerHz, double bandwidthHz) noexcept;

private:
    struct Biquad { float s1 = 0.0f, s2 = 0.0f; };
    void recomputeBandPass() noexcept;
    void updateCoefficients() noexcept;

    double sampleRate_ = 48000.0;
    bool prepared_ = false;

    BiquadCoeffs bp_{};
    BiquadCoeffs bpDet_{};
    Biquad audioBand_{};
    Biquad detBand_{};

    float detEnv_ = 0.0f;
    float gain_ = 1.0f;
    float attackCoeff_ = 1.0f;
    float releaseCoeff_ = 1.0f;

    std::atomic<float> frequencyHz_{kDefaultFrequencyHz};
    std::atomic<float> bandwidthHz_{kDefaultBandwidthHz};
    std::atomic<float> thresholdDb_{kDefaultThresholdDb};
    std::atomic<float> maxReductionDb_{kDefaultMaxReductionDb};
    std::atomic<float> attackMs_{kDefaultAttackMs};
    std::atomic<float> releaseMs_{kDefaultReleaseMs};
    std::atomic<float> gainReductionDb_{0.0f};

    DeEsser(const DeEsser&) = delete;
    DeEsser& operator=(const DeEsser&) = delete;
};

} 
