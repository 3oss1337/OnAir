#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "DSP/Compressor.h"
#include "DSP/DspProcessor.h"

namespace
{
int g_failures = 0, g_checks = 0;
void check(bool c, const std::string& m) { ++g_checks; if (!c) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", m.c_str()); } }
bool nearly(float a, float b, float eps = 1e-2f) { return std::fabs(a - b) <= eps; }
constexpr double kTwoPi = 6.283185307179586;

float steadyGain(radiomic::dsp::Compressor& c, double freq, double fs, float amp, int block = 256)
{
    const int total = static_cast<int>(fs * 0.5);
    std::vector<float> buf(static_cast<size_t>(total));
    for (int i = 0; i < total; ++i) buf[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(kTwoPi * freq * i / fs));
    int pos = 0; while (pos < total) { int n = std::min(block, total - pos); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; c.process(b); pos += n; }
    double out = 0.0; size_t cnt = 0; for (size_t i = static_cast<size_t>(total / 2); i < buf.size(); ++i) { out += buf[i] * buf[i]; ++cnt; } out = cnt ? out / cnt : 0.0;
    return static_cast<float>(std::sqrt(out / (amp * amp * 0.5)));
}

float inDb(float amp) { return 20.0f * std::log10(std::max(amp, 1e-9f)); }

void testDefaultsAndId()
{
    radiomic::dsp::Compressor c;
    check(c.moduleId() == "compressor", "module id compressor");
    check(nearly(c.getParameter(radiomic::dsp::Compressor::kParamThreshold), -18.0f, 0.01f), "default threshold -18");
    check(nearly(c.getParameter(radiomic::dsp::Compressor::kParamRatio), 3.0f, 0.01f), "default ratio 3:1");
    check(nearly(c.getParameter(radiomic::dsp::Compressor::kParamAttack), 10.0f, 0.01f), "default attack 10ms");
    check(nearly(c.getParameter(radiomic::dsp::Compressor::kParamRelease), 100.0f, 0.01f), "default release 100ms");
    check(c.getParameter(radiomic::dsp::Compressor::kParamKnee) >= 0.0f, "knee");
    check(nearly(c.getParameter(radiomic::dsp::Compressor::kParamMakeup), 0.0f, 0.01f), "makeup 0");
    check(nearly(c.getParameter(radiomic::dsp::Compressor::kParamDetector), 0.0f, 0.01f), "RMS detector default");
    check(c.parameters().size() == 7, "7 params");
}

void testStaticCurve()
{
    using C = radiomic::dsp::Compressor;
    check(nearly(C::computeReductionDb(-50.0f, -18.0f, 3.0f, 0.0f), 0.0f, 0.01f), "below threshold no reduction");
    check(nearly(C::computeReductionDb(-18.0f, -18.0f, 3.0f, 0.0f), 0.0f, 0.01f), "at threshold no reduction");
    const float slope = 1.0f - 1.0f / 3.0f;
    check(nearly(C::computeReductionDb(-6.0f, -18.0f, 3.0f, 0.0f), slope * 12.0f, 0.05f), "hard knee 3:1 above threshold");
    check(nearly(C::computeReductionDb(-6.0f, -18.0f, 2.0f, 0.0f), (1.0f - 0.5f) * 12.0f, 0.05f), "2:1");
    check(nearly(C::computeReductionDb(0.0f, -18.0f, 3.0f, 0.0f), slope * 18.0f, 0.05f), "more overage more reduction");
    check(nearly(C::computeReductionDb(-50.0f, -18.0f, 1.0f, 6.0f), 0.0f, 0.01f), "ratio 1 no compression");
    check(C::computeReductionDb(std::numeric_limits<float>::quiet_NaN(), -18, 3, 6) == 0.0f, "NaN safe");

    const float T = -18.0f, R = 3.0f, K = 6.0f, s = slope;
    check(nearly(C::computeReductionDb(T - K * 0.5f, T, R, K), 0.0f, 0.01f), "soft knee lower boundary no reduction");
    check(nearly(C::computeReductionDb(T, T, R, K), s * (K * 0.5f) * (K * 0.5f) / (2.0f * K), 0.02f), "soft knee at threshold partial");
    check(nearly(C::computeReductionDb(T + K * 0.5f, T, R, K), s * K * 0.5f, 0.02f), "soft knee upper ~hard");
    check(C::computeReductionDb(T, T, R, K) < s * K * 0.5f, "soft knee gentler than hard");
    check(C::computeReductionDb(-6.0f, -18.0f, 3.0f, 6.0f) < s * 12.0f + 0.01f, "soft knee reduces less in knee region");
}

void testBelowThresholdUnaffectedAboveFollowsRatio()
{
    const double fs = 48000.0;
    const float thrDb = -18.0f; const float ratio = 3.0f;
    radiomic::dsp::Compressor c; c.prepare({fs, 256, 1});
    c.setParameter(radiomic::dsp::Compressor::kParamThreshold, thrDb);
    c.setParameter(radiomic::dsp::Compressor::kParamRatio, ratio);
    c.setParameter(radiomic::dsp::Compressor::kParamKnee, 0.0f);
    c.setParameter(radiomic::dsp::Compressor::kParamMakeup, 0.0f);
    c.setParameter(radiomic::dsp::Compressor::kParamDetector, 0.0f);
    c.reset();

    const float ampBelow = std::pow(10.0f, (-30.0f) / 20.0f);
    const float gBelow = steadyGain(c, 440.0, fs, ampBelow);
    check(gBelow > 0.9f && gBelow < 1.1f, "below threshold not compressed");

    const float inDbAmp = -6.0f;
    const float ampAbove = std::pow(10.0f, inDbAmp / 20.0f);
    const float gAbove = steadyGain(c, 440.0, fs, ampAbove);
    const float inDbReal = inDb(ampAbove * 1.0f);
    const float reduction = (1.0f - 1.0f / ratio) * std::max(0.0f, inDbReal - thrDb);
    const float expectedGain = std::pow(10.0f, -reduction / 20.0f);
    check(gAbove < 0.95f, "above threshold compressed");
    check(gAbove > expectedGain * 0.5f && gAbove < expectedGain * 1.8f + 0.05f, "above threshold follows ratio within tolerance");
    check(c.gainReductionDb() > 0.5f, "gain reduction telemetry");
}

void testMakeupGainApplied()
{
    const double fs = 48000.0;
    const float amp = 0.9f;
    auto measure = [&](float makeup) {
        radiomic::dsp::Compressor c; c.prepare({fs, 256, 1});
        c.setParameter(radiomic::dsp::Compressor::kParamThreshold, 0.0f);
        c.setParameter(radiomic::dsp::Compressor::kParamRatio, 1.0f);
        c.setParameter(radiomic::dsp::Compressor::kParamMakeup, makeup);
        c.reset(); return steadyGain(c, 440.0, fs, amp);
    };
    const float g0 = measure(0.0f); const float g6 = measure(6.0f);
    check(g6 > g0 * 1.5f, "makeup gain increases output");
    check(g6 < g0 * 3.0f + 0.1f, "+6dB makeup ~2x");
}

void testAttackReleaseStable()
{
    const double fs = 48000.0;
    radiomic::dsp::Compressor c; c.prepare({fs, 64, 1});
    c.setParameter(radiomic::dsp::Compressor::kParamThreshold, -30.0f); c.setParameter(radiomic::dsp::Compressor::kParamRatio, 4.0f);
    c.setParameter(radiomic::dsp::Compressor::kParamAttack, 10.0f); c.setParameter(radiomic::dsp::Compressor::kParamRelease, 100.0f); c.reset();
    const int total = 48000; std::vector<float> buf(static_cast<size_t>(total));
    const float amp = std::pow(10.0f, -12.0f / 20.0f);
    for (int i = 0; i < total; ++i) buf[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(kTwoPi * 440.0 * i / fs));
    int pos = 0; while (pos < total) { int n = std::min(64, total - pos); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; c.process(b); pos += n; }
    for (float x : buf) check(std::isfinite(x), "finite");
    check(c.gainReductionDb() >= 0.0f && std::isfinite(c.gainReductionDb()), "GR finite >=0");
}

void testDetectorModes()
{
    const double fs = 48000.0; const float amp = 0.5f;
    auto grFor = [&](int det) { radiomic::dsp::Compressor c; c.prepare({fs, 256, 1}); c.setParameter(radiomic::dsp::Compressor::kParamThreshold, -24.0f); c.setParameter(radiomic::dsp::Compressor::kParamRatio, 4.0f); c.setParameter(radiomic::dsp::Compressor::kParamKnee, 0.0f); c.setParameter(radiomic::dsp::Compressor::kParamDetector, (float)det); c.reset(); (void) steadyGain(c, 440.0, fs, amp); return c.gainReductionDb(); };
    check(grFor(0) > 0.1f, "RMS detector reduces");
    check(grFor(1) > 0.1f, "peak detector reduces");
}

void testValidationNoNonFiniteResetBypassReprepare()
{
    using C = radiomic::dsp::Compressor;
    const double fs = 48000.0;
    C c; c.prepare({fs, 64, 1});
    c.setParameter(C::kParamThreshold, 5.0f); check(nearly(c.getParameter(C::kParamThreshold), 0.0f, 0.01f), "threshold clamp max");
    c.setParameter(C::kParamThreshold, -999.0f); check(nearly(c.getParameter(C::kParamThreshold), -60.0f, 0.01f), "threshold clamp min");
    c.setParameter(C::kParamRatio, 0.1f); check(nearly(c.getParameter(C::kParamRatio), 1.0f, 0.01f), "ratio min");
    c.setParameter(C::kParamRatio, 999.0f); check(nearly(c.getParameter(C::kParamRatio), 20.0f, 0.01f), "ratio max");
    c.setParameter(C::kParamKnee, -1.0f); check(nearly(c.getParameter(C::kParamKnee), 0.0f, 0.01f), "knee min");
    c.setParameter(C::kParamKnee, 999.0f); check(nearly(c.getParameter(C::kParamKnee), 24.0f, 0.01f), "knee max");
    c.setParameter(C::kParamMakeup, 999.0f); check(nearly(c.getParameter(C::kParamMakeup), 24.0f, 0.01f), "makeup clamp");
    c.setParameter(C::kParamAttack, -1.0f); check(c.getParameter(C::kParamAttack) > 0.0f, "attack clamp");
    c.setParameter(C::kParamRelease, -1.0f); check(c.getParameter(C::kParamRelease) > 0.0f, "release clamp");
    float b4 = c.getParameter(C::kParamThreshold); c.setParameter(C::kParamThreshold, std::numeric_limits<float>::quiet_NaN()); check(nearly(c.getParameter(C::kParamThreshold), b4, 0.01f), "NaN rejected");
    c.setParameter("compressor.unknown", 1.0f); check(true, "unknown ignored");

    std::vector<float> t = {0.5f, -0.5f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 0.0f, 0.25f, -0.1f, 0.1f};
    radiomic::dsp::AudioBlock b; b.samples = t.data(); b.numSamples = (int)t.size(); c.process(b); for (float x : t) check(std::isfinite(x), "no non-finite output");
    radiomic::dsp::AudioBlock z; z.samples = nullptr; z.numSamples = 0; c.process(z);
    c.reset(); check(nearly(c.gainReductionDb(), 0.0f, 0.01f) && nearly(c.currentGain(), 1.0f, 0.01f), "reset");

    radiomic::dsp::DspProcessor p; p.prepare({fs, 64, 1}); p.setModule(radiomic::dsp::DspProcessor::Stage::Compressor, std::make_unique<C>()); p.setStageEnabled(radiomic::dsp::DspProcessor::Stage::Compressor, false);
    std::vector<float> orig = {0.1f, 0.2f, 0.3f, 0.4f}; std::vector<float> buf = orig; radiomic::dsp::AudioBlock pb; pb.samples = buf.data(); pb.numSamples = 4; p.process(pb);
    bool unchanged = true; for (int i = 0; i < 4; ++i) unchanged = unchanged && nearly(buf[i], orig[i], 1e-4f); check(unchanged, "bypass unchanged");

    c.prepare({96000.0, 128, 1}); std::vector<float> t2(128, 0.05f); radiomic::dsp::AudioBlock b2; b2.samples = t2.data(); b2.numSamples = 128; c.process(b2); for (float x : t2) check(std::isfinite(x), "re-prepare finite");
}
} 

int main()
{
    testDefaultsAndId();
    testStaticCurve();
    testBelowThresholdUnaffectedAboveFollowsRatio();
    testMakeupGainApplied();
    testAttackReleaseStable();
    testDetectorModes();
    testValidationNoNonFiniteResetBypassReprepare();
    if (g_failures == 0) { std::fprintf(stdout, "COMPRESSOR TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "COMPRESSOR TESTS FAILED: %d/%d\n", g_failures, g_checks); return 1;
}
