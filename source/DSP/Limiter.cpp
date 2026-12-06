#include "Limiter.h"

#include <algorithm>
#include <cmath>

namespace radiomic::dsp
{

Limiter::Limiter() = default;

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

float Limiter::HalfBand::process(float x) noexcept
{
    z[static_cast<std::size_t>(idx)] = x;
    int p = idx;
    float acc = 0.0f;
    for (int t = 0; t < kHalfBandTaps; ++t)
    {
        acc += h[static_cast<std::size_t>(t)] * z[static_cast<std::size_t>(p)];
        p = (p + kHalfBandTaps - 1) % kHalfBandTaps;
    }
    idx = (idx + 1) % kHalfBandTaps;
    return acc;
}

void Limiter::designHalfBand() noexcept
{
    constexpr int center = kHalfBandTaps / 2;
    for (auto& stage : hb_)
    {
        double sum = 0.0;
        for (int i = 0; i < kHalfBandTaps; ++i)
        {
            const int m = i - center;
            double v = 0.0;
            if (m == 0)
            {
                v = 1.0;
            }
            else if ((m % 2) != 0)
            {
                v = std::sin(0.5 * kPiD * m) / (0.5 * kPiD * m);
            }
            const double w = 0.42 - 0.5 * std::cos(2.0 * kPiD * i / (kHalfBandTaps - 1)) + 0.08 * std::cos(4.0 * kPiD * i / (kHalfBandTaps - 1));
            v *= w;
            stage.h[static_cast<std::size_t>(i)] = static_cast<float>(v);
            sum += v;
        }
        if (std::fabs(sum) > 1e-9 && std::isfinite(sum))
        {
            for (int i = 0; i < kHalfBandTaps; ++i)
                stage.h[static_cast<std::size_t>(i)] = static_cast<float>(2.0 * stage.h[static_cast<std::size_t>(i)] / sum);
        }
        stage.reset();
    }
}

float Limiter::estimateTruePeak(float x) noexcept
{
    float peak = std::fabs(x);
    float s1e = hb_[0].process(x);
    float s1o = hb_[0].process(0.0f);
    float s2a = hb_[1].process(s1e);
    float s2b = hb_[1].process(0.0f);
    float s2c = hb_[1].process(s1o);
    float s2d = hb_[1].process(0.0f);
    peak = std::max(peak, std::fabs(s2a));
    peak = std::max(peak, std::fabs(s2b));
    peak = std::max(peak, std::fabs(s2c));
    peak = std::max(peak, std::fabs(s2d));
    return peak;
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

void Limiter::computeLookahead() noexcept
{
    const double fs = sampleRate_ > 0.0 ? sampleRate_ : 48000.0;
    const float ms = clampf(lookaheadMs_.load(std::memory_order_relaxed), kMinLookaheadMs, kMaxLookaheadMs);
    int samples = static_cast<int>(std::lround(ms / 1000.0 * fs));
    if (samples < 0) samples = 0;
    if (samples > kMaxLookaheadSamples) samples = kMaxLookaheadSamples;
    lookaheadSamples_ = samples;
}

void Limiter::prepare(const ProcessSpec& spec)
{
    sampleRate_ = spec.sampleRate > 0.0 ? spec.sampleRate : 48000.0;
    updateRelease();
    computeLookahead();
    designHalfBand();
    reset();
    prepared_ = true;
}

void Limiter::reset() noexcept
{
    gain_ = 1.0f;
    delay_.fill(0.0f);
    delayWrite_ = 0;
    dequeHead_ = 0;
    dequeTail_ = 0;
    dequeCount_ = 0;
    sampleCounter_ = 0;
    for (auto& stage : hb_)
        stage.reset();
    gainReductionDb_.store(0.0f, std::memory_order_relaxed);
    outputPeak_.store(0.0f, std::memory_order_relaxed);
    truePeakEstimate_.store(0.0f, std::memory_order_relaxed);
}

void Limiter::setParameter(ParameterId id, float value) noexcept
{
    if (!std::isfinite(value)) return;
    if (id == kParamCeiling)
        ceilingDb_.store(clampf(value, kMinCeilingDb, kMaxCeilingDb), std::memory_order_relaxed);
    else if (id == kParamRelease)
        releaseMs_.store(clampf(value, kMinReleaseMs, kMaxReleaseMs), std::memory_order_relaxed);
    else if (id == kParamLookahead)
        lookaheadMs_.store(clampf(value, kMinLookaheadMs, kMaxLookaheadMs), std::memory_order_relaxed);
    else if (id == kParamTruePeak)
        truePeak_.store(value >= 0.5f ? 1 : 0, std::memory_order_relaxed);
}

float Limiter::getParameter(ParameterId id, float fallback) const noexcept
{
    if (id == kParamCeiling) return ceilingDb_.load(std::memory_order_relaxed);
    if (id == kParamRelease) return releaseMs_.load(std::memory_order_relaxed);
    if (id == kParamLookahead) return lookaheadMs_.load(std::memory_order_relaxed);
    if (id == kParamTruePeak) return static_cast<float>(truePeak_.load(std::memory_order_relaxed));
    return fallback;
}

void Limiter::process(AudioBlock& block) noexcept
{
    if (!isEnabled()) return;
    if (!prepared_ || block.samples == nullptr || block.numSamples <= 0) return;

    updateRelease();
    computeLookahead();

    const float ceilingDb = ceilingDb_.load(std::memory_order_relaxed);
    ceilingLin_ = dbToLinear(clampf(ceilingDb, kMinCeilingDb, kMaxCeilingDb));
    if (!(ceilingLin_ > 0.0f) || !std::isfinite(ceilingLin_)) ceilingLin_ = 1.0f;
    const float ceiling = ceilingLin_;
    const float releaseC = releaseCoeff_;
    const int lookahead = lookaheadSamples_;
    const int window = lookahead + 1;
    const bool truePeakOn = truePeak_.load(std::memory_order_relaxed) != 0;
    const int n = block.numSamples;

    float gain = gain_;
    float outPeak = 0.0f;
    float tpMax = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float x = sanitizeSample(block.samples[i]);

        float peak = std::fabs(x);
        if (truePeakOn)
        {
            const float tp = estimateTruePeak(x);
            if (tp > peak) peak = tp;
        }
        if (!std::isfinite(peak) || peak < 0.0f) peak = 0.0f;
        if (peak > tpMax) tpMax = peak;

        float target = 1.0f;
        if (peak > ceiling && peak > kMinLinear)
            target = ceiling / peak;
        if (target > 1.0f) target = 1.0f;
        if (!std::isfinite(target) || target < 0.0f) target = 1.0f;

        while (dequeCount_ > 0 && deque_[static_cast<std::size_t>(dequeTail_ == 0 ? (kMaxLookaheadSamples + 2) - 1 : dequeTail_ - 1)].value >= target)
        {
            dequeTail_ = (dequeTail_ == 0) ? (kMaxLookaheadSamples + 2) - 1 : dequeTail_ - 1;
            --dequeCount_;
        }
        deque_[static_cast<std::size_t>(dequeTail_)] = {target, sampleCounter_};
        dequeTail_ = (dequeTail_ + 1) % (kMaxLookaheadSamples + 2);
        ++dequeCount_;

        while (dequeCount_ > 0 && deque_[static_cast<std::size_t>(dequeHead_)].index < sampleCounter_ - lookahead)
        {
            dequeHead_ = (dequeHead_ + 1) % (kMaxLookaheadSamples + 2);
            --dequeCount_;
        }
        (void) window;

        const float minTarget = dequeCount_ > 0 ? deque_[static_cast<std::size_t>(dequeHead_)].value : target;

        if (minTarget < gain)
            gain = minTarget;
        else
            gain += (minTarget - gain) * releaseC;

        if (!std::isfinite(gain)) gain = minTarget;
        if (gain < 0.0f) gain = 0.0f;
        if (gain > 1.0f) gain = 1.0f;

        delay_[static_cast<std::size_t>(delayWrite_)] = x;
        const int readIdx = (delayWrite_ - lookahead + kDelayCapacity) % kDelayCapacity;
        const float delayed = delay_[static_cast<std::size_t>(readIdx)];
        delayWrite_ = (delayWrite_ + 1) % kDelayCapacity;

        float y = delayed * gain;
        if (!std::isfinite(y)) y = 0.0f;
        if (y > ceiling) y = ceiling;
        if (y < -ceiling) y = -ceiling;

        const float ay = std::fabs(y);
        if (ay > outPeak) outPeak = ay;

        block.samples[i] = sanitizeSample(y);
        ++sampleCounter_;
    }

    gain_ = flushDenormal(sanitize(gain));
    if (!std::isfinite(gain_)) gain_ = 1.0f;

    float gr = -linearToDb(gain_ < kMinLinear ? kMinLinear : gain_);
    if (gr < 0.0f || !std::isfinite(gr)) gr = 0.0f;
    gainReductionDb_.store(gr, std::memory_order_relaxed);
    outputPeak_.store(outPeak, std::memory_order_relaxed);
    truePeakEstimate_.store(tpMax, std::memory_order_relaxed);
}

const std::array<parameters::ParameterDef, 4> Limiter::kParameters = {{
    {"limiter.ceiling", "Ceiling", "dB", kMinCeilingDb, kMaxCeilingDb, kDefaultCeilingDb, 0.1f, 1.0f, true},
    {"limiter.release", "Release", "ms", kMinReleaseMs, kMaxReleaseMs, kDefaultReleaseMs, 1.0f, 1.0f, true},
    {"limiter.lookahead", "Lookahead", "ms", kMinLookaheadMs, kMaxLookaheadMs, kDefaultLookaheadMs, 0.1f, 1.0f, true},
    {"limiter.truePeak", "True peak", "", 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, true}
}};

std::span<const parameters::ParameterDef> Limiter::parameters() const noexcept
{
    return kParameters;
}

} 
