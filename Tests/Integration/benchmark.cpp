#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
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

struct BenchResult { int block; long long callbacks; double avgUs; double maxUs; double totalUs; double realtimeHeadroom; };

BenchResult benchBlock(int block, double fs, int seconds)
{
    radiomic::dsp::DspProcessor chain; populate(chain, fs, block);
    std::vector<float> buf(static_cast<size_t>(block));
    const long long callbacks = (long long)(fs * seconds) / block;
    double maxUs = 0.0; double totalUs = 0.0;

    for (long long it = 0; it < callbacks; ++it)
    {
        for (int i = 0; i < block; ++i) buf[static_cast<size_t>(i)] = 0.3f * std::sin(kTwoPi * 440.0 * (it * block + i) / fs);
        auto t0 = std::chrono::steady_clock::now();
        radiomic::dsp::AudioBlock b; b.samples = buf.data(); b.numSamples = block; chain.process(b);
        auto t1 = std::chrono::steady_clock::now();
        double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
        totalUs += us; if (us > maxUs) maxUs = us;
    }
    const double avg = callbacks ? totalUs / (double)callbacks : 0.0;
    const double deadlineUs = block / fs * 1e6;
    return {block, callbacks, avg, maxUs, totalUs, deadlineUs > 0.0 ? deadlineUs / (avg > 1e-9 ? avg : 1e-9) : 0.0};
}
}

int main()
{
    const double fs = 48000.0; const int seconds = 3;
    std::fprintf(stdout, "RadioMic full six-stage chain benchmark (offline render; NOT audio-hardware verification)\n");
    std::fprintf(stdout, "sampleRate=%.1f  seconds=%d  build=Release  platform=Windows/MSVC\n", fs, seconds);
    std::fprintf(stdout, "test machine note: record OS/backend/driver/interface/duration in docs; no universal CPU%% claim\n");
    for (int block : {32, 64, 128, 256})
    {
        BenchResult r = benchBlock(block, fs, seconds);
        const double deadlineUs = block / fs * 1e6;
        std::fprintf(stdout, "block=%4d  callbacks=%8lld  avg=%9.3f us  worst=%9.3f us  deadline=%8.3f us  avgHeadroom=%8.1fx  worstVsDeadline=%8.1fx\n",
                     r.block, r.callbacks, r.avgUs, r.maxUs, deadlineUs, r.realtimeHeadroom, r.maxUs > 1e-9 ? deadlineUs / r.maxUs : 0.0);
    }
    return 0;
}
