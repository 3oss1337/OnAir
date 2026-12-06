#include "ParametricEQ.h"

#include <cmath>
#include <complex>
#include <cstring>

namespace radiomic::dsp
{

float ParametricEQ::clampf(float v, float lo, float hi) noexcept
{
    if (!std::isfinite(v)) return lo;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float ParametricEQ::safeMaxFrequencyHz() const noexcept
{
    const double nyq = (sampleRate_ > 0.0 ? sampleRate_ : 48000.0) * 0.5;
    return static_cast<float>(nyq * kMaxFrequencyFractionOfNyquist);
}

float ParametricEQ::clampFrequency(float hz) const noexcept
{
    if (!std::isfinite(hz)) return 1000.0f;
    const float maxF = safeMaxFrequencyHz();
    if (maxF < kMinFrequencyHz) return kMinFrequencyHz;
    if (hz < kMinFrequencyHz) return kMinFrequencyHz;
    if (hz > maxF) return maxF;
    return hz;
}

ParametricEQ::BiquadCoeffs ParametricEQ::designLowShelf(double sampleRate, double freq, double gainDb, double q) noexcept
{
    BiquadCoeffs c;
    const double fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    double fc = freq; if (!(fc > 0.0) || !std::isfinite(fc)) fc = 100.0; fc = std::min(std::max(fc, static_cast<double>(kMinFrequencyHz)), fs * 0.5 * kMaxFrequencyFractionOfNyquist);
    double Q = q; if (!(Q > 0.0) || !std::isfinite(Q)) Q = kDefaultQ; Q = std::min(std::max(Q, static_cast<double>(kMinQ)), static_cast<double>(kMaxQ));
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cosw0 = std::cos(w0); const double sinw0 = std::sin(w0);
    const double alpha = sinw0 / (2.0 * Q);
    const double sqA = std::sqrt(A);
    const double b0 = A * ((A + 1.0) - (A - 1.0) * cosw0 + 2.0 * sqA * alpha);
    const double b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosw0);
    const double b2 = A * ((A + 1.0) - (A - 1.0) * cosw0 - 2.0 * sqA * alpha);
    const double a0 = (A + 1.0) + (A - 1.0) * cosw0 + 2.0 * sqA * alpha;
    const double a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosw0);
    const double a2 = (A + 1.0) + (A - 1.0) * cosw0 - 2.0 * sqA * alpha;
    const double inv = (a0 != 0.0 && std::isfinite(a0)) ? 1.0 / a0 : 1.0;
    c.b0 = static_cast<float>(b0 * inv); c.b1 = static_cast<float>(b1 * inv); c.b2 = static_cast<float>(b2 * inv); c.a1 = static_cast<float>(a1 * inv); c.a2 = static_cast<float>(a2 * inv);
    if (!std::isfinite(c.b0)) c.b0 = 1.0f; if (!std::isfinite(c.b1)) c.b1 = 0.0f; if (!std::isfinite(c.b2)) c.b2 = 0.0f; if (!std::isfinite(c.a1)) c.a1 = 0.0f; if (!std::isfinite(c.a2)) c.a2 = 0.0f;
    return c;
}

ParametricEQ::BiquadCoeffs ParametricEQ::designHighShelf(double sampleRate, double freq, double gainDb, double q) noexcept
{
    BiquadCoeffs c;
    const double fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    double fc = freq; if (!(fc > 0.0) || !std::isfinite(fc)) fc = 10000.0; fc = std::min(std::max(fc, static_cast<double>(kMinFrequencyHz)), fs * 0.5 * kMaxFrequencyFractionOfNyquist);
    double Q = q; if (!(Q > 0.0) || !std::isfinite(Q)) Q = kDefaultQ; Q = std::min(std::max(Q, static_cast<double>(kMinQ)), static_cast<double>(kMaxQ));
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cosw0 = std::cos(w0); const double sinw0 = std::sin(w0);
    const double alpha = sinw0 / (2.0 * Q);
    const double sqA = std::sqrt(A);
    const double b0 = A * ((A + 1.0) + (A - 1.0) * cosw0 + 2.0 * sqA * alpha);
    const double b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosw0);
    const double b2 = A * ((A + 1.0) + (A - 1.0) * cosw0 - 2.0 * sqA * alpha);
    const double a0 = (A + 1.0) - (A - 1.0) * cosw0 + 2.0 * sqA * alpha;
    const double a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosw0);
    const double a2 = (A + 1.0) - (A - 1.0) * cosw0 - 2.0 * sqA * alpha;
    const double inv = (a0 != 0.0 && std::isfinite(a0)) ? 1.0 / a0 : 1.0;
    c.b0 = static_cast<float>(b0 * inv); c.b1 = static_cast<float>(b1 * inv); c.b2 = static_cast<float>(b2 * inv); c.a1 = static_cast<float>(a1 * inv); c.a2 = static_cast<float>(a2 * inv);
    if (!std::isfinite(c.b0)) c.b0 = 1.0f; if (!std::isfinite(c.b1)) c.b1 = 0.0f; if (!std::isfinite(c.b2)) c.b2 = 0.0f; if (!std::isfinite(c.a1)) c.a1 = 0.0f; if (!std::isfinite(c.a2)) c.a2 = 0.0f;
    return c;
}

