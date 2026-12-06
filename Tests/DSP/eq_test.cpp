#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "DSP/DspProcessor.h"
#include "DSP/ParametricEQ.h"

namespace
{
int g_failures = 0, g_checks = 0;
void check(bool c, const std::string& m) { ++g_checks; if (!c) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", m.c_str()); } }
bool nearly(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
constexpr double kTwoPi = 6.283185307179586;

float steadyGain(radiomic::dsp::ParametricEQ& eq, double freq, double fs, int block = 256)
{
    const int total = static_cast<int>(fs * 0.4);
    std::vector<float> buf(static_cast<size_t>(total));
    for (int i = 0; i < total; ++i) buf[static_cast<size_t>(i)] = static_cast<float>(std::sin(kTwoPi * freq * i / fs));
    int pos = 0; while (pos < total) { int n = std::min(block, total - pos); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; eq.process(b); pos += n; }
    double out = 0.0; size_t cnt = 0; for (size_t i = static_cast<size_t>(total / 2); i < buf.size(); ++i) { out += buf[i] * buf[i]; ++cnt; } out = cnt ? out / cnt : 0.0;
    return static_cast<float>(std::sqrt(out / 0.5));
}

float neutralGain(radiomic::dsp::ParametricEQ& eq, double freq, double fs)
{
    return steadyGain(eq, freq, fs);
}

void testDefaultsAndId()
{
    radiomic::dsp::ParametricEQ eq;
    check(eq.moduleId() == "eq", "module id eq");
    check(radiomic::dsp::ParametricEQ::kNumBands == 4, "4 bands");
    eq.prepare({48000.0, 256, 1});
    check(radiomic::dsp::ParametricEQ::kBandTypes[0] == radiomic::dsp::ParametricEQ::BandType::LowShelf, "band0 low shelf");
    check(radiomic::dsp::ParametricEQ::kBandTypes[1] == radiomic::dsp::ParametricEQ::BandType::Bell, "band1 bell");
    check(radiomic::dsp::ParametricEQ::kBandTypes[2] == radiomic::dsp::ParametricEQ::BandType::Bell, "band2 bell");
    check(radiomic::dsp::ParametricEQ::kBandTypes[3] == radiomic::dsp::ParametricEQ::BandType::HighShelf, "band3 high shelf");
    check(eq.isBandEnabled(0) && eq.isBandEnabled(1) && eq.isBandEnabled(2) && eq.isBandEnabled(3), "all bands enabled");
    check(eq.parameters().size() == 16, "16 parameters");
}

void testNeutralFlat()
{
    const double fs = 48000.0;
    radiomic::dsp::ParametricEQ eq; eq.prepare({fs, 256, 1}); eq.reset();
    for (double f : {100.0, 440.0, 1000.0, 5000.0, 10000.0})
    {
        const float g = neutralGain(eq, f, fs);
        check(g > 0.95f && g < 1.05f, "neutral ~flat at " + std::to_string(f));
    }
}

void testBellBoostAndCut()
{
    const double fs = 48000.0;
    radiomic::dsp::ParametricEQ eq; eq.prepare({fs, 256, 1});
    eq.setBandEnabled(0, false); eq.setBandEnabled(3, false);
    eq.setParameter("eq.band2.frequency", 1000.0f); eq.setParameter("eq.band2.q", 1.0f); eq.setParameter("eq.band2.gain", 6.0f);
    eq.setParameter("eq.band3.enabled", 0.0f); eq.reset();
    const float g = steadyGain(eq, 1000.0, fs);
    check(g > 1.4f && g < 2.4f, "bell +6dB ~boost");
    const float gOff = steadyGain(eq, 100.0, fs);
    check(gOff > 0.9f && gOff < 1.1f, "off-band ~unaffected");

    radiomic::dsp::ParametricEQ eq2; eq2.prepare({fs, 256, 1});
    eq2.setBandEnabled(0, false); eq2.setBandEnabled(3, false); eq2.setBandEnabled(2, false);
    eq2.setParameter("eq.band2.frequency", 1000.0f); eq2.setParameter("eq.band2.q", 1.0f); eq2.setParameter("eq.band2.gain", -6.0f); eq2.reset();
    const float g2 = steadyGain(eq2, 1000.0, fs);
    check(g2 < 0.85f && g2 > 0.3f, "bell -6dB ~cut");
}

void testShelves()
{
    const double fs = 48000.0;
    radiomic::dsp::ParametricEQ eq; eq.prepare({fs, 256, 1});
    eq.setBandEnabled(1, false); eq.setBandEnabled(2, false); eq.setBandEnabled(3, false);
    eq.setParameter("eq.band1.frequency", 200.0f); eq.setParameter("eq.band1.gain", 6.0f); eq.setParameter("eq.band1.q", 0.7f); eq.reset();
    const float low = steadyGain(eq, 50.0, fs);
    const float high = steadyGain(eq, 5000.0, fs);
    check(low > high, "low shelf boosts lows");
    check(low > 1.2f, "low shelf +6dB low boost");

    radiomic::dsp::ParametricEQ eq2; eq2.prepare({fs, 256, 1});
    eq2.setBandEnabled(0, false); eq2.setBandEnabled(1, false); eq2.setBandEnabled(2, false);
    eq2.setParameter("eq.band4.frequency", 5000.0f); eq2.setParameter("eq.band4.gain", 6.0f); eq2.setParameter("eq.band4.q", 0.7f); eq2.reset();
    const float high2 = steadyGain(eq2, 10000.0, fs);
    const float low2 = steadyGain(eq2, 500.0, fs);
    check(high2 > low2, "high shelf boosts highs");
    check(high2 > 1.2f, "high shelf +6dB high boost");
}

void testPerBandEnable()
{
    const double fs = 48000.0;
    radiomic::dsp::ParametricEQ eq; eq.prepare({fs, 256, 1});
    eq.setBandEnabled(1, false); eq.setBandEnabled(2, false); eq.setBandEnabled(0, false); eq.setBandEnabled(3, false);
    eq.setParameter("eq.band2.frequency", 1000.0f); eq.setParameter("eq.band2.gain", 12.0f); eq.setParameter("eq.band2.q", 1.0f); eq.reset();
    check(steadyGain(eq, 1000.0, fs) < 1.1f, "disabled band has no effect");
    eq.setBandEnabled(1, true); eq.reset();
    check(steadyGain(eq, 1000.0, fs) > 1.5f, "enabled band effective");
}

void testValidationAndStability()
{
    using E = radiomic::dsp::ParametricEQ;
    const double fs = 48000.0;
    E eq; eq.prepare({fs, 256, 1});
    eq.setParameter("eq.band2.frequency", 1e9f); check(eq.getParameter("eq.band2.frequency") < fs * 0.5f, "freq safe below Nyquist");
    eq.setParameter("eq.band2.frequency", 1.0f); check(eq.getParameter("eq.band2.frequency") >= E::kMinFrequencyHz, "freq min");
    eq.setParameter("eq.band2.gain", 999.0f); check(nearly(eq.getParameter("eq.band2.gain"), 24.0f), "gain clamp max");
    eq.setParameter("eq.band2.gain", -999.0f); check(nearly(eq.getParameter("eq.band2.gain"), -24.0f), "gain clamp min");
    eq.setParameter("eq.band2.q", 999.0f); check(nearly(eq.getParameter("eq.band2.q"), 18.0f), "q clamp max");
    eq.setParameter("eq.band2.q", 0.0001f); check(nearly(eq.getParameter("eq.band2.q"), 0.1f), "q clamp min");
    float b4 = eq.getParameter("eq.band2.gain");
    eq.setParameter("eq.band2.gain", std::numeric_limits<float>::quiet_NaN()); check(nearly(eq.getParameter("eq.band2.gain"), b4), "NaN rejected");
    eq.setParameter("eq.unknown", 1.0f); check(true, "unknown ignored");

    eq.setParameter("eq.band1.gain", 24.0f); eq.setParameter("eq.band1.q", 18.0f); eq.setParameter("eq.band1.frequency", 20000.0f);
    eq.setParameter("eq.band4.gain", 24.0f); eq.setParameter("eq.band4.q", 18.0f); eq.setParameter("eq.band4.frequency", 20000.0f);
    eq.setParameter("eq.band2.gain", 24.0f); eq.setParameter("eq.band3.gain", -24.0f); eq.reset();
    const int total = 8192; std::vector<float> buf(static_cast<size_t>(total), 0.5f);
    int pos = 0; while (pos < total) { int n = std::min(128, total - pos); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; eq.process(b); pos += n; }
    for (float x : buf) check(std::isfinite(x), "extreme valid settings stable no non-finite");
}

void testNoClicksResetBypassReprepare()
{
    using E = radiomic::dsp::ParametricEQ;
    const double fs = 48000.0;
    E eq; eq.prepare({fs, 64, 1}); eq.reset();
    int total = 4096; std::vector<float> buf(static_cast<size_t>(total)); for (int i = 0; i < total; ++i) buf[static_cast<size_t>(i)] = std::sin(kTwoPi * 440.0 * i / fs);
    int pos = 0; int tog = 0; while (pos < total) { int n = std::min(64, total - pos); if ((tog++ % 3) == 0) eq.setParameter("eq.band2.gain", (tog % 2) ? 12.0f : -12.0f); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; eq.process(b); pos += n; }
    for (float x : buf) check(std::isfinite(x), "finite during rapid param changes");

    eq.reset(); std::vector<float> orig = {0.1f, 0.2f, 0.3f, 0.4f}; std::vector<float> t = orig; radiomic::dsp::AudioBlock b; b.samples = t.data(); b.numSamples = 4; eq.process(b); for (float x : t) check(std::isfinite(x), "finite after reset");

    radiomic::dsp::DspProcessor p; p.prepare({fs, 64, 1});
    p.setModule(radiomic::dsp::DspProcessor::Stage::EQ, std::make_unique<E>());
    p.setStageEnabled(radiomic::dsp::DspProcessor::Stage::EQ, false);
    std::vector<float> o = {0.1f, 0.2f, 0.3f, 0.4f}; std::vector<float> x = o; radiomic::dsp::AudioBlock pb; pb.samples = x.data(); pb.numSamples = 4; p.process(pb);
    bool unchanged = true; for (int i = 0; i < 4; ++i) unchanged = unchanged && nearly(x[i], o[i], 1e-5f); check(unchanged, "bypass unchanged");

    eq.prepare({96000.0, 128, 1}); std::vector<float> t2(128, 0.05f); radiomic::dsp::AudioBlock b2; b2.samples = t2.data(); b2.numSamples = 128; eq.process(b2); for (float v : t2) check(std::isfinite(v), "re-prepare finite");
    check(eq.getParameter("eq.band2.frequency") < 96000.0f * 0.5f, "freq safe at 96k");

    E z; z.prepare({48000.0, 64, 1}); radiomic::dsp::AudioBlock zz; zz.samples = nullptr; zz.numSamples = 0; z.process(zz); check(true, "zero-length safe");
}

void testRbjDesignFinite()
{
    using E = radiomic::dsp::ParametricEQ;
    auto checkC = [](E::BiquadCoeffs c) { return std::isfinite(c.b0) && std::isfinite(c.b1) && std::isfinite(c.b2) && std::isfinite(c.a1) && std::isfinite(c.a2); };
    check(checkC(E::designLowShelf(48000.0, 100.0, 6.0, 0.7071)), "lowshelf finite");
    check(checkC(E::designHighShelf(48000.0, 8000.0, 6.0, 0.7071)), "highshelf finite");
    check(checkC(E::designPeaking(48000.0, 1000.0, 6.0, 1.0)), "peaking finite");
    check(checkC(E::designPeaking(48000.0, 1e9, 1e9, 1e9)), "insane safe");
    auto n = E::designPeaking(48000.0, 1000.0, 0.0, 1.0); check(nearly(n.b0, 1.0f, 1e-4f) && nearly(n.a1, n.b1, 1e-4f) && nearly(n.a2, n.b2, 1e-4f), "0dB peaking ~identity");
}
} 

int main()
{
    testDefaultsAndId();
    testNeutralFlat();
    testBellBoostAndCut();
    testShelves();
    testPerBandEnable();
    testValidationAndStability();
    testNoClicksResetBypassReprepare();
    testRbjDesignFinite();
    if (g_failures == 0) { std::fprintf(stdout, "EQ TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "EQ TESTS FAILED: %d/%d\n", g_failures, g_checks); return 1;
}
