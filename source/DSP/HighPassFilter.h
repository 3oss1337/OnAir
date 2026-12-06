




















#pragma once

#include <array>
#include <atomic>
#include <cstddef>

#include "Denormal.h"
#include "DspModule.h"
#include "SmoothedValue.h"

namespace radiomic::dsp
{

class HighPassFilter final : public DspModule
{
public:
    
    static constexpr ParameterId kParamCutoff = "hpf.cutoff";   
    static constexpr ParameterId kParamSlope = "hpf.slope";     

    
    static constexpr int kSlope12DbPerOctave = 12;
    static constexpr int kSlope24DbPerOctave = 24;

    
    static constexpr float kMinCutoffHz = 1.0f;
    static constexpr float kMaxCutoffFractionOfNyquist = 0.45f; 
    static constexpr float kDefaultCutoffHz = 80.0f;            
    static constexpr int kDefaultSlopeDbPerOctave = kSlope12DbPerOctave; 
    static constexpr int kMaxSections = 2;                       
    static constexpr double kPi = 3.14159265358979323846;

    
    static constexpr double kSmoothingMs = 15.0;

    HighPassFilter();
    ~HighPassFilter() override = default;

    
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void process(AudioBlock& block) noexcept override;
    void setParameter(ParameterId id, float value) noexcept override;
    [[nodiscard]] std::string_view moduleId() const noexcept override { return "hpf"; }

    [[nodiscard]] std::span<const parameters::ParameterDef> parameters() const noexcept override;

    static const std::array<parameters::ParameterDef, 2> kParameters;
    [[nodiscard]] float getParameter(ParameterId id, float fallback = 0.0f) const noexcept override;

    
    [[nodiscard]] float cutoffHz() const noexcept { return cutoffSmoothed_.target(); }
    [[nodiscard]] int slopeDbPerOctave() const noexcept { return slopeDb_.load(std::memory_order_relaxed); }
    [[nodiscard]] int numSections() const noexcept { return numSections_.load(std::memory_order_relaxed); }
    [[nodiscard]] double sampleRate() const noexcept { return sampleRate_; }

    
    [[nodiscard]] static int slopeToSections(int slopeDbPerOctave) noexcept
    {
        return slopeDbPerOctave >= kSlope24DbPerOctave ? 2 : 1; 
    }
    
    [[nodiscard]] static int sanitizeSlope(float value) noexcept;

    
    [[nodiscard]] float clampCutoff(float hz) const noexcept;
    [[nodiscard]] float safeMaxCutoffHz() const noexcept;

    
    struct BiquadCoeffs { float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f; };
    
    [[nodiscard]] static BiquadCoeffs designHighPass(double sampleRate, double cutoffHz, double q) noexcept;
    
    [[nodiscard]] static double butterworthSectionQ(int sectionIndex, int numSections) noexcept;

private:
    struct Section
    {
        BiquadCoeffs current{};   
        BiquadCoeffs target{};    
        float s1 = 0.0f;          
        float s2 = 0.0f;
    };

    void recomputeTargets(float cutoffHz) noexcept; 
    void clearState() noexcept;                     
    void snapCoefficients() noexcept;

    
    std::array<Section, kMaxSections> sections_{};

    double sampleRate_ = 48000.0;
    int maxBlockSize_ = 0;

    SmoothedValue cutoffSmoothed_;          
    std::atomic<int> slopeDb_{kDefaultSlopeDbPerOctave};
    std::atomic<int> numSections_{1};

    float coeffSmooth_ = 0.0f;              
    bool prepared_ = false;

    
    HighPassFilter(const HighPassFilter&) = delete;
    HighPassFilter& operator=(const HighPassFilter&) = delete;
};

} 