ParametricEQ::BiquadCoeffs ParametricEQ::designPeaking(double sampleRate, double freq, double gainDb, double q) noexcept
{
    BiquadCoeffs c;
    const double fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    double fc = freq; if (!(fc > 0.0) || !std::isfinite(fc)) fc = 1000.0; fc = std::min(std::max(fc, static_cast<double>(kMinFrequencyHz)), fs * 0.5 * kMaxFrequencyFractionOfNyquist);
    double Q = q; if (!(Q > 0.0) || !std::isfinite(Q)) Q = kDefaultQ; Q = std::min(std::max(Q, static_cast<double>(kMinQ)), static_cast<double>(kMaxQ));
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * fc / fs;
    const double cosw0 = std::cos(w0); const double sinw0 = std::sin(w0);
    const double alpha = sinw0 / (2.0 * Q);
    const double b0 = 1.0 + alpha * A;
    const double b1 = -2.0 * cosw0;
    const double b2 = 1.0 - alpha * A;
    const double a0 = 1.0 + alpha / A;
    const double a1 = -2.0 * cosw0;
    const double a2 = 1.0 - alpha / A;
    const double inv = (a0 != 0.0 && std::isfinite(a0)) ? 1.0 / a0 : 1.0;
    c.b0 = static_cast<float>(b0 * inv); c.b1 = static_cast<float>(b1 * inv); c.b2 = static_cast<float>(b2 * inv); c.a1 = static_cast<float>(a1 * inv); c.a2 = static_cast<float>(a2 * inv);
    if (!std::isfinite(c.b0)) c.b0 = 1.0f; if (!std::isfinite(c.b1)) c.b1 = 0.0f; if (!std::isfinite(c.b2)) c.b2 = 0.0f; if (!std::isfinite(c.a1)) c.a1 = 0.0f; if (!std::isfinite(c.a2)) c.a2 = 0.0f;
    return c;
}

float ParametricEQ::magnitudeResponseDb(double freqHz) const noexcept
{
    const double fs = sampleRate_ > 0.0 ? sampleRate_ : 48000.0;
    if (!std::isfinite(freqHz) || freqHz <= 0.0)
        return 0.0f;
    const double w = 2.0 * kPi * freqHz / fs;
    const std::complex<double> z1 = std::polar(1.0, -w);
    const std::complex<double> z2 = z1 * z1;

    double mag = 1.0;
    for (const auto& band : bands_)
    {
        const auto& c = band.target;
        const std::complex<double> num = static_cast<double>(c.b0) + static_cast<double>(c.b1) * z1 + static_cast<double>(c.b2) * z2;
        const std::complex<double> den = 1.0 + static_cast<double>(c.a1) * z1 + static_cast<double>(c.a2) * z2;
        const double denAbs = std::abs(den);
        if (denAbs > 1e-12)
            mag *= std::abs(num) / denAbs;
    }
    if (!std::isfinite(mag) || mag < 1e-9)
        mag = 1e-9;
    return static_cast<float>(20.0 * std::log10(mag));
}

