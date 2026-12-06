#include "Limiter.h"

#include <cmath>

namespace radiomic::dsp
{

float Limiter::clampf(float v, float lo, float hi) noexcept
{
    if (!std::isfinite(v)) return lo;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float Limiter::dbToLinear(float db) noexcept
{
    if (!std::isfinite(db)) return 1.0f;
    const float g = std::exp2(db * (kLog2_10 / 20.0f));
    return std::isfinite(g) ? g : 1.0f;
}

float Limiter::linearToDb(float lin) noexcept
{
    if (!std::isfinite(lin) || lin <= kMinLinear) return kSilenceDb;
    return 20.0f * std::log10(lin);
}

void Limiter::updateRelease() noexcept
{
    const double fs = sampleRate_ > 0.0 ? sampleRate_ : 48000.0;
    const double tau = (static_cast<double>(clampf(releaseMs_.load(std::memory_order_relaxed), kMinReleaseMs, kMaxReleaseMs)) / 1000.0) * fs;
    if (tau <= 1.0) releaseCoeff_ = 1.0f;
    else
    {
        const float c = static_cast<float>(1.0 - std::exp(-1.0 / tau));
        releaseCoeff_ = (c > 0.0f && c <= 1.0f) ? c : 1.0f;
    }
}

void Limiter::prepare(const ProcessSpec& spec)
{
    sampleRate_ = spec.sampleRate > 0.0 ? spec.sampleRate : 48000.0;
    updateRelease();
    reset();
    prepared_ = true;
}

void Limiter::reset() noexcept
{
    gain_ = 1.0f;
    gainReductionDb_.store(0.0f, std::memory_order_relaxed);
    outputPeak_.store(0.0f, std::memory_order_relaxed);
}

void Limiter::setParameter(ParameterId id, float value) noexcept
{
    if (!std::isfinite(value)) return;
    if (id == kParamCeiling)
    {
        const float db = clampf(value, kMinCeilingDb, kMaxCeilingDb);
        ceilingDb_.store(db, std::memory_order_relaxed);
    }
    else if (id == kParamRelease)
    {
        releaseMs_.store(clampf(value, kMinReleaseMs, kMaxReleaseMs), std::memory_order_relaxed);
    }
}

float Limiter::getParameter(ParameterId id, float fallback) const noexcept
{
    if (id == kParamCeiling) return ceilingDb_.load(std::memory_order_relaxed);
    if (id == kParamRelease) return releaseMs_.load(std::memory_order_relaxed);
    return fallback;
}

void Limiter::process(AudioBlock& block) noexcept
{
    if (!isEnabled()) return;
    if (!prepared_ || block.samples == nullptr || block.numSamples <= 0) return;

    updateRelease();

    const float ceilingDb = ceilingDb_.load(std::memory_order_relaxed);
    ceilingLin_ = dbToLinear(clampf(ceilingDb, kMinCeilingDb, kMaxCeilingDb));
    if (!(ceilingLin_ > 0.0f) || !std::isfinite(ceilingLin_)) ceilingLin_ = 1.0f;
    const float ceiling = ceilingLin_;
    const float releaseC = releaseCoeff_;
    const int n = block.numSamples;

    float gain = gain_;
    float outPeak = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float x = sanitizeSample(block.samples[i]);
        const float ax = std::fabs(x);

        float target = 1.0f;
        if (ax > ceiling && ax > kMinLinear)
            target = ceiling / ax;
        if (target > 1.0f) target = 1.0f;

        if (target < gain)
            gain = target;
        else
            gain += (target - gain) * releaseC;

        if (!std::isfinite(gain)) gain = target;
        if (gain < 0.0f) gain = 0.0f;
        if (gain > 1.0f) gain = 1.0f;

        float y = x * gain;
        if (!std::isfinite(y)) y = 0.0f;
        if (y > ceiling) y = ceiling;
        if (y < -ceiling) y = -ceiling;

        const float ay = std::fabs(y);
        if (ay > outPeak) outPeak = ay;

        block.samples[i] = sanitizeSample(y);
    }

    gain_ = flushDenormal(sanitize(gain_));
    gain_ = gain;
    if (!std::isfinite(gain_)) gain_ = 1.0f;

    float gr = -linearToDb(gain_ < kMinLinear ? kMinLinear : gain_);
    if (gr < 0.0f || !std::isfinite(gr)) gr = 0.0f;
    gainReductionDb_.store(gr, std::memory_order_relaxed);
    outputPeak_.store(outPeak, std::memory_order_relaxed);
}

const std::array<parameters::ParameterDef, 2> Limiter::kParameters = {{
    {"limiter.ceiling", "Ceiling", "dB", kMinCeilingDb, kMaxCeilingDb, kDefaultCeilingDb, 0.1f, 1.0f, true},
    {"limiter.release", "Release", "ms", kMinReleaseMs, kMaxReleaseMs, kDefaultReleaseMs, 1.0f, 1.0f, true}
}};

std::span<const parameters::ParameterDef> Limiter::parameters() const noexcept
{
    return kParameters;
}

} 
