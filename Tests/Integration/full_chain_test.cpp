#include <cmath>
#include <cstdio>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "DSP/Compressor.h"
#include "DSP/DeEsser.h"
#include "DSP/DownwardExpander.h"
#include "DSP/DspProcessor.h"
#include "DSP/HighPassFilter.h"
#include "DSP/Limiter.h"
#include "DSP/ParametricEQ.h"

namespace
{
int g_failures = 0, g_checks = 0;
void check(bool c, const std::string& m) { ++g_checks; if (!c) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", m.c_str()); } }
constexpr double kTwoPi = 6.283185307179586;

void populate(radiomic::dsp::DspProcessor& chain, double fs, int maxBlock)
{
    using namespace radiomic::dsp;
    chain.prepare({fs, maxBlock, 1});
    chain.setModule(DspProcessor::Stage::HPF, std::make_unique<HighPassFilter>());
    chain.setModule(DspProcessor::Stage::Expander, std::make_unique<DownwardExpander>());
    chain.setModule(DspProcessor::Stage::DeEsser, std::make_unique<DeEsser>());
    chain.setModule(DspProcessor::Stage::EQ, std::make_unique<ParametricEQ>());
    chain.setModule(DspProcessor::Stage::Compressor, std::make_unique<Compressor>());
    chain.setModule(DspProcessor::Stage::Limiter, std::make_unique<Limiter>());
    chain.reset();
}

void processBlocks(radiomic::dsp::DspProcessor& chain, std::vector<float>& buf, int block)
{
    int pos = 0; int total = (int)buf.size();
    while (pos < total) { int n = std::min(block, total - pos); radiomic::dsp::AudioBlock b; b.samples = buf.data() + pos; b.numSamples = n; chain.process(b); pos += n; }
}

bool allFinite(const std::vector<float>& v) { for (float x : v) if (!std::isfinite(x)) return false; return true; }
float maxAbs(const std::vector<float>& v) { float m = 0; for (float x : v) m = std::max(m, std::fabs(x)); return m; }

void testFullChainAllRatesBlocks()
{
    for (double fs : {44100.0, 48000.0, 88200.0, 96000.0})
    {
        for (int block : {1, 32, 64, 128, 256, 480, 512, 511})
        {
            radiomic::dsp::DspProcessor chain; populate(chain, fs, block);
            const int total = block * 8 + 37; std::vector<float> buf(static_cast<size_t>(total));
            for (int i = 0; i < total; ++i) buf[static_cast<size_t>(i)] = 0.3f * std::sin(kTwoPi * 440.0 * i / fs) + 0.1f * std::sin(kTwoPi * 7000.0 * i / fs);
            processBlocks(chain, buf, block);
            check(allFinite(buf), "full chain finite at rate/block");
            check(maxAbs(buf) <= 1.0f + 1e-4f, "limiter output bounded <=1 in chain");
        }
    }
}

void testFullChainSignals()
{
    const double fs = 48000.0; const int block = 64; const int total = 4096;
    auto run = [&](std::vector<float> in) { radiomic::dsp::DspProcessor c; populate(c, fs, block); processBlocks(c, in, block); return in; };
    {
        std::vector<float> silence(total, 0.0f); auto o = run(silence); check(allFinite(o) && maxAbs(o) < 1e-4f, "silence -> silence");
    }
    {
        std::vector<float> low(total); for (int i = 0; i < total; ++i) low[i] = 0.5f * std::sin(kTwoPi * 5.0 * i / fs); auto o = run(low); check(allFinite(o), "low-freq rumble finite");
    }
    {
        std::vector<float> noise(total); std::mt19937 rng(1); std::uniform_real_distribution<float> d(-0.5f, 0.5f); for (auto& x : noise) x = d(rng); auto o = run(noise); check(allFinite(o) && maxAbs(o) <= 1.0f + 1e-4f, "broadband noise finite + bounded");
    }
    {
        std::vector<float> sib(total); for (int i = 0; i < total; ++i) sib[i] = 0.4f * std::sin(kTwoPi * 7000.0 * i / fs); auto o = run(sib); check(allFinite(o), "sibilance-band finite");
    }
    {
        std::vector<float> speech(total); for (int i = 0; i < total; ++i) { float amp = (i % 512 < 256) ? 0.4f : 0.02f; speech[i] = amp * std::sin(kTwoPi * 300.0 * i / fs); } auto o = run(speech); check(allFinite(o) && maxAbs(o) <= 1.0f + 1e-4f, "speech-like finite + bounded");
    }
    {
        std::vector<float> tr(total, 0.0f); tr[100] = 1.0f; tr[1000] = -0.8f; tr[2000] = 0.9f; auto o = run(tr); check(allFinite(o) && maxAbs(o) <= 1.0f + 1e-4f, "transients finite + bounded");
    }
    {
        std::vector<float> full(total); for (int i = 0; i < total; ++i) full[i] = (i % 2) ? -1.0f : 1.0f; auto o = run(full); check(allFinite(o) && maxAbs(o) <= 1.0f + 1e-4f, "full-scale finite + limited");
    }
}

void testBypassPreservesSignal()
{
    const double fs = 48000.0; const int total = 1024;
    std::vector<float> orig(static_cast<size_t>(total)); for (int i = 0; i < total; ++i) orig[static_cast<size_t>(i)] = 0.3f * std::sin(kTwoPi * 440.0 * i / fs) + 0.05f * std::sin(kTwoPi * 5000.0 * i / fs);
    radiomic::dsp::DspProcessor chain; populate(chain, fs, 128);
    for (int s = 0; s < radiomic::dsp::DspProcessor::kNumStages; ++s) chain.setStageEnabled(static_cast<radiomic::dsp::DspProcessor::Stage>(s), false);
    std::vector<float> buf = orig; processBlocks(chain, buf, 128);
    double err = 0; for (int i = 0; i < total; ++i) err += std::fabs(buf[static_cast<size_t>(i)] - orig[static_cast<size_t>(i)]);
    check(err < 1e-3 * total, "all modules bypassed preserves signal within tolerance");
    std::vector<float> g = orig; radiomic::dsp::DspProcessor c2; populate(c2, fs, 128); c2.setGlobalBypass(true); processBlocks(c2, g, 128);
    double err2 = 0; for (int i = 0; i < total; ++i) err2 += std::fabs(g[static_cast<size_t>(i)] - orig[static_cast<size_t>(i)]); check(err2 < 1e-3 * total, "global bypass preserves signal");
}

void testRandomizedValidParamsNoNaN()
{
    const double fs = 48000.0; const int block = 64; const int total = 2048;
    std::mt19937 rng(12345);
    radiomic::dsp::DspProcessor chain; populate(chain, fs, block);
    using D = radiomic::dsp::DspProcessor;
    std::vector<float> buf(static_cast<size_t>(total)); std::uniform_real_distribution<float> sig(-1.0f, 1.0f); for (auto& x : buf) x = sig(rng);

    auto rnd = [&](float lo, float hi) { std::uniform_real_distribution<float> d(lo, hi); return d(rng); };

    for (int iter = 0; iter < 200; ++iter)
    {
        chain.setParameter(D::Stage::HPF, "hpf.cutoff", rnd(1.0f, 20000.0f)); chain.setParameter(D::Stage::HPF, "hpf.slope", rnd(12.0f, 24.0f));
        chain.setParameter(D::Stage::Expander, "expander.threshold", rnd(-80.0f, 0.0f)); chain.setParameter(D::Stage::Expander, "expander.ratio", rnd(1.0f, 20.0f));
        chain.setParameter(D::Stage::Expander, "expander.attack", rnd(0.1f, 200.0f)); chain.setParameter(D::Stage::Expander, "expander.release", rnd(1.0f, 2000.0f)); chain.setParameter(D::Stage::Expander, "expander.range", rnd(0.0f, 60.0f));
        chain.setParameter(D::Stage::DeEsser, "deesser.frequency", rnd(500.0f, 20000.0f)); chain.setParameter(D::Stage::DeEsser, "deesser.bandwidth", rnd(50.0f, 12000.0f));
        chain.setParameter(D::Stage::DeEsser, "deesser.threshold", rnd(-60.0f, 0.0f)); chain.setParameter(D::Stage::DeEsser, "deesser.maxReduction", rnd(0.0f, 24.0f));
        chain.setParameter(D::Stage::EQ, "eq.band1.gain", rnd(-24.0f, 24.0f)); chain.setParameter(D::Stage::EQ, "eq.band2.gain", rnd(-24.0f, 24.0f)); chain.setParameter(D::Stage::EQ, "eq.band2.frequency", rnd(20.0f, 20000.0f)); chain.setParameter(D::Stage::EQ, "eq.band2.q", rnd(0.1f, 18.0f));
        chain.setParameter(D::Stage::Compressor, "compressor.threshold", rnd(-60.0f, 0.0f)); chain.setParameter(D::Stage::Compressor, "compressor.ratio", rnd(1.0f, 20.0f)); chain.setParameter(D::Stage::Compressor, "compressor.attack", rnd(0.1f, 200.0f)); chain.setParameter(D::Stage::Compressor, "compressor.release", rnd(1.0f, 2000.0f)); chain.setParameter(D::Stage::Compressor, "compressor.knee", rnd(0.0f, 24.0f)); chain.setParameter(D::Stage::Compressor, "compressor.makeup", rnd(-24.0f, 24.0f));
        chain.setParameter(D::Stage::Limiter, "limiter.ceiling", rnd(-24.0f, 0.0f)); chain.setParameter(D::Stage::Limiter, "limiter.release", rnd(1.0f, 2000.0f));

        std::vector<float> chunk = buf; int pos = 0; while (pos < total) { int n = std::min(block, total - pos); radiomic::dsp::AudioBlock b; b.samples = chunk.data() + pos; b.numSamples = n; chain.process(b); pos += n; }
        check(allFinite(chunk), "no NaN/Inf across randomized valid params");
    }
}

void testVariableBlocksAndReprepare()
{
    const double fs = 48000.0; radiomic::dsp::DspProcessor chain; populate(chain, fs, 512);
    std::vector<int> blocks = {1, 7, 32, 63, 64, 65, 127, 128, 255, 256, 511, 512};
    for (int block : blocks)
    {
        std::vector<float> buf(static_cast<size_t>(block * 3 + 1), 0.2f); processBlocks(chain, buf, block); check(allFinite(buf), "variable block safe");
    }
    chain.prepare({96000.0, 64, 1}); std::vector<float> buf(256, 0.2f); processBlocks(chain, buf, 64); check(allFinite(buf), "re-prepare rate safe");
    chain.prepare({44100.0, 32, 1}); std::vector<float> b2(128, 0.2f); processBlocks(chain, b2, 32); check(allFinite(b2), "re-prepare block safe");
    chain.reset(); check(true, "reset safe");
}

void testLongSoak()
{
    const double fs = 48000.0; const int block = 64; radiomic::dsp::DspProcessor chain; populate(chain, fs, block);
    std::mt19937 rng(7); std::uniform_real_distribution<float> d(-0.8f, 0.8f);
    const int blocks = 20000; bool ok = true;
    for (int it = 0; it < blocks && ok; ++it)
    {
        std::vector<float> buf(static_cast<size_t>(block)); for (auto& x : buf) x = d(rng);
        radiomic::dsp::AudioBlock b; b.samples = buf.data(); b.numSamples = block; chain.process(b);
        if (!allFinite(buf)) ok = false;
    }
    check(ok, "long-duration soak no NaN/Inf");
}
} 

int main()
{
    testFullChainAllRatesBlocks();
    testFullChainSignals();
    testBypassPreservesSignal();
    testRandomizedValidParamsNoNaN();
    testVariableBlocksAndReprepare();
    testLongSoak();
    if (g_failures == 0) { std::fprintf(stdout, "FULL CHAIN TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "FULL CHAIN TESTS FAILED: %d/%d\n", g_failures, g_checks); return 1;
}
