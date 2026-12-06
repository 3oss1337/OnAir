#include "Compressor.h"

#include <cmath>

namespace radiomic::dsp
{

float Compressor::clampf(float v, float lo, float hi) noexcept
{
    if (!std::isfinite(v)) return lo;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float Compressor::dbToLinear(float db) noexcept
{
    if (!std::isfinite(db)) return 1.0f;
    const float g = std::exp2(db * (kLog2_10 / 20.0f));
    return std::isfinite(g) ? g : 1.0f;
}

float Compressor::linearToDb(float lin) noexcept
{
    if (!std::isfinite(lin) || lin <= kMinLinear) return kSilenceDb;
    return 20.0f * std::log10(lin);
}

float Compressor::powerToDb(float p) noexcept
{
    if (!std::isfinite(p) || p <= kMinLinear) return kSilenceDb;
    return 10.0f * std::log10(p);
}

float Compressor::computeReductionDb(float levelDb, float thresholdDb, float ratio, float kneeDb) noexcept
{
    if (!std::isfinite(levelDb) || !std::isfinite(thresholdDb) || !std::isfinite(ratio) || !std::isfinite(kneeDb))
        return 0.0f;
    const float T = thresholdDb;
    const float R = clampf(ratio, kMinRatio, kMaxRatio);
    const float K = clampf(kneeDb, kMinKneeDb, kMaxKneeDb);
    if (R <= 1.0f) return 0.0f;

    const float slope = 1.0f - 1.0f / R;
    if (K <= 0.0f)
    {
        if (levelDb <= T) return 0.0f;
        return slope * (levelDb - T);
    }

    const float lower = T - K * 0.5f;
    const float upper = T + K * 0.5f;
    if (levelDb <= lower) return 0.0f;
    if (levelDb >= upper) return slope * (levelDb - T);

    const float d = levelDb - lower;
    return slope * d * d / (2.0f * K);
}

void Compressor::updateCoefficients() noexcept
{
    const double fs = sampleRate_ > 0.0 ? sampleRate_ : 48000.0;
    auto coef = [fs](float ms) noexcept -> float {
        const double tau = (static_cast<double>(ms) / 1000.0) * fs;
        if (tau <= 1.0) return 1.0f;
        const float c = static_cast<float>(1.0 - std::exp(-1.0 / tau));
        return (c > 0.0f && c <= 1.0f) ? c : 1.0f;
    };
    const float attackMs = clampf(attackMs_.load(std::memory_order_relaxed), kMinAttackMs, kMaxAttackMs);
    const float releaseMs = clampf(releaseMs_.load(std::memory_order_relaxed), kMinReleaseMs, kMaxReleaseMs);
    attackCoeff_ = coef(attackMs);
    releaseCoeff_ = coef(releaseMs);
    gainAttackCoeff_ = attackCoeff_;
    gainReleaseCoeff_ = releaseCoeff_;
}

void Compressor::prepare(const ProcessSpec& spec)
{
    sampleRate_ = spec.sampleRate > 0.0 ? spec.sampleRate : 48000.0;
    updateCoefficients();
    reset();
    prepared_ = true;
}

void Compressor::reset() noexcept
{
    env_ = 0.0f;
    gain_ = 1.0f;
    gainReductionDb_.store(0.0f, std::memory_order_relaxed);
}

void Compressor::setParameter(ParameterId id, float value) noexcept
{
    if (!std::isfinite(value)) return;
    if (id == kParamThreshold) thresholdDb_.store(clampf(value, kMinThresholdDb, kMaxThresholdDb), std::memory_order_relaxed);
    else if (id == kParamRatio) ratio_.store(clampf(value, kMinRatio, kMaxRatio), std::memory_order_relaxed);
    else if (id == kParamAttack) attackMs_.store(clampf(value, kMinAttackMs, kMaxAttackMs), std::memory_order_relaxed);
    else if (id == kParamRelease) releaseMs_.store(clampf(value, kMinReleaseMs, kMaxReleaseMs), std::memory_order_relaxed);
    else if (id == kParamKnee) kneeDb_.store(clampf(value, kMinKneeDb, kMaxKneeDb), std::memory_order_relaxed);
    else if (id == kParamMakeup) makeupDb_.store(clampf(value, kMinMakeupDb, kMaxMakeupDb), std::memory_order_relaxed);
    else if (id == kParamDetector)
    {
        const int d = value >= 0.5f ? 1 : 0;
        detector_.store(d, std::memory_order_relaxed);
    }
}

float Compressor::getParameter(ParameterId id, float fallback) const noexcept
{
    if (id == kParamThreshold) return thresholdDb_.load(std::memory_order_relaxed);
    if (id == kParamRatio) return ratio_.load(std::memory_order_relaxed);
    if (id == kParamAttack) return attackMs_.load(std::memory_order_relaxed);
    if (id == kParamRelease) return releaseMs_.load(std::memory_order_relaxed);
    if (id == kParamKnee) return kneeDb_.load(std::memory_order_relaxed);
    if (id == kParamMakeup) return makeupDb_.load(std::memory_order_relaxed);
    if (id == kParamDetector) return static_cast<float>(detector_.load(std::memory_order_relaxed));
    return fallback;
}

void Compressor::process(AudioBlock& block) noexcept
{
    if (!isEnabled()) return;
    if (!prepared_ || block.samples == nullptr || block.numSamples <= 0) return;

    updateCoefficients();
    makeupLin_ = dbToLinear(clampf(makeupDb_.load(std::memory_order_relaxed), kMinMakeupDb, kMaxMakeupDb));

    const int n = block.numSamples;
    const float thresholdDb = thresholdDb_.load(std::memory_order_relaxed);
    const float ratio = ratio_.load(std::memory_order_relaxed);
    const float kneeDb = kneeDb_.load(std::memory_order_relaxed);
    const int detector = detector_.load(std::memory_order_relaxed);
    const float makeup = makeupLin_;
    const float attackC = attackCoeff_;
    const float releaseC = releaseCoeff_;
    const float gAttack = gainAttackCoeff_;
    const float gRelease = gainReleaseCoeff_;

    float env = env_;
    float gain = gain_;

    for (int i = 0; i < n; ++i)
    {
        const float x = sanitizeSample(block.samples[i]);

        float level;
        if (detector == 1)
        {
            const float a = std::fabs(x);
            if (a > env) env += (a - env) * attackC; else env += (a - env) * releaseC;
            level = env;
        }
        else
        {
            const float p = x * x;
            if (p > env) env += (p - env) * attackC; else env += (p - env) * releaseC;
            env = flushDenormal(sanitize(env));
            if (env < 0.0f) env = 0.0f;
            level = std::sqrt(env);
        }
        env = flushDenormal(sanitize(env));
        if (env < 0.0f) env = 0.0f;

        float levelDb;
        if (detector == 1) levelDb = linearToDb(level);
        else levelDb = powerToDb(env);

        const float reduction = computeReductionDb(levelDb, thresholdDb, ratio, kneeDb);
        const float targetGain = dbToLinear(-reduction);

        if (targetGain < gain) gain += (targetGain - gain) * gAttack;
        else gain += (targetGain - gain) * gRelease;
        gain = flushDenormal(sanitize(gain));
        if (gain < 0.0f) gain = 0.0f;
        if (!std::isfinite(gain)) gain = 1.0f;

        const float out = sanitizeSample(x * gain * makeup);
        block.samples[i] = out;
    }

    env_ = env;
    gain_ = gain;

    float gr = -linearToDb(gain_ < kMinLinear ? kMinLinear : gain_);
    if (gr < 0.0f || !std::isfinite(gr)) gr = 0.0f;
    gainReductionDb_.store(gr, std::memory_order_relaxed);
}

const std::array<parameters::ParameterDef, 7> Compressor::kParameters = {{
    {"compressor.threshold", "Threshold", "dB", kMinThresholdDb, kMaxThresholdDb, kDefaultThresholdDb, 0.1f, 1.0f, true},
    {"compressor.ratio", "Ratio", "", kMinRatio, kMaxRatio, kDefaultRatio, 0.1f, 1.0f, true},
    {"compressor.attack", "Attack", "ms", kMinAttackMs, kMaxAttackMs, kDefaultAttackMs, 0.1f, 1.0f, true},
    {"compressor.release", "Release", "ms", kMinReleaseMs, kMaxReleaseMs, kDefaultReleaseMs, 1.0f, 1.0f, true},
    {"compressor.knee", "Knee", "dB", kMinKneeDb, kMaxKneeDb, kDefaultKneeDb, 0.1f, 1.0f, true},
    {"compressor.makeup", "Makeup Gain", "dB", kMinMakeupDb, kMaxMakeupDb, kDefaultMakeupDb, 0.1f, 1.0f, true},
    {"compressor.detector", "Detector", "", 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, true}
}};

std::span<const parameters::ParameterDef> Compressor::parameters() const noexcept
{
    return kParameters;
}

} 