void ParametricEQ::recomputeTargets() noexcept
{
    const double fs = sampleRate_;
    for (int b = 0; b < kNumBands; ++b)
    {
        auto& p = params_[static_cast<std::size_t>(b)];
        auto& band = bands_[static_cast<std::size_t>(b)];
        if (!p.enabled.load(std::memory_order_relaxed))
        {
            band.target = BiquadCoeffs{};
            continue;
        }
        const double freq = clampFrequency(p.frequency.load(std::memory_order_relaxed));
        const double gain = clampGainDb(p.gainDb.load(std::memory_order_relaxed));
        const double q = clampQ(p.q.load(std::memory_order_relaxed));
        switch (kBandTypes[static_cast<std::size_t>(b)])
        {
            case BandType::LowShelf: band.target = designLowShelf(fs, freq, gain, q); break;
            case BandType::Bell: band.target = designPeaking(fs, freq, gain, q); break;
            case BandType::HighShelf: band.target = designHighShelf(fs, freq, gain, q); break;
        }
    }
}

void ParametricEQ::snapCoefficients() noexcept
{
    for (auto& band : bands_)
        band.current = band.target;
}

void ParametricEQ::clearState() noexcept
{
    for (auto& band : bands_)
    {
        band.s1 = 0.0f; band.s2 = 0.0f;
    }
}

void ParametricEQ::prepare(const ProcessSpec& spec)
{
    sampleRate_ = spec.sampleRate > 0.0 ? spec.sampleRate : 48000.0;
    const double rampSamples = (sampleRate_ * kSmoothingMs) / 1000.0;
    smooth_ = rampSamples <= 1.0 ? 0.0f : static_cast<float>(1.0 - std::exp(-1.0 / rampSamples));
    if (!(smooth_ > 0.0f && smooth_ <= 1.0f)) smooth_ = 0.0f;

    const float defFreq[kNumBands] = {120.0f, 1000.0f, 4000.0f, 10000.0f};
    for (int b = 0; b < kNumBands; ++b)
    {
        params_[static_cast<std::size_t>(b)].enabled.store(true, std::memory_order_relaxed);
        params_[static_cast<std::size_t>(b)].frequency.store(defFreq[b], std::memory_order_relaxed);
        params_[static_cast<std::size_t>(b)].gainDb.store(kDefaultGainDb, std::memory_order_relaxed);
        params_[static_cast<std::size_t>(b)].q.store(kDefaultQ, std::memory_order_relaxed);
    }

    recomputeTargets();
    snapCoefficients();
    clearState();
    prepared_ = true;
}

void ParametricEQ::reset() noexcept
{
    clearState();
    recomputeTargets();
    snapCoefficients();
}

int ParametricEQ::bandIndex(std::string_view id, std::string_view suffix) const noexcept
{
    if (id.size() < 9) return -1;
    if (id.substr(0, 4) != "eq.b" && id.substr(0, 4) != "eq.B") return -1;
    if (id.substr(id.size() - suffix.size()) != suffix) return -1;
    int idx = -1;
    if (id.substr(4, id.size() - 4 - suffix.size()) == "and1" || id.substr(4, id.size() - 4 - suffix.size()) == "1") idx = 0;
    else if (id.substr(4, id.size() - 4 - suffix.size()) == "and2" || id.substr(4, id.size() - 4 - suffix.size()) == "2") idx = 1;
    else if (id.substr(4, id.size() - 4 - suffix.size()) == "and3" || id.substr(4, id.size() - 4 - suffix.size()) == "3") idx = 2;
    else if (id.substr(4, id.size() - 4 - suffix.size()) == "and4" || id.substr(4, id.size() - 4 - suffix.size()) == "4") idx = 3;
    return idx;
}

void ParametricEQ::setBandEnabled(int band, bool enabled) noexcept
{
    if (band < 0 || band >= kNumBands) return;
    params_[static_cast<std::size_t>(band)].enabled.store(enabled, std::memory_order_relaxed);
}

bool ParametricEQ::isBandEnabled(int band) const noexcept
{
    if (band < 0 || band >= kNumBands) return false;
    return params_[static_cast<std::size_t>(band)].enabled.load(std::memory_order_relaxed);
}

