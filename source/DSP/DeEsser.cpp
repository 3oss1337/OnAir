#include "DeEsser.h"

#include <cmath>

namespace radiomic::dsp
{

float DeEsser::clampf(float v, float lo, float hi) noexcept
{
    if (!std::isfinite(v)) return lo;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float DeEsser::dbToLinear(float db) noexcept
{
    if (!std::isfinite(db)) return 1.0f;
    const float g = std::exp2(db * 0.16609640474436812f);
    return std::isfinite(g) ? g : 1.0f;
}

float DeEsser::linearToDb(float lin) noexcept
{
    if (!std::isfinite(lin) || lin <= kMinLinear) return kSilenceDb;
    return 20.0f * std::log10(lin);
}

float DeEsser::safeMaxFrequencyHz() const noexcept
{
    const double nyq = (sampleRate_ > 0.0 ? sampleRate_ : 48000.0) * 0.5;
    return static_cast<float>(nyq * kMaxFrequencyFractionOfNyquist);
}

float DeEsser::clampFrequency(float hz) const noexcept
{
    if (!std::isfinite(hz)) return kDefaultFrequencyHz;
    const float maxF = safeMaxFrequencyHz();
    const float lo = kMinFrequencyHz;
    if (maxF < lo) return lo;
    if (hz < lo) return lo;
    if (hz > maxF) return maxF;
    return hz;
}

DeEsser::BiquadCoeffs DeEsser::designBandPass(double sampleRate, double centerHz, double bandwidthHz) noexcept
{
    BiquadCoeffs c;
    const double fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    double fc = centerHz;
    if (!(fc > 0.0) || !std::isfinite(fc)) fc = 1000.0;
    const double maxFc = fs * 0.5 * kMaxFrequencyFractionOfNyquist;
    if (fc > maxFc) fc = maxFc;
    if (fc < kMinFrequencyHz) fc = kMinFrequencyHz;
    double bw = bandwidthHz;
    if (!(bw > 0.0) || !std::isfinite(bw)) bw = 1000.0;
    bw = std::min(std::max(bw, static_cast<double>(kMinBandwidthHz)), static_cast<double>(kMaxBandwidthHz));
    double Q = fc / bw;
    if (!(Q > 0.0) || !std::isfinite(Q)) Q = 1.0;

    const double w0 = 2.0 * kPi * fc / fs;
    const double cosw0 = std::cos(w0);
    const double sinw0 = std::sin(w0);
    const double alpha = sinw0 / (2.0 * Q);

    const double b0 = alpha;
    const double b1 = 0.0;
    const double b2 = -alpha;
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

void DeEsser::updateCoefficients() noexcept
{
    const double fs = sampleRate_ > 0.0 ? sampleRate_ : 48000.0;
    auto coef = [fs](float ms) noexcept -> float {
        const double tau = (static_cast<double>(ms) / 1000.0) * fs;
        if (tau <= 1.0) return 1.0f;
        const float c = static_cast<float>(1.0 - std::exp(-1.0 / tau));
        return (c > 0.0f && c <= 1.0f) ? c : 1.0f;
    };
    attackCoeff_ = coef(clampf(attackMs_.load(std::memory_order_relaxed), kMinAttackMs, kMaxAttackMs));
    releaseCoeff_ = coef(clampf(releaseMs_.load(std::memory_order_relaxed), kMinReleaseMs, kMaxReleaseMs));
}

void DeEsser::recomputeBandPass() noexcept
{
    const float fc = clampFrequency(frequencyHz_.load(std::memory_order_relaxed));
    const float bw = clampf(bandwidthHz_.load(std::memory_order_relaxed), kMinBandwidthHz, kMaxBandwidthHz);
    bp_ = designBandPass(sampleRate_, fc, bw);
    bpDet_ = bp_;
}

void DeEsser::prepare(const ProcessSpec& spec)
{
    sampleRate_ = spec.sampleRate > 0.0 ? spec.sampleRate : 48000.0;
    recomputeBandPass();
    updateCoefficients();
    reset();
    prepared_ = true;
}

void DeEsser::reset() noexcept
{
    audioBand_ = Biquad{};
    detBand_ = Biquad{};
    detEnv_ = 0.0f;
    gain_ = 1.0f;
    gainReductionDb_.store(0.0f, std::memory_order_relaxed);
}

void DeEsser::setParameter(ParameterId id, float value) noexcept
{
    if (!std::isfinite(value)) return;
    if (id == kParamFrequency)
    {
        frequencyHz_.store(clampFrequency(value), std::memory_order_relaxed);
        recomputeBandPass();
    }
    else if (id == kParamBandwidth)
    {
        bandwidthHz_.store(clampf(value, kMinBandwidthHz, kMaxBandwidthHz), std::memory_order_relaxed);
        recomputeBandPass();
    }
    else if (id == kParamThreshold)
        thresholdDb_.store(clampf(value, kMinThresholdDb, kMaxThresholdDb), std::memory_order_relaxed);
    else if (id == kParamMaxReduction)
        maxReductionDb_.store(clampf(value, kMinMaxReductionDb, kMaxMaxReductionDb), std::memory_order_relaxed);
    else if (id == kParamAttack)
    {
        attackMs_.store(clampf(value, kMinAttackMs, kMaxAttackMs), std::memory_order_relaxed);
        updateCoefficients();
    }
    else if (id == kParamRelease)
    {
        releaseMs_.store(clampf(value, kMinReleaseMs, kMaxReleaseMs), std::memory_order_relaxed);
        updateCoefficients();
    }
}

float DeEsser::getParameter(ParameterId id, float fallback) const noexcept
{
    if (id == kParamFrequency) return frequencyHz_.load(std::memory_order_relaxed);
    if (id == kParamBandwidth) return bandwidthHz_.load(std::memory_order_relaxed);
    if (id == kParamThreshold) return thresholdDb_.load(std::memory_order_relaxed);
    if (id == kParamMaxReduction) return maxReductionDb_.load(std::memory_order_relaxed);
    if (id == kParamAttack) return attackMs_.load(std::memory_order_relaxed);
    if (id == kParamRelease) return releaseMs_.load(std::memory_order_relaxed);
    return fallback;
}

void DeEsser::process(AudioBlock& block) noexcept
{
    if (!isEnabled()) return;
    if (!prepared_ || block.samples == nullptr || block.numSamples <= 0) return;

    const int n = block.numSamples;
    const float thresholdDb = thresholdDb_.load(std::memory_order_relaxed);
    const float maxReduction = maxReductionDb_.load(std::memory_order_relaxed);
    const float attackC = attackCoeff_;
    const float releaseC = releaseCoeff_;

    const float b0 = bp_.b0, b1 = bp_.b1, b2 = bp_.b2, a1 = bp_.a1, a2 = bp_.a2;

    float aS1 = audioBand_.s1, aS2 = audioBand_.s2;
    float dS1 = detBand_.s1, dS2 = detBand_.s2;
    float detEnv = detEnv_;
    float gain = gain_;

    for (int i = 0; i < n; ++i)
    {
        const float x = sanitizeSample(block.samples[i]);

        const float bandY = b0 * x + aS1;
        aS1 = b1 * x - a1 * bandY + aS2;
        aS2 = b2 * x - a2 * bandY;
        aS1 = flushDenormal(sanitize(aS1));
        aS2 = flushDenormal(sanitize(aS2));
        const float band = sanitizeSample(bandY);

        const float detY = b0 * x + dS1;
        dS1 = b1 * x - a1 * detY + dS2;
        dS2 = b2 * x - a2 * detY;
        dS1 = flushDenormal(sanitize(dS1));
        dS2 = flushDenormal(sanitize(dS2));
        const float detBand = sanitizeSample(detY);

        const float lvl = std::fabs(detBand);
        if (lvl > detEnv) detEnv += (lvl - detEnv) * attackC;
        else detEnv += (lvl - detEnv) * releaseC;
        detEnv = flushDenormal(sanitize(detEnv));
        if (detEnv < 0.0f) detEnv = 0.0f;

        const float levelDb = linearToDb(detEnv);
        float reduction = 0.0f;
        if (levelDb > thresholdDb)
        {
            reduction = levelDb - thresholdDb;
            if (reduction > maxReduction) reduction = maxReduction;
            if (reduction < 0.0f || !std::isfinite(reduction)) reduction = 0.0f;
        }
        const float targetGain = dbToLinear(-reduction);

        if (targetGain < gain) gain += (targetGain - gain) * attackC;
        else gain += (targetGain - gain) * releaseC;
        gain = flushDenormal(sanitize(gain));
        if (gain < 0.0f) gain = 0.0f;
        if (gain > 1.0f) gain = 1.0f;
        if (!std::isfinite(gain)) gain = 1.0f;

        const float out = sanitizeSample(x + band * (gain - 1.0f));
        block.samples[i] = out;
    }

    audioBand_.s1 = aS1; audioBand_.s2 = aS2;
    detBand_.s1 = dS1; detBand_.s2 = dS2;
    detEnv_ = detEnv;
    gain_ = gain;

    float gr = -linearToDb(gain_ < kMinLinear ? kMinLinear : gain_);
    if (gr < 0.0f || !std::isfinite(gr)) gr = 0.0f;
    if (gr > maxReduction + 1e-3f) gr = maxReduction;
    gainReductionDb_.store(gr, std::memory_order_relaxed);
}

const std::array<parameters::ParameterDef, 6> DeEsser::kParameters = {{
    {"deesser.frequency", "Frequency", "Hz", DeEsser::kMinFrequencyHz, 20000.0f, DeEsser::kDefaultFrequencyHz, 1.0f, 1.0f, true},
    {"deesser.bandwidth", "Bandwidth", "Hz", DeEsser::kMinBandwidthHz, DeEsser::kMaxBandwidthHz, DeEsser::kDefaultBandwidthHz, 1.0f, 1.0f, true},
    {"deesser.threshold", "Threshold", "dB", DeEsser::kMinThresholdDb, DeEsser::kMaxThresholdDb, DeEsser::kDefaultThresholdDb, 0.1f, 1.0f, true},
    {"deesser.maxReduction", "Max Reduction", "dB", DeEsser::kMinMaxReductionDb, DeEsser::kMaxMaxReductionDb, DeEsser::kDefaultMaxReductionDb, 0.1f, 1.0f, true},
    {"deesser.attack", "Attack", "ms", DeEsser::kMinAttackMs, DeEsser::kMaxAttackMs, DeEsser::kDefaultAttackMs, 0.1f, 1.0f, true},
    {"deesser.release", "Release", "ms", DeEsser::kMinReleaseMs, DeEsser::kMaxReleaseMs, DeEsser::kDefaultReleaseMs, 1.0f, 1.0f, true}
}};

std::span<const parameters::ParameterDef> DeEsser::parameters() const noexcept
{
    return kParameters;
}
}
