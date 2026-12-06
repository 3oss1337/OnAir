#include "DownwardExpander.h"

#include <cmath>

namespace radiomic::dsp
{

float DownwardExpander::clampf(float v, float lo, float hi) noexcept
{
    if (!std::isfinite(v))
        return lo;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float DownwardExpander::dbToLinear(float db) noexcept
{
    if (!std::isfinite(db))
        return 1.0f;
    const float g = std::exp2(db * 0.16609640474436812f);
    return std::isfinite(g) ? g : 1.0f;
}

float DownwardExpander::linearToDb(float lin) noexcept
{
    if (!std::isfinite(lin) || lin <= kMinLinear)
        return kSilenceDb;
    return 20.0f * std::log10(lin);
}

float DownwardExpander::computeReductionDb(float levelDb, float thresholdDb, float ratio, float rangeDb) noexcept
{
    if (!std::isfinite(levelDb) || !std::isfinite(thresholdDb) || !std::isfinite(ratio) || !std::isfinite(rangeDb))
        return 0.0f;
    const float r = clampf(ratio, kMinRatio, kMaxRatio);
    const float range = clampf(rangeDb, kMinRangeDb, kMaxRangeDb);
    if (r <= 1.0f || range <= 0.0f)
        return 0.0f;
    if (levelDb >= thresholdDb)
        return 0.0f;
    const float over = thresholdDb - levelDb;
    float reduction = over * (r - 1.0f) / r;
    if (reduction > range)
        reduction = range;
    if (reduction < 0.0f || !std::isfinite(reduction))
        reduction = 0.0f;
    return reduction;
}

void DownwardExpander::updateCoefficients() noexcept
{
    const double fs = sampleRate_ > 0.0 ? sampleRate_ : 48000.0;
    auto coef = [fs](float ms) noexcept -> float {
        const double tauSamples = (static_cast<double>(ms) / 1000.0) * fs;
        if (tauSamples <= 1.0)
            return 1.0f;
        const float c = static_cast<float>(1.0 - std::exp(-1.0 / tauSamples));
        return (c > 0.0f && c <= 1.0f) ? c : 1.0f;
    };
    attackCoeff_ = coef(clampf(attackMs_.load(std::memory_order_relaxed), kMinAttackMs, kMaxAttackMs));
    releaseCoeff_ = coef(clampf(releaseMs_.load(std::memory_order_relaxed), kMinReleaseMs, kMaxReleaseMs));
}

void DownwardExpander::prepare(const ProcessSpec& spec)
{
    sampleRate_ = spec.sampleRate > 0.0 ? spec.sampleRate : 48000.0;
    updateCoefficients();
    reset();
    prepared_ = true;
}

void DownwardExpander::reset() noexcept
{
    envelope_ = 0.0f;
    gain_ = 1.0f;
    gainReductionDb_.store(0.0f, std::memory_order_relaxed);
}

void DownwardExpander::setParameter(ParameterId id, float value) noexcept
{
    if (!std::isfinite(value))
        return;
    if (id == kParamThreshold)
        thresholdDb_.store(clampf(value, kMinThresholdDb, kMaxThresholdDb), std::memory_order_relaxed);
    else if (id == kParamRatio)
        ratio_.store(clampf(value, kMinRatio, kMaxRatio), std::memory_order_relaxed);
    else if (id == kParamAttack)
    {
        attackMs_.store(clampf(value, kMinAttackMs, kMaxAttackMs), std::memory_order_relaxed);
    }
    else if (id == kParamRelease)
    {
        releaseMs_.store(clampf(value, kMinReleaseMs, kMaxReleaseMs), std::memory_order_relaxed);
    }
    else if (id == kParamRange)
        rangeDb_.store(clampf(value, kMinRangeDb, kMaxRangeDb), std::memory_order_relaxed);
}

float DownwardExpander::getParameter(ParameterId id, float fallback) const noexcept
{
    if (id == kParamThreshold) return thresholdDb_.load(std::memory_order_relaxed);
    if (id == kParamRatio) return ratio_.load(std::memory_order_relaxed);
    if (id == kParamAttack) return attackMs_.load(std::memory_order_relaxed);
    if (id == kParamRelease) return releaseMs_.load(std::memory_order_relaxed);
    if (id == kParamRange) return rangeDb_.load(std::memory_order_relaxed);
    return fallback;
}

void DownwardExpander::process(AudioBlock& block) noexcept
{
    if (!isEnabled())
        return;
    if (!prepared_ || block.samples == nullptr || block.numSamples <= 0)
        return;

    updateCoefficients();

    const int n = block.numSamples;
    const float thresholdDb = thresholdDb_.load(std::memory_order_relaxed);
    const float ratio = ratio_.load(std::memory_order_relaxed);
    const float rangeDb = rangeDb_.load(std::memory_order_relaxed);
    const float attackC = attackCoeff_;
    const float releaseC = releaseCoeff_;

    float env = envelope_;
    float gain = gain_;

    for (int i = 0; i < n; ++i)
    {
        const float x = sanitizeSample(block.samples[i]);
        const float level = std::fabs(x);

        if (level > env)
            env += (level - env) * attackC;
        else
            env += (level - env) * releaseC;
        env = flushDenormal(sanitize(env));
        if (env < 0.0f) env = 0.0f;

        const float levelDb = linearToDb(env);
        const float reduction = computeReductionDb(levelDb, thresholdDb, ratio, rangeDb);
        const float targetGain = dbToLinear(-reduction);

        if (targetGain < gain)
            gain += (targetGain - gain) * attackC;
        else
            gain += (targetGain - gain) * releaseC;
        gain = flushDenormal(sanitize(gain));
        if (gain < 0.0f) gain = 0.0f;
        if (gain > 1.0f) gain = 1.0f;
        if (!std::isfinite(gain)) gain = 1.0f;

        const float out = sanitizeSample(x * gain);
        block.samples[i] = out;
    }

    envelope_ = env;
    gain_ = gain;

    const float gr = -linearToDb(gain_ < kMinLinear ? kMinLinear : gain_);
    gainReductionDb_.store(gr < 0.0f ? 0.0f : gr, std::memory_order_relaxed);
}

const std::array<parameters::ParameterDef, 5> DownwardExpander::kParameters = {{
    {"expander.threshold", "Threshold", "dB", DownwardExpander::kMinThresholdDb, DownwardExpander::kMaxThresholdDb, DownwardExpander::kDefaultThresholdDb, 0.1f, 1.0f, true},
    {"expander.ratio", "Ratio", "", DownwardExpander::kMinRatio, DownwardExpander::kMaxRatio, DownwardExpander::kDefaultRatio, 0.1f, 1.0f, true},
    {"expander.attack", "Attack", "ms", DownwardExpander::kMinAttackMs, DownwardExpander::kMaxAttackMs, DownwardExpander::kDefaultAttackMs, 0.1f, 1.0f, true},
    {"expander.release", "Release", "ms", DownwardExpander::kMinReleaseMs, DownwardExpander::kMaxReleaseMs, DownwardExpander::kDefaultReleaseMs, 1.0f, 1.0f, true},
    {"expander.range", "Range", "dB", DownwardExpander::kMinRangeDb, DownwardExpander::kMaxRangeDb, DownwardExpander::kDefaultRangeDb, 0.1f, 1.0f, true}
}};

std::span<const parameters::ParameterDef> DownwardExpander::parameters() const noexcept
{
    return kParameters;
}
}
