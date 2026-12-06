#include "AudioEngine.h"

#include <algorithm>
#include <cmath>

#include "InputConditioning.h"

namespace radiomic
{

namespace
{
[[nodiscard]] inline long long elapsedMicros(double startMs, double endMs) noexcept
{
    const double d = (endMs - startMs) * 1000.0;
    if (!std::isfinite(d) || d < 0.0)
        return 0;
    return static_cast<long long>(d);
}
}

PassThroughConfig AudioEngine::snapshotConfig() const noexcept
{
    PassThroughConfig cfg;
    cfg.monitoringEnabled = monitoringEnabled_.load(std::memory_order_relaxed);
    cfg.masterMute = masterMute_.load(std::memory_order_relaxed);
    cfg.globalBypass = globalBypass_.load(std::memory_order_relaxed);
    cfg.masterGain = masterGain_.load(std::memory_order_relaxed);
    cfg.outputCeiling = outputCeiling_.load(std::memory_order_relaxed);
    cfg.input.inputChannel = inputChannel_.load(std::memory_order_relaxed);
    cfg.input.mixAllInputsToMono = mixAllInputsToMono_.load(std::memory_order_relaxed);
    return cfg;
}

AudioDiagnostics AudioEngine::diagnostics() const noexcept
{
    AudioDiagnostics d;
    d.running = running_.load(std::memory_order_relaxed);
    d.deviceError = deviceError_.load(std::memory_order_relaxed);
    d.sampleRate = sampleRate_.load(std::memory_order_relaxed);
    d.blockSizeSamples = blockSizeSamples_.load(std::memory_order_relaxed);
    d.numInputChannels = numInputChannels_.load(std::memory_order_relaxed);
    d.numOutputChannels = numOutputChannels_.load(std::memory_order_relaxed);
    d.callbackCount = callbackCount_.load(std::memory_order_relaxed);
    d.xrunCount = xrunCount_.load(std::memory_order_relaxed);
    d.audioDeviceErrorCount = audioDeviceErrorCount_.load(std::memory_order_relaxed);
    d.lastNumSamples = lastNumSamples_.load(std::memory_order_relaxed);
    d.dspLatencySamples = dspLatencySamples_.load(std::memory_order_relaxed);
    d.lastCallbackDurationUs = static_cast<double>(lastCallbackDurationUsMicros_.load(std::memory_order_relaxed));
    d.maxCallbackDurationUs = static_cast<double>(maxCallbackDurationUsMicros_.load(std::memory_order_relaxed));
    return d;
}

void AudioEngine::reset() noexcept
{
    metering_.reset();
    callbackCount_.store(0, std::memory_order_relaxed);
    xrunCount_.store(0, std::memory_order_relaxed);
    audioDeviceErrorCount_.store(0, std::memory_order_relaxed);
    lastNumSamples_.store(0, std::memory_order_relaxed);
    lastCallbackDurationUsMicros_.store(0, std::memory_order_relaxed);
    maxCallbackDurationUsMicros_.store(0, std::memory_order_relaxed);
    deviceError_.store(false, std::memory_order_relaxed);
}

void AudioEngine::audioDeviceAboutToStart(juce::AudioIODevice* device) noexcept
{
    double rate = 0.0;
    int block = 0;
    int numIn = 0;
    int numOut = 0;

    if (device != nullptr)
    {
        rate = device->getCurrentSampleRate();
        block = device->getCurrentBufferSizeSamples();
        numIn = device->getActiveInputChannels().countNumberOfSetBits();
        numOut = device->getActiveOutputChannels().countNumberOfSetBits();
    }

    sampleRate_.store(rate, std::memory_order_relaxed);
    blockSizeSamples_.store(block, std::memory_order_relaxed);
    numInputChannels_.store(numIn, std::memory_order_relaxed);
    numOutputChannels_.store(numOut, std::memory_order_relaxed);

    metering_.reset();
    callbackCount_.store(0, std::memory_order_relaxed);
    lastNumSamples_.store(0, std::memory_order_relaxed);
    lastCallbackDurationUsMicros_.store(0, std::memory_order_relaxed);
    maxCallbackDurationUsMicros_.store(0, std::memory_order_relaxed);
    deviceError_.store(false, std::memory_order_relaxed);

    dsp::ProcessSpec dspSpec;
    dspSpec.sampleRate = rate > 0.0 ? rate : 48000.0;
    dspSpec.maxBlockSize = kMaxChunk;
    dspSpec.numChannels = 1;
    dsp_.prepare(dspSpec);
    dsp_.setGlobalBypass(globalBypass_.load(std::memory_order_relaxed));
    dspLatencySamples_.store(dsp_.latencySamples(), std::memory_order_relaxed);

    running_.store(true, std::memory_order_relaxed);
}

void AudioEngine::audioDeviceStopped() noexcept
{
    running_.store(false, std::memory_order_relaxed);
}

void AudioEngine::audioDeviceError(const juce::String&) noexcept
{
    deviceError_.store(true, std::memory_order_relaxed);
    audioDeviceErrorCount_.fetch_add(1, std::memory_order_relaxed);
}

void AudioEngine::audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                                   int numInputChannels,
                                                   float* const* outputChannelData,
                                                   int numOutputChannels,
                                                   int numSamples,
                                                   const juce::AudioIODeviceCallbackContext&) noexcept
{
    const double startMs = juce::Time::getMillisecondCounterHiRes();

    callbackCount_.fetch_add(1, std::memory_order_relaxed);

    const int n = numSamples > 0 ? numSamples : 0;
    const int inCh = numInputChannels > 0 ? numInputChannels : 0;
    const int outCh = numOutputChannels > 0 ? numOutputChannels : 0;
    lastNumSamples_.store(n, std::memory_order_relaxed);

    const PassThroughConfig cfg = snapshotConfig();
    const bool emit = cfg.monitoringEnabled && !cfg.masterMute;
    const float gain = clampFinite(cfg.masterGain, 0.0f, kMaxMasterGain);
    const float ceiling = clampFinite(cfg.outputCeiling, 0.0f, kMaxOutputCeiling);

    if (outputChannelData != nullptr && outCh > 0 && n > 0)
    {
        for (int ch = 0; ch < outCh; ++ch)
        {
            float* out = outputChannelData[ch];
            if (out != nullptr)
                std::fill(out, out + n, 0.0f);
        }
    }

    double inSumSq = 0.0;
    double outSumSq = 0.0;
    float inPeak = 0.0f;
    float outPeak = 0.0f;
    int count = 0;

    if (emit && !emitting_)
        dsp_.reset();
    emitting_ = emit;

    int offset = 0;
    while (offset < n)
    {
        const int m = std::min(kMaxChunk, n - offset);

        for (int i = 0; i < m; ++i)
        {
            const float inMono = extractMonoSample(inputChannelData, inCh, offset + i, cfg.input);
            if (emit)
                monoScratch_[static_cast<std::size_t>(i)] = inMono;
            inPeak = std::max(inPeak, std::fabs(inMono));
            inSumSq += static_cast<double>(inMono) * static_cast<double>(inMono);
        }

        if (emit)
        {
            dsp::AudioBlock block;
            block.samples = monoScratch_.data();
            block.numSamples = m;
            dsp_.process(block);
        }

        for (int i = 0; i < m; ++i)
        {
            float y = 0.0f;
            if (emit)
            {
                const float processed = monoScratch_[static_cast<std::size_t>(i)];
                y = clampFinite(processed * gain, -ceiling, ceiling);
            }

            outPeak = std::max(outPeak, std::fabs(y));
            outSumSq += static_cast<double>(y) * static_cast<double>(y);

            if (outputChannelData != nullptr && outCh > 0)
            {
                for (int ch = 0; ch < outCh; ++ch)
                {
                    float* out = outputChannelData[ch];
                    if (out != nullptr)
                        out[offset + i] = y;
                }
            }
        }

        count += m;
        offset += m;
    }

    if (count > 0)
    {
        const float invCount = 1.0f / static_cast<float>(count);
        metering_.input.publishPeak(inPeak);
        metering_.input.publishRms(static_cast<float>(std::sqrt(inSumSq * invCount)));
        metering_.output.publishPeak(outPeak);
        metering_.output.publishRms(static_cast<float>(std::sqrt(outSumSq * invCount)));
    }

    const double endMs = juce::Time::getMillisecondCounterHiRes();
    const long long durUs = elapsedMicros(startMs, endMs);
    lastCallbackDurationUsMicros_.store(durUs, std::memory_order_relaxed);

    long long prevMax = maxCallbackDurationUsMicros_.load(std::memory_order_relaxed);
    while (durUs > prevMax
           && !maxCallbackDurationUsMicros_.compare_exchange_weak(prevMax, durUs, std::memory_order_relaxed))
    {
    }
}

}