void ParametricEQ::setParameter(ParameterId id, float value) noexcept
{
    if (!std::isfinite(value))
    {
        if (id.size() >= 8 && id.substr(id.size() - 8) == ".enabled") {}
        else return;
    }
    const int bEnabled = bandIndex(id, ".enabled");
    if (bEnabled >= 0) { setBandEnabled(bEnabled, value >= 0.5f); return; }
    const int bFreq = bandIndex(id, ".frequency");
    if (bFreq >= 0) { params_[static_cast<std::size_t>(bFreq)].frequency.store(clampFrequency(value), std::memory_order_relaxed); return; }
    const int bGain = bandIndex(id, ".gain");
    if (bGain >= 0) { params_[static_cast<std::size_t>(bGain)].gainDb.store(clampGainDb(value), std::memory_order_relaxed); return; }
    const int bQ = bandIndex(id, ".q");
    if (bQ >= 0) { params_[static_cast<std::size_t>(bQ)].q.store(clampQ(value), std::memory_order_relaxed); return; }
}

float ParametricEQ::getParameter(ParameterId id, float fallback) const noexcept
{
    const int bEnabled = bandIndex(id, ".enabled");
    if (bEnabled >= 0) return params_[static_cast<std::size_t>(bEnabled)].enabled.load(std::memory_order_relaxed) ? 1.0f : 0.0f;
    const int bFreq = bandIndex(id, ".frequency");
    if (bFreq >= 0) return params_[static_cast<std::size_t>(bFreq)].frequency.load(std::memory_order_relaxed);
    const int bGain = bandIndex(id, ".gain");
    if (bGain >= 0) return params_[static_cast<std::size_t>(bGain)].gainDb.load(std::memory_order_relaxed);
    const int bQ = bandIndex(id, ".q");
    if (bQ >= 0) return params_[static_cast<std::size_t>(bQ)].q.load(std::memory_order_relaxed);
    return fallback;
}

void ParametricEQ::process(AudioBlock& block) noexcept
{
    if (!isEnabled()) return;
    if (!prepared_ || block.samples == nullptr || block.numSamples <= 0) return;

    recomputeTargets();
    const int n = block.numSamples;
    const float smooth = smooth_;

    for (int i = 0; i < n; ++i)
    {
        float x = sanitizeSample(block.samples[i]);
        for (int b = 0; b < kNumBands; ++b)
        {
            auto& band = bands_[static_cast<std::size_t>(b)];
            if (smooth <= 0.0f) band.current = band.target;
            else
            {
                band.current.b0 += (band.target.b0 - band.current.b0) * smooth;
                band.current.b1 += (band.target.b1 - band.current.b1) * smooth;
                band.current.b2 += (band.target.b2 - band.current.b2) * smooth;
                band.current.a1 += (band.target.a1 - band.current.a1) * smooth;
                band.current.a2 += (band.target.a2 - band.current.a2) * smooth;
            }
            const float y = band.current.b0 * x + band.s1;
            band.s1 = band.current.b1 * x - band.current.a1 * y + band.s2;
            band.s2 = band.current.b2 * x - band.current.a2 * y;
            band.s1 = flushDenormal(sanitize(band.s1));
            band.s2 = flushDenormal(sanitize(band.s2));
            x = sanitizeSample(y);
        }
        block.samples[i] = sanitizeSample(x);
    }
}

const std::array<parameters::ParameterDef, ParametricEQ::kNumBands * 4> ParametricEQ::kParameters = []() {
    std::array<parameters::ParameterDef, kNumBands * 4> arr{};
    const char* suffixes[4] = {".enabled", ".frequency", ".gain", ".q"};
    const char* names[4] = {"Enable", "Frequency", "Gain", "Q"};
    const char* units[4] = {"", "Hz", "dB", ""};
    const float mn[4] = {0.0f, kMinFrequencyHz, kMinGainDb, kMinQ};
    const float mx[4] = {1.0f, 20000.0f, kMaxGainDb, kMaxQ};
    const float df[4] = {1.0f, 1000.0f, kDefaultGainDb, kDefaultQ};
    for (int b = 0; b < kNumBands; ++b)
    {
        std::string base = "eq.band" + std::to_string(b + 1);
        for (int s = 0; s < 4; ++s)
        {
            auto& d = arr[static_cast<std::size_t>(b * 4 + s)];
            d.id = base + suffixes[s];
            d.name = std::string(kBandNames[static_cast<std::size_t>(b)]) + " " + names[s];
            d.unit = units[s];
            d.minValue = mn[s]; d.maxValue = mx[s]; d.defaultValue = df[s]; d.step = 0.0f; d.skew = 1.0f; d.automatable = true;
        }
    }
    return arr;
}();

std::span<const parameters::ParameterDef> ParametricEQ::parameters() const noexcept
{
    return kParameters;
}

} 
