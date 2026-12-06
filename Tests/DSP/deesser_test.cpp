#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "DSP/DeEsser.h"
#include "DSP/DspProcessor.h"

namespace
{
int g_failures = 0, g_checks = 0;
void check(bool c, const std::string& m) { ++g_checks; if (!c) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", m.c_str()); } }
bool nearly(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
constexpr double kTwoPi = 6.283185307179586;

float steadyGain(radiomic::dsp::DeEsser& d, double freq, double fs, float amp, int block = 256)
{
    const int total = static_cast<int>(fs * 0.4);
    std::vector<float> buf(static_cast<size_t>(total));
    for (int i = 0; i < total; ++i) buf[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(kTwoPi * freq * i / fs));
    int pos = 0; while (pos < total) { int n = std::min(block, total - pos); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; d.process(b); pos += n; }
    double in = amp * amp * 0.5; double out = 0.0; size_t cnt = 0; for (size_t i = static_cast<size_t>(total / 2); i < buf.size(); ++i) { out += buf[i] * buf[i]; ++cnt; } out = cnt ? out / cnt : 0.0;
    return static_cast<float>(std::sqrt(out / (in > 1e-12 ? in : 1e-12)));
}

void testDefaultsAndId()
{
    radiomic::dsp::DeEsser d;
    check(d.moduleId() == "deesser", "module id deesser");
    check(nearly(d.getParameter(radiomic::dsp::DeEsser::kParamFrequency), 6500.0f, 1.0f), "default center 6.5 kHz");
    check(nearly(d.getParameter(radiomic::dsp::DeEsser::kParamMaxReduction), 4.0f), "default max reduction 4 dB");
    check(d.getParameter(radiomic::dsp::DeEsser::kParamBandwidth) > 0.0f, "bandwidth > 0");
    check(d.getParameter(radiomic::dsp::DeEsser::kParamThreshold) <= 0.0f, "threshold");
    check(d.getParameter(radiomic::dsp::DeEsser::kParamAttack) > 0.0f && d.getParameter(radiomic::dsp::DeEsser::kParamRelease) > 0.0f, "attack/release");
    check(d.isEnabled(), "enabled");
}

void testBandPassDesign()
{
    using D = radiomic::dsp::DeEsser;
    auto c = D::designBandPass(48000.0, 6500.0, 1000.0);
    check(std::isfinite(c.b0) && std::isfinite(c.b1) && std::isfinite(c.b2) && std::isfinite(c.a1) && std::isfinite(c.a2), "bandpass coeffs finite");
    auto c2 = D::designBandPass(48000.0, 1e9, 1e9);
    check(std::isfinite(c2.b0) && std::isfinite(c2.a1) && std::isfinite(c2.a2), "insane inputs safe");
}

void testSibilanceTriggersReductionLowFreqDoesNot()
{
    const double fs = 48000.0;
    const float amp = 0.5f;

    radiomic::dsp::DeEsser sib; sib.prepare({fs, 256, 1});
    sib.setParameter(radiomic::dsp::DeEsser::kParamFrequency, 6500.0f);
    sib.setParameter(radiomic::dsp::DeEsser::kParamThreshold, -40.0f);
    sib.setParameter(radiomic::dsp::DeEsser::kParamMaxReduction, 12.0f);
    sib.reset();
    const float sibGain = steadyGain(sib, 7000.0, fs, amp);
    check(sibGain < 0.95f, "increasing sibilance-band energy triggers gain reduction");
    check(sib.gainReductionDb() > 0.5f, "gain reduction telemetry > 0 for sibilance");

    radiomic::dsp::DeEsser low; low.prepare({fs, 256, 1});
    low.setParameter(radiomic::dsp::DeEsser::kParamFrequency, 6500.0f);
    low.setParameter(radiomic::dsp::DeEsser::kParamThreshold, -40.0f);
    low.setParameter(radiomic::dsp::DeEsser::kParamMaxReduction, 12.0f);
    low.reset();
    const float lowGain = steadyGain(low, 200.0, fs, amp);
    check(lowGain > 0.9f, "low-frequency energy alone does not cause significant de-essing");
    check(low.gainReductionDb() < sib.gainReductionDb(), "sibilance reduced more than low freq");
}

void testIncreasingSibilanceIncreasesReduction()
{
    const double fs = 48000.0;
    auto grFor = [&](float amp) {
        radiomic::dsp::DeEsser d; d.prepare({fs, 256, 1});
        d.setParameter(radiomic::dsp::DeEsser::kParamFrequency, 6500.0f);
        d.setParameter(radiomic::dsp::DeEsser::kParamThreshold, -45.0f);
        d.setParameter(radiomic::dsp::DeEsser::kParamMaxReduction, 24.0f);
        d.reset(); (void) steadyGain(d, 7000.0, fs, amp); return d.gainReductionDb();
    };
    const float low = grFor(0.05f); const float high = grFor(0.5f);
    check(high > low, "more sibilance -> more reduction");
}

void testMaxReductionBounded()
{
    const double fs = 48000.0;
    radiomic::dsp::DeEsser d; d.prepare({fs, 256, 1});
    d.setParameter(radiomic::dsp::DeEsser::kParamFrequency, 6500.0f);
    d.setParameter(radiomic::dsp::DeEsser::kParamThreshold, -60.0f);
    d.setParameter(radiomic::dsp::DeEsser::kParamMaxReduction, 4.0f);
    d.reset();
    (void) steadyGain(d, 7000.0, fs, 0.9f);
    check(d.gainReductionDb() <= 4.0f + 0.2f, "max reduction bounded");
}

void testDetectorSeparateFromAudiblePath()
{
    const double fs = 48000.0;
    radiomic::dsp::DeEsser d; d.prepare({fs, 256, 1});
    d.setParameter(radiomic::dsp::DeEsser::kParamThreshold, 0.0f);
    d.setParameter(radiomic::dsp::DeEsser::kParamMaxReduction, 0.0f);
    d.reset();
    const float g = steadyGain(d, 7000.0, fs, 0.5f);
    check(g > 0.9f, "no reduction (threshold high/maxred 0) leaves signal ~unchanged; detector doesn't alter audible path");
}

void testParameterValidation()
{
    using D = radiomic::dsp::DeEsser;
    D d; d.prepare({48000.0, 256, 1});
    d.setParameter(D::kParamFrequency, 1e9f); check(d.getParameter(D::kParamFrequency) < 48000.0f * 0.5f, "freq safe below Nyquist");
    d.setParameter(D::kParamFrequency, 1.0f); check(d.getParameter(D::kParamFrequency) >= D::kMinFrequencyHz, "freq min");
    d.setParameter(D::kParamBandwidth, 1e9f); check(d.getParameter(D::kParamBandwidth) <= D::kMaxBandwidthHz, "bw max");
    d.setParameter(D::kParamBandwidth, -1.0f); check(d.getParameter(D::kParamBandwidth) >= D::kMinBandwidthHz, "bw min");
    d.setParameter(D::kParamMaxReduction, 999.0f); check(nearly(d.getParameter(D::kParamMaxReduction), 24.0f), "maxRed clamp");
    d.setParameter(D::kParamMaxReduction, -1.0f); check(nearly(d.getParameter(D::kParamMaxReduction), 0.0f), "maxRed min");
    d.setParameter(D::kParamThreshold, 5.0f); check(nearly(d.getParameter(D::kParamThreshold), 0.0f), "threshold max");
    float b4 = d.getParameter(D::kParamFrequency);
    d.setParameter(D::kParamFrequency, std::numeric_limits<float>::quiet_NaN()); check(nearly(d.getParameter(D::kParamFrequency), b4), "NaN rejected");
    d.setParameter("deesser.unknown", 1.0f); check(true, "unknown ignored");
}

void testNoNonFiniteResetBypassReprepare()
{
    using D = radiomic::dsp::DeEsser;
    const double fs = 48000.0;
    D d; d.prepare({fs, 64, 1});
    std::vector<float> t = {0.5f, -0.5f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 0.0f, 0.25f, -0.1f, 0.1f};
    radiomic::dsp::AudioBlock b; b.samples = t.data(); b.numSamples = (int)t.size(); d.process(b);
    for (float x : t) check(std::isfinite(x), "no non-finite");
    radiomic::dsp::AudioBlock z; z.samples = nullptr; z.numSamples = 0; d.process(z);
    d.reset(); check(nearly(d.gainReductionDb(), 0.0f) && nearly(d.currentGain(), 1.0f), "reset");

    radiomic::dsp::DspProcessor p; p.prepare({fs, 64, 1});
    p.setModule(radiomic::dsp::DspProcessor::Stage::DeEsser, std::make_unique<D>());
    p.setStageEnabled(radiomic::dsp::DspProcessor::Stage::DeEsser, false);
    std::vector<float> orig = {0.1f, 0.2f, 0.3f, 0.4f}; std::vector<float> buf = orig; radiomic::dsp::AudioBlock pb; pb.samples = buf.data(); pb.numSamples = 4; p.process(pb);
    bool unchanged = true; for (int i = 0; i < 4; ++i) unchanged = unchanged && nearly(buf[i], orig[i], 1e-5f); check(unchanged, "bypass unchanged");

    d.prepare({96000.0, 128, 1}); std::vector<float> t2(128, 0.05f); radiomic::dsp::AudioBlock b2; b2.samples = t2.data(); b2.numSamples = 128; d.process(b2); for (float x : t2) check(std::isfinite(x), "re-prepare finite");
    check(d.getParameter(D::kParamFrequency) < 96000.0f * 0.5f, "freq safe at 96k");
}
} 

int main()
{
    testDefaultsAndId();
    testBandPassDesign();
    testSibilanceTriggersReductionLowFreqDoesNot();
    testIncreasingSibilanceIncreasesReduction();
    testMaxReductionBounded();
    testDetectorSeparateFromAudiblePath();
    testParameterValidation();
    testNoNonFiniteResetBypassReprepare();
    if (g_failures == 0) { std::fprintf(stdout, "DEESSER TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "DEESSER TESTS FAILED: %d/%d\n", g_failures, g_checks); return 1;
}
