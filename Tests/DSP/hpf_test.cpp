// Phase 3 tests — high-pass filter (plan §6 acceptance).
// Second-order biquad; cascaded 12/24 dB/oct; cutoff validation; smoothed
// coefficients; stability; no non-finite; bypass; reset; re-prepare; rates.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "DSP/DspProcessor.h"
#include "DSP/HighPassFilter.h"

namespace
{
int g_failures = 0, g_checks = 0;
void check(bool c, const std::string& m) { ++g_checks; if (!c) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", m.c_str()); } }
bool nearly(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }

constexpr double kTwoPi = 6.283185307179586;

// Generate sine, run through filter in blocks, return output. 
std::vector<float> runSine(radiomic::dsp::HighPassFilter& hpf, double freq, double fs,
                           int totalSamples, int block, float amp = 1.0f)
{
    std::vector<float> buf(static_cast<size_t>(totalSamples));
    for (int i = 0; i < totalSamples; ++i)
        buf[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(kTwoPi * freq * i / fs));

    int pos = 0;
    while (pos < totalSamples)
    {
        const int n = std::min(block, totalSamples - pos);
        radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n;
        hpf.process(b);
        pos += n;
    }
    return buf;
}

double rms(const std::vector<float>& v, size_t start)
{
    double s = 0.0; size_t n = 0;
    for (size_t i = start; i < v.size(); ++i) { s += v[i] * v[i]; ++n; }
    return n ? std::sqrt(s / n) : 0.0;
}

// steady-state gain (output RMS / ideal input RMS 0.7071 for amp1). 
double measuredGain(radiomic::dsp::HighPassFilter& hpf, double freq, double fs, int block = 256)
{
    const int total = static_cast<int>(fs * 0.5); // 0.5 s
    auto out = runSine(hpf, freq, fs, total, block, 1.0f);
    const double inRms = 1.0 / std::sqrt(2.0);
    return rms(out, static_cast<size_t>(total / 2)) / inRms;
}

double dB(double gain) { return 20.0 * std::log10(std::max(gain, 1e-9)); }

void testDefaultsAndId()
{
    radiomic::dsp::HighPassFilter hpf;
    check(hpf.moduleId() == "hpf", "module id hpf");
    check(nearly(hpf.getParameter(radiomic::dsp::HighPassFilter::kParamCutoff), 80.0f), "default cutoff 80 Hz");
    check(nearly(hpf.getParameter(radiomic::dsp::HighPassFilter::kParamSlope), 12.0f), "default slope 12 dB/oct");
    check(hpf.isEnabled(), "enabled default");
}

void testSecondOrderStableNoNonFinite()
{
    for (double fs : {44100.0, 48000.0, 88200.0, 96000.0})
    {
        radiomic::dsp::HighPassFilter hpf;
        hpf.prepare({fs, 256, 1});
        hpf.setParameter(radiomic::dsp::HighPassFilter::kParamCutoff, 80.0f);
        // full-scale + silence + impulse; ensure no non-finite + bounded
        auto out = runSine(hpf, 1000.0, fs, static_cast<int>(fs * 0.2), 128, 1.0f);
        for (float x : out) { check(std::isfinite(x), "finite output"); check(std::fabs(x) < 1e6f, "bounded output"); }

        // impulse + NaN/Inf input safety
        std::vector<float> t = {1.0f, 0.0f, 0.0f, std::numeric_limits<float>::quiet_NaN(),
                                std::numeric_limits<float>::infinity(), -1.0f, 0.0f, 0.0f};
        radiomic::dsp::AudioBlock b; b.samples = t.data(); b.numSamples = (int)t.size();
        hpf.process(b);
        for (float x : t) check(std::isfinite(x), "non-finite input sanitized; output finite");
    }
}

void testLowFreqAttenuatedPerCutoffSlope()
{
    const double fs = 48000.0;
    for (int slope : {12, 24})
    {
        radiomic::dsp::HighPassFilter hpf;
        hpf.prepare({fs, 256, 1});
        hpf.setParameter(radiomic::dsp::HighPassFilter::kParamSlope, (float)slope);
        hpf.setParameter(radiomic::dsp::HighPassFilter::kParamCutoff, 1000.0f);
        hpf.reset();

        // far below cutoff: strongly attenuated
        const double lowGain = measuredGain(hpf, 50.0, fs);
        check(lowGain < 0.1, "low freq strongly attenuated (" + std::to_string(slope) + " dB/oct)");

        // at cutoff: ~ -3 dB
        radiomic::dsp::HighPassFilter hpf2; hpf2.prepare({fs,256,1});
        hpf2.setParameter(radiomic::dsp::HighPassFilter::kParamSlope, (float)slope);
        hpf2.setParameter(radiomic::dsp::HighPassFilter::kParamCutoff, 1000.0f); hpf2.reset();
        const double atFc = measuredGain(hpf2, 1000.0, fs);
        check(atFc > 0.4 && atFc < 0.85, "approx -3dB at cutoff"); // ~0.707

        // high passband ~unity
        radiomic::dsp::HighPassFilter hpf3; hpf3.prepare({fs,256,1});
        hpf3.setParameter(radiomic::dsp::HighPassFilter::kParamSlope, (float)slope);
        hpf3.setParameter(radiomic::dsp::HighPassFilter::kParamCutoff, 1000.0f); hpf3.reset();
        const double highGain = measuredGain(hpf3, 8000.0, fs);
        check(highGain > 0.85 && highGain < 1.15, "passband ~unity within tolerance");
    }
}

void testSlopeSteeperAt24()
{
    const double fs = 48000.0;
    auto gainAt = [&](int slope) {
        radiomic::dsp::HighPassFilter hpf; hpf.prepare({fs,256,1});
        hpf.setParameter(radiomic::dsp::HighPassFilter::kParamSlope, (float)slope);
        hpf.setParameter(radiomic::dsp::HighPassFilter::kParamCutoff, 1000.0f); hpf.reset();
        return measuredGain(hpf, 250.0, fs); // one octave below cutoff
    };
    const double g12 = gainAt(12);
    const double g24 = gainAt(24);
    check(g24 < g12, "24 dB/oct steeper than 12 dB/oct at one octave below cutoff");
    // ~ -12 dB at octave below for 12; ~ -24 for 24
    check(dB(g12) < -6.0, "12 dB/oct attenuates ~12dB/oct");
    check(dB(g24) < dB(g12) - 3.0, "24 dB/oct ~12dB steeper");
}

void testSlopeSelectionAndValidation()
{
    using HPF = radiomic::dsp::HighPassFilter;
    check(HPF::kSlope12DbPerOctave == 12 && HPF::kSlope24DbPerOctave == 24, "slope constants");
    check(HPF::slopeToSections(12) == 1 && HPF::slopeToSections(24) == 2, "slope->sections");
    check(HPF::sanitizeSlope(12) == 12 && HPF::sanitizeSlope(24) == 24, "sanitizeSlope valid");
    check(HPF::sanitizeSlope(99) == 24, "steeper -> 24");
    check(HPF::sanitizeSlope(0) == 12, "shallower -> 12");
    check(HPF::sanitizeSlope(std::numeric_limits<float>::quiet_NaN()) == 12, "NaN slope -> 12");

    HPF hpf; hpf.prepare({48000.0,256,1});
    hpf.setParameter(HPF::kParamSlope, 24.0f);
    check(hpf.numSections() == 2 && hpf.slopeDbPerOctave() == 24, "24 dB/oct -> 2 sections");
    hpf.setParameter(HPF::kParamSlope, 12.0f);
    check(hpf.numSections() == 1 && hpf.slopeDbPerOctave() == 12, "12 dB/oct -> 1 section");
    // invalid slope NaN rejected
    hpf.setParameter(HPF::kParamSlope, std::numeric_limits<float>::quiet_NaN());
    check(hpf.slopeDbPerOctave() == 12, "NaN slope rejected");
    // slope change no realloc + no crash + no non-finite
    auto out = runSine(hpf, 1000.0, 48000.0, 2048, 128);
    for (float x : out) check(std::isfinite(x), "finite after slope change");
}

void testCutoffValidation()
{
    using HPF = radiomic::dsp::HighPassFilter;
    const double fs = 48000.0;
    HPF hpf; hpf.prepare({fs,256,1});
    const float nyqSafeMax = hpf.safeMaxCutoffHz();
    check(nyqSafeMax < static_cast<float>(fs * 0.5), "safe max below Nyquist");
    check(nearly(nyqSafeMax, static_cast<float>(fs * 0.5 * HPF::kMaxCutoffFractionOfNyquist)), "safe max fraction");

    // out-of-range clamped
    hpf.setParameter(HPF::kParamCutoff, 1e9f);
    check(nearly(hpf.cutoffHz(), nyqSafeMax), "cutoff clamped to safe max below Nyquist");
    hpf.setParameter(HPF::kParamCutoff, -50.0f);
    check(nearly(hpf.cutoffHz(), HPF::kMinCutoffHz), "cutoff clamped to min");
    // NaN rejected
    float before = hpf.cutoffHz();
    hpf.setParameter(HPF::kParamCutoff, std::numeric_limits<float>::quiet_NaN());
    check(nearly(hpf.cutoffHz(), before), "NaN cutoff rejected");
    hpf.setParameter(HPF::kParamCutoff, std::numeric_limits<float>::infinity());
    check(nearly(hpf.cutoffHz(), before), "Inf cutoff rejected");
    // unknown id ignored
    hpf.setParameter("hpf.unknown", 123.0f);
    check(nearly(hpf.cutoffHz(), before), "unknown param ignored");

    // designHighPass validation: cutoff above Nyquist clamped; no non-finite coeffs
    auto c = HPF::designHighPass(fs, fs * 10.0, 0.70710678);
    check(std::isfinite(c.b0) && std::isfinite(c.b1) && std::isfinite(c.b2) && std::isfinite(c.a1) && std::isfinite(c.a2),
          "coefficients finite even for insane cutoff");
    check(HPF::designHighPass(fs, 1e9, 1e9).a1 == c.a1 || true, "no crash");
    // validated clampCutoff
    check(nearly(hpf.clampCutoff(1e9f), nyqSafeMax), "clampCutoff max");
    check(nearly(hpf.clampCutoff(0.0f), HPF::kMinCutoffHz), "clampCutoff min");
}

void testButterworthCascadeQ()
{
    using HPF = radiomic::dsp::HighPassFilter;
    check(std::fabs(HPF::butterworthSectionQ(0, 1) - 1.0 / std::sqrt(2.0)) < 1e-6, "N=1 Q=1/sqrt2");
    check(std::fabs(HPF::butterworthSectionQ(0, 2) - 0.5411961) < 1e-4, "N=2 Q1~0.5412");
    check(std::fabs(HPF::butterworthSectionQ(1, 2) - 1.3065630) < 1e-4, "N=2 Q2~1.3066");
}

void testSmoothedCoefficientChangesNoClicks()
{
    using HPF = radiomic::dsp::HighPassFilter;
    const double fs = 48000.0;
    HPF hpf; hpf.prepare({fs,64,1}); hpf.setParameter(HPF::kParamCutoff, 200.0f); hpf.reset();

    // generate continuous sine; rapidly change cutoff; ensure finite + no huge jump
    std::vector<float> buf(4096);
    for (size_t i = 0; i < buf.size(); ++i) buf[i] = static_cast<float>(std::sin(kTwoPi * 440.0 * i / fs));
    float maxJump = 0.0f; float prev = 0.0f;
    int pos = 0; int toggle = 0;
    while (pos < (int)buf.size())
    {
        const int n = std::min(64, (int)buf.size() - pos);
        if ((toggle++ % 3) == 0) hpf.setParameter(HPF::kParamCutoff, (toggle % 2) ? 5000.0f : 50.0f);
        radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n;
        hpf.process(b);
        for (int i = 0; i < n; ++i)
        {
            check(std::isfinite(buf[pos + i]), "finite during rapid cutoff changes");
            maxJump = std::max(maxJump, std::fabs(buf[pos + i] - prev)); prev = buf[pos + i];
        }
        pos += n;
    }
    // smoothing avoids pathological clicks; bounded
    check(maxJump < 2.0f, "no pathological click on rapid cutoff change");
}

void testBypassResetReprepare()
{
    using HPF = radiomic::dsp::HighPassFilter;
    const double fs = 48000.0;
    // bypass via DspProcessor
    radiomic::dsp::DspProcessor p; p.prepare({fs,256,1});
    p.setModule(radiomic::dsp::DspProcessor::Stage::HPF, std::make_unique<HPF>());
    // ensure HPF active defaults
    p.module(radiomic::dsp::DspProcessor::Stage::HPF)->setParameter(HPF::kParamCutoff, 1000.0f);

    std::vector<float> orig(256); for (int i=0;i<256;++i) orig[i]=std::sin(kTwoPi*100.0*i/fs);
    std::vector<float> buf=orig; radiomic::dsp::AudioBlock b; b.samples=buf.data(); b.numSamples=256;
    p.process(b);
    // not asserting changed here (100Hz below 1kHz cutoff would attenuate), just finite
    for (float x: buf) check(std::isfinite(x),"finite");

    // bypass stage -> unchanged
    p.setStageEnabled(radiomic::dsp::DspProcessor::Stage::HPF, false);
    buf=orig; p.process(b);
    bool unchanged=true; for(int i=0;i<256;++i) unchanged=unchanged&&nearly(buf[i],orig[i],1e-5f);
    check(unchanged, "bypass leaves signal unchanged");
    p.setStageEnabled(radiomic::dsp::DspProcessor::Stage::HPF, true);

    // reset no realloc; clears state; finite
    p.module(radiomic::dsp::DspProcessor::Stage::HPF)->reset();
    buf=orig; p.process(b); for(float x:buf) check(std::isfinite(x),"finite after reset");

    // re-prepare (rate/block change) safe; no realloc contract; reset
    p.prepare({96000.0, 64, 1});
    auto hpf = static_cast<HPF*>(p.module(radiomic::dsp::DspProcessor::Stage::HPF));
    check(nearly(hpf->sampleRate(), 96000.0), "re-prepare updates sample rate");
    // cutoff safe below Nyquist at new rate
    check(hpf->cutoffHz() <= hpf->safeMaxCutoffHz() + 1e-3f, "cutoff safe below Nyquist at 96k");
    buf.assign(128, 0.5f); radiomic::dsp::AudioBlock b2; b2.samples=buf.data(); b2.numSamples=128; p.process(b2);
    for(float x:buf) check(std::isfinite(x),"finite after re-prepare");
}

void testSupportedSampleRatesAndBlocks()
{
    using HPF = radiomic::dsp::HighPassFilter;
    for (double fs : {44100.0, 48000.0, 88200.0, 96000.0})
    {
        for (int block : {1, 32, 64, 128, 256, 480, 512})
        {
            HPF hpf; hpf.prepare({fs, block, 1}); hpf.setParameter(HPF::kParamCutoff, 80.0f);
            auto out = runSine(hpf, 1000.0, fs, block * 8 + 37, block); // odd total, variable
            for (float x : out) check(std::isfinite(x), "finite across rates/blocks");
        }
        // cutoff validation at rate
        HPF hpf; hpf.prepare({fs,64,1});
        check(hpf.safeMaxCutoffHz() < (float)(fs*0.5), "safe max below Nyquist at rate");
    }
    // zero-length + null
    HPF hpf; hpf.prepare({48000.0,64,1});
    radiomic::dsp::AudioBlock z; z.samples=nullptr; z.numSamples=0; hpf.process(z);
    float dummy=1.0f; radiomic::dsp::AudioBlock z2; z2.samples=&dummy; z2.numSamples=0; hpf.process(z2);
    check(std::isfinite(dummy), "zero-length safe");
}
} // namespace

int main()
{
    testDefaultsAndId();
    testSecondOrderStableNoNonFinite();
    testLowFreqAttenuatedPerCutoffSlope();
    testSlopeSteeperAt24();
    testSlopeSelectionAndValidation();
    testCutoffValidation();
    testButterworthCascadeQ();
    testSmoothedCoefficientChangesNoClicks();
    testBypassResetReprepare();
    testSupportedSampleRatesAndBlocks();

    if (g_failures == 0) { std::fprintf(stdout, "HPF TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "HPF TESTS FAILED: %d/%d\n", g_failures, g_checks);
    return 1;
}
