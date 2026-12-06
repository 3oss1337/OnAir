#pragma once

#include <array>
#include <atomic>
#include <string_view>

#include "Denormal.h"
#include "DspModule.h"

namespace radiomic::dsp
{

class Compressor final : public DspModule
{
public:
    enum class Detector { RMS = 0, Peak = 1 };

    static constexpr ParameterId kParamThreshold = "compressor.threshold";
    static constexpr ParameterId kParamRatio = "compressor.ratio";
    static constexpr ParameterId kParamAttack = "compressor.attack";
    static constexpr ParameterId kParamRelease = "compressor.release";
    static constexpr ParameterId kParamKnee = "compressor.knee";
    static constexpr ParameterId kParamMakeup = "compressor.makeup";
    static constexpr ParameterId kParamDetector = "compressor.detector";

    static constexpr float kMinThresholdDb = -60.0f;
    static constexpr float kMaxThresholdDb = 0.0f;
    static constexpr float kDefaultThresholdDb = -18.0f;
    static constexpr float kMinRatio = 1.0f;
    static constexpr float kMaxRatio = 20.0f;
    static constexpr float kDefaultRatio = 3.0f;
    static constexpr float kMinAttackMs = 0.1f;
    static constexpr float kMaxAttackMs = 200.0f;
    static constexpr float kDefaultAttackMs = 10.0f;
    static constexpr float kMinReleaseMs = 1.0f;
    static constexpr float kMaxReleaseMs = 2000.0f;
    static constexpr float kDefaultReleaseMs = 100.0f;
    static constexpr float kMinKneeDb = 0.0f;
    static constexpr float kMaxKneeDb = 24.0f;
    static constexpr float kDefaultKneeDb = 6.0f;
    static constexpr float kMinMakeupDb = -24.0f;
    static constexpr float kMaxMakeupDb = 24.0f;
    static constexpr float kDefaultMakeupDb = 0.0f;
    static constexpr float kSilenceDb = -120.0f;
    static constexpr float kMinLinear = 1e-9f;
    static constexpr float kLog2_10 = 3.321928094887362f;

    Compressor() = default;
    ~Compressor() override = default;

    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void process(AudioBlock& block) noexcept override;
    void setParameter(ParameterId id, float value) noexcept override;
    [[nodiscard]] std::string_view moduleId() const noexcept override { return "compressor"; }
    [[nodiscard]] float getParameter(ParameterId id, float fallback = 0.0f) const noexcept override;
    [[nodiscard]] std::span<const parameters::ParameterDef> parameters() const noexcept override;

    [[nodiscard]] float gainReductionDb() const noexcept { return gainReductionDb_.load(std::memory_order_relaxed); }
    [[nodiscard]] float currentGain() const noexcept { return gain_; }

    [[nodiscard]] static float clampf(float v, float lo, float hi) noexcept;
    [[nodiscard]] static float dbToLinear(float db) noexcept;
    [[nodiscard]] static float linearToDb(float lin) noexcept;
    [[nodiscard]] static float powerToDb(float p) noexcept;
    [[nodiscard]] static float computeReductionDb(float levelDb, float thresholdDb, float ratio, float kneeDb) noexcept;

    static const std::array<parameters::ParameterDef, 7> kParameters;

private:
    void updateCoefficients() noexcept;

    double sampleRate_ = 48000.0;
    bool prepared_ = false;

    float env_ = 0.0f;
    float gain_ = 1.0f;
    float attackCoeff_ = 1.0f;
    float releaseCoeff_ = 1.0f;
    float gainAttackCoeff_ = 1.0f;
    float gainReleaseCoeff_ = 1.0f;
    float makeupLin_ = 1.0f;

    std::atomic<float> thresholdDb_{kDefaultThresholdDb};
    std::atomic<float> ratio_{kDefaultRatio};
    std::atomic<float> attackMs_{kDefaultAttackMs};
    std::atomic<float> releaseMs_{kDefaultReleaseMs};
    std::atomic<float> kneeDb_{kDefaultKneeDb};
    std::atomic<float> makeupDb_{kDefaultMakeupDb};
    std::atomic<int> detector_{0};
    std::atomic<float> gainReductionDb_{0.0f};

    Compressor(const Compressor&) = delete;
    Compressor& operator=(const Compressor&) = delete;
};

} 
