#pragma once

#include <array>
#include <atomic>
#include <string_view>

#include "Denormal.h"
#include "DspModule.h"

namespace radiomic::dsp
{

class ParametricEQ final : public DspModule
{
public:
    enum class BandType { LowShelf, Bell, HighShelf };
    static constexpr int kNumBands = 4;

    static constexpr float kMinFrequencyHz = 20.0f;
    static constexpr float kMaxFrequencyFractionOfNyquist = 0.45f;
    static constexpr float kMinGainDb = -24.0f;
    static constexpr float kMaxGainDb = 24.0f;
    static constexpr float kDefaultGainDb = 0.0f;
    static constexpr float kMinQ = 0.1f;
    static constexpr float kMaxQ = 18.0f;
    static constexpr float kDefaultQ = 0.70710678f;
    static constexpr double kPi = 3.14159265358979323846;
    static constexpr double kSmoothingMs = 15.0;

    static constexpr std::array<BandType, kNumBands> kBandTypes = {BandType::LowShelf, BandType::Bell, BandType::Bell, BandType::HighShelf};
    static constexpr std::array<const char*, kNumBands> kBandNames = {"Low shelf", "Bell 1", "Bell 2", "High shelf"};

    struct BiquadCoeffs { float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f; };

    ParametricEQ() = default;
    ~ParametricEQ() override = default;

    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void process(AudioBlock& block) noexcept override;
    void setParameter(ParameterId id, float value) noexcept override;
    [[nodiscard]] std::string_view moduleId() const noexcept override { return "eq"; }
    [[nodiscard]] float getParameter(ParameterId id, float fallback = 0.0f) const noexcept override;
    [[nodiscard]] std::span<const parameters::ParameterDef> parameters() const noexcept override;

    void setBandEnabled(int band, bool enabled) noexcept;
    [[nodiscard]] bool isBandEnabled(int band) const noexcept;

    [[nodiscard]] static float clampf(float v, float lo, float hi) noexcept;
    [[nodiscard]] static float clampGainDb(float v) noexcept { return clampf(v, kMinGainDb, kMaxGainDb); }
    [[nodiscard]] static float clampQ(float v) noexcept { return clampf(v, kMinQ, kMaxQ); }
    [[nodiscard]] float clampFrequency(float hz) const noexcept;
    [[nodiscard]] float safeMaxFrequencyHz() const noexcept;

    [[nodiscard]] float magnitudeResponseDb(double freqHz) const noexcept;

    [[nodiscard]] static BiquadCoeffs designLowShelf(double sampleRate, double freq, double gainDb, double q) noexcept;
    [[nodiscard]] static BiquadCoeffs designHighShelf(double sampleRate, double freq, double gainDb, double q) noexcept;
    [[nodiscard]] static BiquadCoeffs designPeaking(double sampleRate, double freq, double gainDb, double q) noexcept;

    static const std::array<parameters::ParameterDef, kNumBands * 4> kParameters;

private:
    struct Band
    {
        BiquadCoeffs current{};
        BiquadCoeffs target{};
        float s1 = 0.0f;
        float s2 = 0.0f;
    };

    struct BandParam
    {
        std::atomic<bool> enabled{true};
        std::atomic<float> frequency{0.0f};
        std::atomic<float> gainDb{kDefaultGainDb};
        std::atomic<float> q{kDefaultQ};
    };

    void recomputeTargets() noexcept;
    void snapCoefficients() noexcept;
    void clearState() noexcept;
    [[nodiscard]] int bandIndex(std::string_view id, std::string_view suffix) const noexcept;

    double sampleRate_ = 48000.0;
    bool prepared_ = false;
    float smooth_ = 0.0f;

    std::array<Band, kNumBands> bands_{};
    std::array<BandParam, kNumBands> params_{};

    ParametricEQ(const ParametricEQ&) = delete;
    ParametricEQ& operator=(const ParametricEQ&) = delete;
};

} 
