#include "HighPassFilter.h"

#include <cmath>

namespace radiomic::dsp
{

HighPassFilter::HighPassFilter()
{
    
    cutoffSmoothed_.setImmediate(kDefaultCutoffHz);
    cutoffSmoothed_.reset(kDefaultCutoffHz, 48000.0, kSmoothingMs);
    slopeDb_.store(kDefaultSlopeDbPerOctave, std::memory_order_relaxed);
    numSections_.store(slopeToSections(kDefaultSlopeDbPerOctave), std::memory_order_relaxed);
}

int HighPassFilter::sanitizeSlope(float value) noexcept
{
    if (!std::isfinite(value))
        return kDefaultSlopeDbPerOctave;
    const int v = static_cast<int>(std::lround(value));
    if (v >= kSlope24DbPerOctave)
        return kSlope24DbPerOctave;
    return kSlope12DbPerOctave;
}

float HighPassFilter::safeMaxCutoffHz() const noexcept
{
    const double nyquist = (sampleRate_ > 0.0 ? sampleRate_ : 48000.0) * 0.5;
    return static_cast<float>(nyquist * kMaxCutoffFractionOfNyquist);
}

float HighPassFilter::clampCutoff(float hz) const noexcept
{
    if (!std::isfinite(hz))
        return kDefaultCutoffHz;  
    const float maxCutoff = safeMaxCutoffHz();
    if (maxCutoff < kMinCutoffHz)
        return kMinCutoffHz;
    if (hz < kMinCutoffHz)
        return kMinCutoffHz;
    if (hz > maxCutoff)
        return maxCutoff;         
    return hz;
}

double HighPassFilter::butterworthSectionQ(int sectionIndex, int numSections) noexcept
{
    if (numSections <= 1)
        return 1.0 / std::sqrt(2.0); 
    const double n = static_cast<double>(numSections);
    const double k = static_cast<double>(sectionIndex);
    const double angle = (2.0 * k + 1.0) * kPi / (4.0 * n);
    const double denom = 2.0 * std::cos(angle);
    if (denom <= 0.0 || !std::isfinite(denom))
        return 1.0 / std::sqrt(2.0);
    return 1.0 / denom;
}

HighPassFilter::BiquadCoeffs HighPassFilter::designHighPass(double sampleRate, double cutoffHz, double q) noexcept
{
    BiquadCoeffs c;
    const double fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    double fc = cutoffHz;
    if (!(fc > 0.0) || !std::isfinite(fc))
        fc = 1.0;
    const double maxFc = fs * 0.5 * kMaxCutoffFractionOfNyquist;
    if (fc > maxFc)
        fc = maxFc;
    if (fc < kMinCutoffHz)
        fc = kMinCutoffHz;
    double Q = q;
    if (!(Q > 0.0) || !std::isfinite(Q))
        Q = 1.0 / std::sqrt(2.0);

    
    const double w0 = 2.0 * kPi * fc / fs;
    const double cosw0 = std::cos(w0);
    const double sinw0 = std::sin(w0);
    const double alpha = sinw0 / (2.0 * Q);

    const double b0 = (1.0 + cosw0) / 2.0;
    const double b1 = -(1.0 + cosw0);
    const double b2 = (1.0 + cosw0) / 2.0;
    const double a0 = 1.0 + alpha;
    const double a1 = -2.0 * cosw0;
    const double a2 = 1.0 - alpha;

    const double invA0 = (a0 != 0.0 && std::isfinite(a0)) ? 1.0 / a0 : 1.0;
    c.b0 = static_cast<float>(b0 * invA0);
    c.b1 = static_cast<float>(b1 * invA0);
    c.b2 = static_cast<float>(b2 * invA0);
    c.a1 = static_cast<float>(a1 * invA0);
    c.a2 = static_cast<float>(a2 * invA0);

    if (!std::isfinite(c.b0)) c.b0 = 1.0f;
    if (!std::isfinite(c.b1)) c.b1 = 0.0f;
    if (!std::isfinite(c.b2)) c.b2 = 0.0f;
    if (!std::isfinite(c.a1)) c.a1 = 0.0f;
    if (!std::isfinite(c.a2)) c.a2 = 0.0f;
    return c;
}


void HighPassFilter::prepare(const ProcessSpec& spec)
{
    sampleRate_ = spec.sampleRate > 0.0 ? spec.sampleRate : 48000.0;
    maxBlockSize_ = spec.maxBlockSize;

    const double rampSamples = (sampleRate_ * kSmoothingMs) / 1000.0;
    coeffSmooth_ = rampSamples <= 1.0 ? 0.0f : static_cast<float>(1.0 - std::exp(-1.0 / rampSamples));
    if (!(coeffSmooth_ > 0.0f && coeffSmooth_ <= 1.0f))
        coeffSmooth_ = 0.0f;

    for (auto& s : sections_)
        s = Section{};

    const float fc = clampCutoff(cutoffSmoothed_.target());
    cutoffSmoothed_.reset(fc, sampleRate_, kSmoothingMs);

    numSections_.store(slopeToSections(slopeDb_.load(std::memory_order_relaxed)), std::memory_order_relaxed);

    recomputeTargets(fc);
    snapCoefficients();
    clearState();

    prepared_ = true;
}

void HighPassFilter::reset() noexcept
{
    clearState();
    const float fc = clampCutoff(cutoffSmoothed_.target());
    cutoffSmoothed_.setImmediate(fc);
    recomputeTargets(fc);
    snapCoefficients();
}

void HighPassFilter::clearState() noexcept
{
    for (auto& s : sections_)
    {
        s.s1 = 0.0f;
        s.s2 = 0.0f;
    }
}

void HighPassFilter::snapCoefficients() noexcept
{
    for (int k = 0; k < kMaxSections; ++k)
        sections_[static_cast<std::size_t>(k)].current = sections_[static_cast<std::size_t>(k)].target;
}

void HighPassFilter::recomputeTargets(float cutoffHz) noexcept
{
    const int n = numSections_.load(std::memory_order_relaxed);
    const double fs = sampleRate_;
    for (int k = 0; k < kMaxSections; ++k)
    {
        auto& sec = sections_[static_cast<std::size_t>(k)];
        if (k < n)
        {
            const double q = butterworthSectionQ(k, n);
            sec.target = designHighPass(fs, static_cast<double>(cutoffHz), q);
        }
        else
        {
            sec.target = BiquadCoeffs{}; 
        }
    }
}


void HighPassFilter::setParameter(ParameterId id, float value) noexcept
{
    if (id == kParamCutoff)
    {
        if (!std::isfinite(value))
            return; 
        cutoffSmoothed_.setTarget(clampCutoff(value));
    }
    else if (id == kParamSlope)
    {
        const int newSlope = sanitizeSlope(value);
        if (newSlope != slopeDb_.load(std::memory_order_relaxed))
        {
            slopeDb_.store(newSlope, std::memory_order_relaxed);
            numSections_.store(slopeToSections(newSlope), std::memory_order_relaxed); 
        }
    }
    
}

float HighPassFilter::getParameter(ParameterId id, float fallback) const noexcept
{
    if (id == kParamCutoff)
        return cutoffSmoothed_.target();
    if (id == kParamSlope)
        return static_cast<float>(slopeDb_.load(std::memory_order_relaxed));
    return fallback;
}


void HighPassFilter::process(AudioBlock& block) noexcept
{
    
    if (!isEnabled())
        return; 
    if (!prepared_ || block.samples == nullptr || block.numSamples <= 0)
        return;

    const int n = block.numSamples;
    const int sections = numSections_.load(std::memory_order_relaxed);

    
    const float fc = clampCutoff(cutoffSmoothed_.getNext());
    recomputeTargets(fc);

    const float smooth = coeffSmooth_;

    
    for (int i = 0; i < n; ++i)
    {
        float x = sanitizeSample(block.samples[i]); 

        for (int k = 0; k < sections; ++k)
        {
            auto& sec = sections_[static_cast<std::size_t>(k)];

            
            if (smooth <= 0.0f)
            {
                sec.current = sec.target;
            }
            else
            {
                sec.current.b0 += (sec.target.b0 - sec.current.b0) * smooth;
                sec.current.b1 += (sec.target.b1 - sec.current.b1) * smooth;
                sec.current.b2 += (sec.target.b2 - sec.current.b2) * smooth;
                sec.current.a1 += (sec.target.a1 - sec.current.a1) * smooth;
                sec.current.a2 += (sec.target.a2 - sec.current.a2) * smooth;
            }

            
            const float y = sec.current.b0 * x + sec.s1;
            sec.s1 = sec.current.b1 * x - sec.current.a1 * y + sec.s2;
            sec.s2 = sec.current.b2 * x - sec.current.a2 * y;

            sec.s1 = flushDenormal(sec.s1);
            sec.s2 = flushDenormal(sec.s2);

            x = sanitizeSample(y);
        }

        block.samples[i] = sanitizeSample(x);
    }
}

const std::array<parameters::ParameterDef, 2> HighPassFilter::kParameters = {{
    {"hpf.cutoff", "Cutoff", "Hz", HighPassFilter::kMinCutoffHz, 20000.0f, HighPassFilter::kDefaultCutoffHz, 1.0f, 1.0f, true},
    {"hpf.slope", "Slope", "dB/oct", 12.0f, 24.0f, static_cast<float>(HighPassFilter::kDefaultSlopeDbPerOctave), 12.0f, 1.0f, true}
}};

std::span<const parameters::ParameterDef> HighPassFilter::parameters() const noexcept
{
    return kParameters;
}
}
