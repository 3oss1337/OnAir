#include "AudioEngine.h"

#include <algorithm>
#include <cmath>

namespace radiomic
{

namespace
{
// Read elapsed microseconds between two hi-res ms timestamps. Real-time safe:
// no allocation, no blocking. `juce::Time::getMillisecondCounterHiRes` reads
// the system clock only.
[[nodiscard]] inline long long elapsedMicros(double startMs, double endMs) noexcept
{
    const double d = (endMs - startMs) * 1000.0;
    if (!std::isfinite(d) || d < 0.0)
        return 0;
    return static_cast<long long>(d);
}
} // namespace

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
    // Not on the audio thread. Prepare state; NO allocation needed for
    // Phase 1 (no scratch buffers). No DSP prepare yet (Phase 2+).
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
    running_.store(true, std::memory_order_relaxed);
}

void AudioEngine::audioDeviceStopped() noexcept
{
    running_.store(false, std::memory_order_relaxed);
    // Safe state; no deallocation of anything owned by us in callback.
}

void AudioEngine::audioDeviceError(const juce::String&) noexcept
{
    // Can be called from any thread. Lock-free flag + counter; no logging to
    // disk/stdout, no blocking, no allocation.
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
    // ---- REAL-TIME CRITICAL PATH -----------------------------------------
    // No allocation, no locks, no blocking, no I/O, no UI, no exceptions.
    const double startMs = juce::Time::getMillisecondCounterHiRes();

    callbackCount_.fetch_add(1, std::memory_order_relaxed);

    // Handle zero-length + variable-length blocks safely. numSamples < 0
    // should never occur; guard anyway. Negative -> treat as 0.
    const int n = numSamples > 0 ? numSamples : 0;

    lastNumSamples_.store(n, std::memory_order_relaxed);

    // Safe bypass/failure path: renderMonoPassThrough never throws, always
    // clears outputs, guards non-finite, and emits silence when not monitoring.
    const PassThroughConfig cfg = snapshotConfig();

    const BlockMeterResult m = renderMonoPassThrough(inputChannelData,
                                                     numInputChannels > 0 ? numInputChannels : 0,
                                                     outputChannelData,
                                                     numOutputChannels > 0 ? numOutputChannels : 0,
                                                     n,
                                                     cfg);

    // Lock-free metering publication.
    if (m.count > 0)
    {
        const float invCount = 1.0f / static_cast<float>(m.count);
        const float inRms = static_cast<float>(std::sqrt(m.inSumSq * invCount));
        const float outRms = static_cast<float>(std::sqrt(m.outSumSq * invCount));
        metering_.input.publishPeak(m.inPeak);
        metering_.input.publishRms(inRms);
        metering_.output.publishPeak(m.outPeak);
        metering_.output.publishRms(outRms);
    }
    // For zero-length blocks, leave previous meter snapshot unchanged
    // (avoids flicker); outputs already cleared for n==0 by renderer.

    const double endMs = juce::Time::getMillisecondCounterHiRes();
    const long long durUs = elapsedMicros(startMs, endMs);
    lastCallbackDurationUsMicros_.store(durUs, std::memory_order_relaxed);

    // Track worst-case (CAS loop on atomic<long long>; lock-free, no alloc).
    long long prevMax = maxCallbackDurationUsMicros_.load(std::memory_order_relaxed);
    while (durUs > prevMax
           && !maxCallbackDurationUsMicros_.compare_exchange_weak(prevMax, durUs, std::memory_order_relaxed))
    {
        // retry with updated prevMax
    }
    // ---- END REAL-TIME CRITICAL PATH -------------------------------------
}

} // namespace radiomic
