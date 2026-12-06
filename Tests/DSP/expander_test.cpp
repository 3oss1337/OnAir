#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "DSP/DownwardExpander.h"
#include "DSP/DspProcessor.h"

namespace
{
int g_failures = 0, g_checks = 0;
void check(bool c, const std::string& m) { ++g_checks; if (!c) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", m.c_str()); } }
bool nearly(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
constexpr double kTwoPi = 6.283185307179586;

float runSineMeasureGain(radiomic::dsp::DownwardExpander& e, double freq, double fs, float amp, int block = 256)
{
    const int total = static_cast<int>(fs * 0.4);
    std::vector<float> buf(static_cast<size_t>(total));
    for (int i = 0; i < total; ++i) buf[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(kTwoPi * freq * i / fs));
    int pos = 0;
    while (pos < total)
    {
        const int n = std::min(block, total - pos);
        radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; e.process(b); pos += n;
    }
    double in = 0.0, out = 0.0; size_t cnt = 0;
    for (size_t i = static_cast<size_t>(total / 2); i < buf.size(); ++i) { out += buf[i] * buf[i]; ++cnt; }
    in = cnt ? (amp * amp * 0.5) : 1.0;
    out = cnt ? out / cnt : 0.0;
    return static_cast<float>(std::sqrt(out / (in > 1e-12 ? in : 1e-12)));
}

void testDefaultsAndId()
{
    radiomic::dsp::DownwardExpander e;
    check(e.moduleId() == "expander", "module id expander");
    check(nearly(e.getParameter(radiomic::dsp::DownwardExpander::kParamThreshold), -45.0f), "default threshold -45 dBFS");
    check(nearly(e.getParameter(radiomic::dsp::DownwardExpander::kParamRatio), 2.0f), "default ratio 2:1");
    check(nearly(e.getParameter(radiomic::dsp::DownwardExpander::kParamRange), 12.0f), "default range 12 dB");
    check(e.getParameter(radiomic::dsp::DownwardExpander::kParamAttack) > 0.0f, "attack > 0");
    check(e.getParameter(radiomic::dsp::DownwardExpander::kParamRelease) > 0.0f, "release > 0");
    check(e.isEnabled(), "enabled default");
}

void testTransferCurve()
{
    using E = radiomic::dsp::DownwardExpander;
    check(nearly(E::computeReductionDb(-10.0f, -45.0f, 2.0f, 12.0f), 0.0f), "above threshold no reduction");
    check(nearly(E::computeReductionDb(-45.0f, -45.0f, 2.0f, 12.0f), 0.0f), "at threshold no reduction");
    check(nearly(E::computeReductionDb(-50.0f, -45.0f, 2.0f, 100.0f), 2.5f, 1e-2f), "2:1 half overage reduction");
    check(nearly(E::computeReductionDb(-55.0f, -45.0f, 2.0f, 100.0f), 5.0f, 1e-2f), "progressive reduction");
    check(nearly(E::computeReductionDb(-55.0f, -45.0f, 1.0f, 100.0f), 0.0f), "ratio 1 no expansion");
    check(nearly(E::computeReductionDb(-100.0f, -45.0f, 2.0f, 12.0f), 12.0f), "range caps attenuation");
    check(E::computeReductionDb(-100.0f, -45.0f, 2.0f, 12.0f) <= 12.0f + 1e-3f, "max attenuation bounded");
    check(nearly(E::dbToLinear(0.0f), 1.0f), "0dB->1");
    check(nearly(E::dbToLinear(-20.0f), 0.1f, 1e-3f), "-20dB->0.1");
    check(E::linearToDb(1.0f) == 0.0f, "1->0dB");
    check(E::linearToDb(0.0f) <= -100.0f, "0->silence");
    check(E::computeReductionDb(std::numeric_limits<float>::quiet_NaN(), -45, 2, 12) == 0.0f, "NaN safe");
}

void testAboveThresholdUnaffected()
{
    const double fs = 48000.0;
    radiomic::dsp::DownwardExpander e; e.prepare({fs, 256, 1});
    e.setParameter(radiomic::dsp::DownwardExpander::kParamThreshold, -45.0f);
    e.reset();
    const float amp = 0.5f;
    const float g = runSineMeasureGain(e, 440.0, fs, amp);
    check(g > 0.9f && g < 1.1f, "above threshold substantially unaffected");
    check(e.gainReductionDb() < 1.0f, "little gain reduction above threshold");
}

void testBelowThresholdAttenuatedNotGated()
{
    const double fs = 48000.0;
    radiomic::dsp::DownwardExpander e; e.prepare({fs, 256, 1});
    e.setParameter(radiomic::dsp::DownwardExpander::kParamThreshold, -20.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamRatio, 4.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamRange, 24.0f);
    e.reset();
    const float amp = 0.001f;
    const float g = runSineMeasureGain(e, 440.0, fs, amp);
    check(g < 0.95f, "below threshold attenuated");
    check(g > 0.0005f, "not hard-muted");
    check(e.gainReductionDb() > 0.0f, "gain reduction telemetry > 0");
    check(e.gainReductionDb() <= 24.0f + 1e-2f, "max attenuation bounded by range");
}

void testRangeCap()
{
    const double fs = 48000.0;
    radiomic::dsp::DownwardExpander e; e.prepare({fs, 256, 1});
    e.setParameter(radiomic::dsp::DownwardExpander::kParamThreshold, -10.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamRatio, 10.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamRange, 6.0f);
    e.reset();
    const float g = runSineMeasureGain(e, 440.0, fs, 0.0001f);
    check(g > 0.0001f, "quiet syllables not completely removed");
    check(e.gainReductionDb() <= 6.0f + 0.2f, "range caps attenuation");
}

void testParameterValidation()
{
    using E = radiomic::dsp::DownwardExpander;
    E e; e.prepare({48000.0, 256, 1});
    e.setParameter(E::kParamThreshold, 100.0f); check(nearly(e.getParameter(E::kParamThreshold), 0.0f), "threshold clamp max");
    e.setParameter(E::kParamThreshold, -999.0f); check(nearly(e.getParameter(E::kParamThreshold), -80.0f), "threshold clamp min");
    e.setParameter(E::kParamRatio, 0.1f); check(nearly(e.getParameter(E::kParamRatio), 1.0f), "ratio clamp min");
    e.setParameter(E::kParamRatio, 999.0f); check(nearly(e.getParameter(E::kParamRatio), 20.0f), "ratio clamp max");
    e.setParameter(E::kParamRange, -5.0f); check(nearly(e.getParameter(E::kParamRange), 0.0f), "range clamp min");
    e.setParameter(E::kParamRange, 999.0f); check(nearly(e.getParameter(E::kParamRange), 60.0f), "range clamp max");
    e.setParameter(E::kParamAttack, -1.0f); check(e.getParameter(E::kParamAttack) > 0.0f, "attack clamp");
    e.setParameter(E::kParamRelease, -1.0f); check(e.getParameter(E::kParamRelease) > 0.0f, "release clamp");
    float before = e.getParameter(E::kParamThreshold);
    e.setParameter(E::kParamThreshold, std::numeric_limits<float>::quiet_NaN()); check(nearly(e.getParameter(E::kParamThreshold), before), "NaN rejected");
    e.setParameter(E::kParamThreshold, std::numeric_limits<float>::infinity()); check(nearly(e.getParameter(E::kParamThreshold), before), "Inf rejected");
    e.setParameter("expander.unknown", 1.0f); check(true, "unknown ignored");
}

void testAttackReleaseStableNoChatter()
{
    const double fs = 48000.0;
    radiomic::dsp::DownwardExpander e; e.prepare({fs, 64, 1});
    e.setParameter(radiomic::dsp::DownwardExpander::kParamThreshold, -30.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamRatio, 3.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamAttack, 5.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamRelease, 50.0f);
    e.reset();

    const int total = 48000;
    std::vector<float> buf(static_cast<size_t>(total));
    const float amp = std::pow(10.0f, (-30.0f + 0.5f) / 20.0f);
    for (int i = 0; i < total; ++i) buf[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(kTwoPi * 440.0 * i / fs));
    int pos = 0; while (pos < total) { int n = std::min(64, total - pos); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; e.process(b); pos += n; }

    std::vector<float> gr;
    pos = 0; int prevSign = 0; int changes = 0;
    while (pos < total / 2)
    {
        int n = std::min(64, total / 2 - pos);
        std::vector<float> tmp(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) tmp[static_cast<size_t>(i)] = amp * static_cast<float>(std::sin(kTwoPi * 440.0 * (pos + i) / fs));
        radiomic::dsp::AudioBlock b; b.samples = tmp.data(); b.numSamples = n; e.process(b);
        gr.push_back(e.gainReductionDb());
        pos += n;
    }
    float maxJump = 0.0f; for (size_t i = 1; i < gr.size(); ++i) maxJump = std::max(maxJump, std::fabs(gr[i] - gr[i - 1]));
    (void) prevSign; (void) changes;
    check(maxJump < 1.0f, "stable no chatter under steady near-threshold");
    bool finite = true; for (float x : gr) finite = finite && std::isfinite(x); check(finite, "gain reduction finite");
}

void testSpeechLikeRetainsQuietSyllablesBetterThanGate()
{
    const double fs = 48000.0;
    const int seg = static_cast<int>(fs * 0.15);
    std::vector<float> speech;
    auto addTone = [&](float amp) { for (int i = 0; i < seg; ++i) speech.push_back(amp * static_cast<float>(std::sin(kTwoPi * 300.0 * speech.size() / fs))); };
    addTone(0.5f); addTone(0.02f); addTone(0.5f); addTone(0.02f);

    radiomic::dsp::DownwardExpander e; e.prepare({fs, 256, 1});
    e.setParameter(radiomic::dsp::DownwardExpander::kParamThreshold, -30.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamRatio, 2.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamRange, 12.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamAttack, 5.0f);
    e.setParameter(radiomic::dsp::DownwardExpander::kParamRelease, 80.0f);
    e.reset();
    std::vector<float> out = speech; int pos = 0; int total = (int)out.size();
    while (pos < total) { int n = std::min(256, total - pos); radiomic::dsp::AudioBlock b; b.samples = out.data() + pos; b.numSamples = n; e.process(b); pos += n; }

    auto rms = [&](const std::vector<float>& v, int a, int b) { double s = 0; int c = 0; for (int i = a; i < b; ++i) { s += v[i] * v[i]; ++c; } return c ? std::sqrt(s / c) : 0.0; };
    const int q = seg / 4;
    const double quietIn = rms(speech, seg + q, 2 * seg - q);
    const double quietOut = rms(out, seg + q, 2 * seg - q);
    const double quietGain = quietOut / (quietIn > 1e-9 ? quietIn : 1e-9);
    check(quietGain > 0.3, "quiet syllables retained (not hard gated)");
    check(quietGain < 1.05, "quiet syllables still attenuated (expander active)");
    const double loudOut = rms(out, 2 * seg + q, 3 * seg - q);
    check(loudOut > quietOut * 3.0, "loud syllables preserved relative to quiet");
}

void testNoNonFiniteResetBypassReprepare()
{
    using E = radiomic::dsp::DownwardExpander;
    const double fs = 48000.0;
    E e; e.prepare({fs, 64, 1});
    std::vector<float> t = {0.5f, -0.5f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 0.0f, -0.25f, 0.1f, 0.2f};
    radiomic::dsp::AudioBlock b; b.samples = t.data(); b.numSamples = (int)t.size(); e.process(b);
    for (float x : t) check(std::isfinite(x), "no non-finite output");

    radiomic::dsp::AudioBlock z; z.samples = nullptr; z.numSamples = 0; e.process(z);
    float d = 1.0f; radiomic::dsp::AudioBlock z2; z2.samples = &d; z2.numSamples = 0; e.process(z2); check(std::isfinite(d), "zero-length safe");

    e.reset(); check(nearly(e.gainReductionDb(), 0.0f) && nearly(e.currentGain(), 1.0f), "reset");

    radiomic::dsp::DspProcessor p; p.prepare({fs, 64, 1});
    p.setModule(radiomic::dsp::DspProcessor::Stage::Expander, std::make_unique<E>());
    p.setStageEnabled(radiomic::dsp::DspProcessor::Stage::Expander, false);
    std::vector<float> orig = {0.1f, 0.2f, 0.3f, 0.4f}; std::vector<float> buf = orig; radiomic::dsp::AudioBlock pb; pb.samples = buf.data(); pb.numSamples = 4; p.process(pb);
    bool unchanged = true; for (int i = 0; i < 4; ++i) unchanged = unchanged && nearly(buf[i], orig[i], 1e-5f); check(unchanged, "bypass unchanged");

    e.prepare({96000.0, 128, 1}); std::vector<float> t2(128, 0.05f); radiomic::dsp::AudioBlock b2; b2.samples = t2.data(); b2.numSamples = 128; e.process(b2); for (float x : t2) check(std::isfinite(x), "re-prepare finite");
}
} 

int main()
{
    testDefaultsAndId();
    testTransferCurve();
    testAboveThresholdUnaffected();
    testBelowThresholdAttenuatedNotGated();
    testRangeCap();
    testParameterValidation();
    testAttackReleaseStableNoChatter();
    testSpeechLikeRetainsQuietSyllablesBetterThanGate();
    testNoNonFiniteResetBypassReprepare();
    if (g_failures == 0) { std::fprintf(stdout, "EXPANDER TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "EXPANDER TESTS FAILED: %d/%d\n", g_failures, g_checks); return 1;
}
