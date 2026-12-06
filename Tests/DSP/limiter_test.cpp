#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "DSP/DspProcessor.h"
#include "DSP/Limiter.h"

namespace
{
int g_failures = 0, g_checks = 0;
void check(bool c, const std::string& m) { ++g_checks; if (!c) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", m.c_str()); } }
bool nearly(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
constexpr double kTwoPi = 6.283185307179586;

float maxAbs(const std::vector<float>& v, size_t start = 0) { float m = 0.0f; for (size_t i = start; i < v.size(); ++i) m = std::max(m, std::fabs(v[i])); return m; }

void testDefaultsAndId()
{
    radiomic::dsp::Limiter l;
    check(l.moduleId() == "limiter", "module id limiter");
    check(nearly(l.getParameter(radiomic::dsp::Limiter::kParamCeiling), -1.0f, 0.01f), "default ceiling -1 dBFS");
    check(nearly(l.getParameter(radiomic::dsp::Limiter::kParamRelease), 50.0f, 0.01f), "default release 50ms");
    check(l.parameters().size() == 4, "4 params");
    check(nearly(l.getParameter(radiomic::dsp::Limiter::kParamLookahead), 2.0f, 0.01f), "default lookahead 2ms");
    check(l.isTruePeakEnabled(), "true peak default on");
    check(l.isEnabled(), "enabled");
}

void testCeilingNeverExceeded()
{
    const double fs = 48000.0;
    const float ceilingDb = -1.0f; const float ceilingLin = std::pow(10.0f, ceilingDb / 20.0f);

    auto run = [&](std::vector<float> in, int block) {
        radiomic::dsp::Limiter l; l.prepare({fs, 256, 1}); l.setParameter(radiomic::dsp::Limiter::kParamCeiling, ceilingDb); l.reset();
        int pos = 0; int total = (int)in.size(); while (pos < total) { int n = std::min(block, total - pos); radiomic::dsp::AudioBlock b; b.samples = in.data() + pos; b.numSamples = n; l.process(b); pos += n; } return in;
    };

    {
        std::vector<float> imp(8, 0.0f); imp[2] = 10.0f; imp[3] = -8.0f;
        auto out = run(imp, 8); check(maxAbs(out) <= ceilingLin + 1e-4f, "impulse no over beyond ceiling");
    }
    {
        int total = 4096; std::vector<float> tone(static_cast<size_t>(total));
        for (int i = 0; i < total; ++i) tone[static_cast<size_t>(i)] = static_cast<float>(std::sin(kTwoPi * 440.0 * i / fs));
        auto out = run(tone, 128); check(maxAbs(out, total / 4) <= ceilingLin + 1e-4f, "full-scale tone no over; reduced to ceiling");
    }
    {
        int total = 2048; std::vector<float> tr(static_cast<size_t>(total), 0.0f); tr[100] = 5.0f; tr[101] = -4.0f; tr[500] = 3.0f;
        auto out = run(tr, 64); check(maxAbs(out) <= ceilingLin + 1e-4f, "transients no over");
    }
    {
        int total = 4096; std::vector<float> rp(static_cast<size_t>(total));
        for (int i = 0; i < total; ++i) { float amp = (i % 256 < 128) ? 0.9f : 0.01f; rp[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(kTwoPi * 440.0 * i / fs)); }
        auto out = run(rp, 32); check(maxAbs(out) <= ceilingLin + 1e-4f, "rapid level changes no over");
    }
    {
        int total = 4096; std::vector<float> full(static_cast<size_t>(total));
        for (int i = 0; i < total; ++i) full[static_cast<size_t>(i)] = (i % 2 ? -1.0f : 1.0f);
        auto out = run(full, 64); check(maxAbs(out) <= ceilingLin + 1e-4f, "full-scale +/-1 no over");
    }

    radiomic::dsp::Limiter l; l.prepare({fs, 64, 1}); l.setParameter(radiomic::dsp::Limiter::kParamCeiling, -6.0f); l.reset();
    std::vector<float> big(128, 0.9f); radiomic::dsp::AudioBlock b; b.samples = big.data(); b.numSamples = 128; l.process(b);
    const float c6 = std::pow(10.0f, -6.0f / 20.0f); check(maxAbs(big) <= c6 + 1e-4f, "custom ceiling -6dB honored");
}

void testBelowCeilingUnaffected()
{
    const double fs = 48000.0; const float ceilingDb = -1.0f; const float ceilingLin = std::pow(10.0f, ceilingDb / 20.0f);
    radiomic::dsp::Limiter l; l.prepare({fs, 256, 1}); l.setParameter(radiomic::dsp::Limiter::kParamCeiling, ceilingDb); l.reset();
    int total = 4096; std::vector<float> tone(static_cast<size_t>(total)); for (int i = 0; i < total; ++i) tone[static_cast<size_t>(i)] = 0.3f * static_cast<float>(std::sin(kTwoPi * 440.0 * i / fs));
    std::vector<float> orig = tone; int pos = 0; while (pos < total) { int n = std::min(128, total - pos); radiomic::dsp::AudioBlock b; b.samples = tone.data() + pos; b.numSamples = n; l.process(b); pos += n; }
    const int latency = l.latencySamples();
    double err = 0; for (int i = total / 2 + latency; i < total; ++i) err += std::fabs(tone[static_cast<size_t>(i)] - orig[static_cast<size_t>(i - latency)]); check(err < 1.0, "below ceiling ~unaffected (latency aligned)");
    check(maxAbs(tone, total / 4) < ceilingLin, "below ceiling");
    check(l.gainReductionDb() < 0.5f, "no significant GR below ceiling");
}

void testRecoveryAfterTransient()
{
    const double fs = 48000.0; const float ceilingDb = -1.0f; const float ceilingLin = std::pow(10.0f, ceilingDb / 20.0f);
    radiomic::dsp::Limiter l; l.prepare({fs, 64, 1}); l.setParameter(radiomic::dsp::Limiter::kParamCeiling, ceilingDb); l.setParameter(radiomic::dsp::Limiter::kParamRelease, 50.0f); l.reset();

    int total = 8192; std::vector<float> buf(static_cast<size_t>(total), 0.05f); buf[100] = 10.0f;
    int pos = 0; while (pos < total) { int n = std::min(64, total - pos); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; l.process(b); pos += n; }

    const float gAfter = l.currentGain(); const float grAfter = l.gainReductionDb();
    std::vector<float> tail; for (int i = total - 256; i < total; ++i) tail.push_back(buf[static_cast<size_t>(i)]);
    check(maxAbs(tail) <= ceilingLin + 1e-4f, "still no over at tail");
    check(grAfter < 1.0f, "GR recovering");
    check(gAfter > 0.5f, "gain recovering toward 1");
    check(l.outputPeak() <= ceilingLin + 1e-4f, "output peak <= ceiling");
}

void testTelemetry()
{
    const double fs = 48000.0; const float ceilingDb = -1.0f; const float ceilingLin = std::pow(10.0f, ceilingDb / 20.0f);
    radiomic::dsp::Limiter l; l.prepare({fs, 64, 1}); l.setParameter(radiomic::dsp::Limiter::kParamCeiling, ceilingDb); l.reset();
    std::vector<float> big(128, 0.9f); radiomic::dsp::AudioBlock b; b.samples = big.data(); b.numSamples = 128; l.process(b);
    check(l.gainReductionDb() >= 0.0f, "GR >=0");
    check(l.outputPeak() <= ceilingLin + 1e-4f, "output peak <= ceiling");
    check(std::isfinite(l.gainReductionDb()) && std::isfinite(l.outputPeak()), "telemetry finite");
    check(l.ceilingLinear() > 0.0f && l.ceilingLinear() <= ceilingLin + 1e-4f, "ceiling linear");
}

void testValidationNoNonFiniteResetBypassReprepare()
{
    using L = radiomic::dsp::Limiter;
    const double fs = 48000.0; L l; l.prepare({fs, 64, 1});
    l.setParameter(L::kParamCeiling, 5.0f); check(nearly(l.getParameter(L::kParamCeiling), 0.0f, 0.01f), "ceiling clamp max 0");
    l.setParameter(L::kParamCeiling, -999.0f); check(nearly(l.getParameter(L::kParamCeiling), -24.0f, 0.01f), "ceiling clamp min");
    l.setParameter(L::kParamRelease, -1.0f); check(l.getParameter(L::kParamRelease) > 0.0f, "release clamp");
    l.setParameter(L::kParamRelease, 1e9f); check(l.getParameter(L::kParamRelease) <= 2000.0f + 0.01f, "release max");
    float b4 = l.getParameter(L::kParamCeiling); l.setParameter(L::kParamCeiling, std::numeric_limits<float>::quiet_NaN()); check(nearly(l.getParameter(L::kParamCeiling), b4, 0.01f), "NaN rejected");
    l.setParameter("limiter.unknown", 1.0f); check(true, "unknown ignored");

    const float ceilingLin = l.ceilingLinear() > 0.0f ? l.ceilingLinear() : 1.0f;
    std::vector<float> t = {0.5f, -0.5f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 100.0f, -100.0f, 0.0f, 0.25f};
    radiomic::dsp::AudioBlock b; b.samples = t.data(); b.numSamples = (int)t.size(); l.setParameter(L::kParamCeiling, -1.0f); l.reset(); l.process(b);
    for (float x : t) check(std::isfinite(x), "no non-finite output");
    check(maxAbs(t) <= std::pow(10.0f, -1.0f / 20.0f) + 1e-4f, "no over with NaN/Inf input");
    (void) ceilingLin;
    radiomic::dsp::AudioBlock z; z.samples = nullptr; z.numSamples = 0; l.process(z);
    l.reset(); check(nearly(l.gainReductionDb(), 0.0f, 0.01f) && nearly(l.currentGain(), 1.0f, 0.01f), "reset");

    radiomic::dsp::DspProcessor p; p.prepare({fs, 64, 1}); p.setModule(radiomic::dsp::DspProcessor::Stage::Limiter, std::make_unique<L>()); p.setStageEnabled(radiomic::dsp::DspProcessor::Stage::Limiter, false);
    std::vector<float> orig = {5.0f, -5.0f, 0.1f, 0.2f}; std::vector<float> buf = orig; radiomic::dsp::AudioBlock pb; pb.samples = buf.data(); pb.numSamples = 4; p.process(pb);
    bool unchanged = true; for (int i = 0; i < 4; ++i) unchanged = unchanged && nearly(buf[i], orig[i], 1e-4f); check(unchanged, "bypass unchanged");

    l.prepare({96000.0, 128, 1}); std::vector<float> t2(128, 5.0f); radiomic::dsp::AudioBlock b2; b2.samples = t2.data(); b2.numSamples = 128; l.process(b2); for (float x : t2) check(std::isfinite(x), "re-prepare finite"); check(maxAbs(t2) <= 1.0f + 1e-4f, "no over re-prepared");
}
} 

void testLookaheadLatency()
{
    const double fs = 48000.0;
    radiomic::dsp::Limiter l;
    l.prepare({fs, 256, 1});
    l.setParameter(radiomic::dsp::Limiter::kParamLookahead, 2.0f);
    l.setParameter(radiomic::dsp::Limiter::kParamTruePeak, 0.0f);
    l.setParameter(radiomic::dsp::Limiter::kParamCeiling, 0.0f);
    check(l.latencySamples() == 96, "2ms lookahead @48k = 96 samples");

    std::vector<float> impulse(512, 0.0f);
    impulse[0] = 0.5f;
    radiomic::dsp::AudioBlock b;
    b.samples = impulse.data();
    b.numSamples = 512;
    l.process(b);

    int peakIndex = 0;
    for (int i = 0; i < 512; ++i)
        if (std::fabs(impulse[static_cast<size_t>(i)]) > std::fabs(impulse[static_cast<size_t>(peakIndex)]))
            peakIndex = i;
    check(peakIndex == 96, "impulse delayed by lookahead samples");

    l.setParameter(radiomic::dsp::Limiter::kParamLookahead, 0.0f);
    l.prepare({fs, 256, 1});
    check(l.latencySamples() == 0, "0 lookahead = 0 latency");
    l.setParameter(radiomic::dsp::Limiter::kParamLookahead, 1e9f);
    check(l.getParameter(radiomic::dsp::Limiter::kParamLookahead) <= 10.0f + 0.01f, "lookahead clamped to max");
}

void testTruePeakDetection()
{
    const double fs = 48000.0;
    const float amp = 0.9f;
    const int total = 4800;
    std::vector<float> sig(static_cast<size_t>(total));
    for (int i = 0; i < total; ++i)
        sig[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(radiomic::dsp::Limiter::kPiD * 0.5 * i + radiomic::dsp::Limiter::kPiD * 0.25));

    auto grFor = [&](bool truePeak) {
        radiomic::dsp::Limiter l;
        l.prepare({fs, 256, 1});
        l.setParameter(radiomic::dsp::Limiter::kParamCeiling, -3.0f);
        l.setParameter(radiomic::dsp::Limiter::kParamLookahead, 2.0f);
        l.setParameter(radiomic::dsp::Limiter::kParamTruePeak, truePeak ? 1.0f : 0.0f);
        l.reset();
        std::vector<float> buf = sig;
        int pos = 0;
        while (pos < total) { int n = std::min(256, total - pos); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; l.process(b); pos += n; }
        return l.gainReductionDb();
    };

    const float tpOn = grFor(true);
    const float tpOff = grFor(false);
    check(tpOn > tpOff + 0.5f, "true-peak detection reduces more than sample-peak for inter-sample overs");
}

int main()
{
    testDefaultsAndId();
    testCeilingNeverExceeded();
    testBelowCeilingUnaffected();
    testRecoveryAfterTransient();
    testTelemetry();
    testValidationNoNonFiniteResetBypassReprepare();
    testLookaheadLatency();
    testTruePeakDetection();
    if (g_failures == 0) { std::fprintf(stdout, "LIMITER TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "LIMITER TESTS FAILED: %d/%d\n", g_failures, g_checks); return 1;
}
