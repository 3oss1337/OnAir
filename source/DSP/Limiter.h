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
    static constexpr ParameterId kParamLookahead = "limiter.lookahead";
    static constexpr ParameterId kParamTruePeak = "limiter.truePeak";

    static constexpr float kMinCeilingDb = -24.0f;
    static constexpr float kMaxCeilingDb = 0.0f;
    static constexpr float kDefaultCeilingDb = -1.0f;
    static constexpr float kMinReleaseMs = 1.0f;
    static constexpr float kMaxReleaseMs = 2000.0f;
    static constexpr float kDefaultReleaseMs = 50.0f;
    static constexpr float kMinLookaheadMs = 0.0f;
    static constexpr float kMaxLookaheadMs = 10.0f;
    static constexpr float kDefaultLookaheadMs = 2.0f;
    static constexpr float kSilenceDb = -120.0f;
    static constexpr float kMinLinear = 1e-9f;
    static constexpr float kLog2_10 = 3.321928094887362f;

    static constexpr int kMaxLookaheadSamples = 1024;
    static constexpr int kDelayCapacity = kMaxLookaheadSamples + 1;
    static constexpr int kHalfBandTaps = 15;
    static constexpr int kOversampleFactor = 4;
    static constexpr double kPiD = 3.14159265358979323846;

    Limiter();
    ~Limiter() override = default;

    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void process(AudioBlock& block) noexcept override;
    void setParameter(ParameterId id, float value) noexcept override;
    [[nodiscard]] std::string_view moduleId() const noexcept override { return "limiter"; }
    [[nodiscard]] float getParameter(ParameterId id, float fallback = 0.0f) const noexcept override;
    [[nodiscard]] std::span<const parameters::ParameterDef> parameters() const noexcept override;
    [[nodiscard]] int latencySamples() const noexcept override { return lookaheadSamples_; }

    [[nodiscard]] float gainReductionDb() const noexcept { return gainReductionDb_.load(std::memory_order_relaxed); }
    [[nodiscard]] float outputPeak() const noexcept { return outputPeak_.load(std::memory_order_relaxed); }
    [[nodiscard]] float truePeakEstimate() const noexcept { return truePeakEstimate_.load(std::memory_order_relaxed); }
    [[nodiscard]] float ceilingLinear() const noexcept { return ceilingLin_; }
    [[nodiscard]] float currentGain() const noexcept { return gain_; }
    [[nodiscard]] bool isTruePeakEnabled() const noexcept { return truePeak_.load(std::memory_order_relaxed) != 0; }

    [[nodiscard]] static float clampf(float v, float lo, float hi) noexcept;
    [[nodiscard]] static float dbToLinear(float db) noexcept;
    [[nodiscard]] static float linearToDb(float lin) noexcept;

    static const std::array<parameters::ParameterDef, 4> kParameters;

private:
    struct HalfBand
    {
        std::array<float, kHalfBandTaps> h{};
        std::array<float, kHalfBandTaps> z{};
        int idx = 0;
        float process(float x) noexcept;
        void reset() noexcept { z.fill(0.0f); idx = 0; }
    };

    struct MinEntry
    {
        float value = 1.0f;
        long long index = 0;
    };

    void updateRelease() noexcept;
    void computeLookahead() noexcept;
    void designHalfBand() noexcept;
    float estimateTruePeak(float x) noexcept;

    double sampleRate_ = 48000.0;
    bool prepared_ = false;

    float gain_ = 1.0f;
    float ceilingLin_ = 0.8912509f;
    float releaseCoeff_ = 1.0f;
    int lookaheadSamples_ = 0;

    std::array<HalfBand, 2> hb_{};
    std::array<float, kDelayCapacity> delay_{};
    int delayWrite_ = 0;

    std::array<MinEntry, kMaxLookaheadSamples + 2> deque_{};
    int dequeHead_ = 0;
    int dequeTail_ = 0;
    int dequeCount_ = 0;
    long long sampleCounter_ = 0;

    std::atomic<float> ceilingDb_{kDefaultCeilingDb};
    std::atomic<float> releaseMs_{kDefaultReleaseMs};
    std::atomic<float> lookaheadMs_{kDefaultLookaheadMs};
    std::atomic<int> truePeak_{1};
    std::atomic<float> gainReductionDb_{0.0f};
    std::atomic<float> outputPeak_{0.0f};
    std::atomic<float> truePeakEstimate_{0.0f};

    Limiter(const Limiter&) = delete;
    Limiter& operator=(const Limiter&) = delete;
};

} 
