// Phase 1 — AudioEngine (architecture §4.1): owns the JUCE audio callback,
// coordinates input conditioning, (Phase 1: no DSP yet) safe pass-through,
// metering, and output. Real-time safe.
//
// REAL-TIME CONSTRAINTS (docs/architecture.md §6, AGENTS.md rules 5-8):
//   audioDeviceIOCallbackWithContext runs on the audio thread. It MUST NOT:
//   allocate/deallocate, lock a mutex, block, do file/network I/O, call UI,
//   throw, or do unbounded work. All state is prepared in
//   audioDeviceAboutToStart (not the audio thread); parameters cross threads
//   via std::atomic; metering is published lock-free. It is `noexcept`.
//
// Phase 1 scope: minimal callback; safe input→output copy ONLY when monitoring
// is explicitly enabled and not muted; master mute; global-bypass plumbing;
// input/output peak+RMS metering; input conditioning; finite-value guard;
// variable block sizes; zero-length blocks; safe bypass on invalid state.
// NO DSP chain yet (Phase 2+). NO lookahead. Sample-peak only (no limiter yet).

#pragma once

#include <atomic>

#include <juce_audio_devices/juce_audio_devices.h>

#include "MeteringService.h"
#include "PassThrough.h"

namespace radiomic
{

struct AudioDiagnostics
{
    bool running = false;
    bool deviceError = false;
    double sampleRate = 0.0;          // active device rate
    int blockSizeSamples = 0;         // current buffer size in samples
    int numInputChannels = 0;
    int numOutputChannels = 0;
    long long callbackCount = 0;
    long long xrunCount = 0;          // best-effort; see note
    long long audioDeviceErrorCount = 0;
    double lastCallbackDurationUs = 0.0;  // measured DSP/render time
    double maxCallbackDurationUs = 0.0;   // worst-case since start
    int lastNumSamples = 0;           // observed (variable block size)
};

// NOTE on xrun counting: JUCE does not uniformly expose per-callback xruns
// across backends. `audioDeviceError` increments `audioDeviceErrorCount`;
// `xrunCount` is reserved + documented; not silently faked. See implementation
// log. Active sample rate + block size are always reported (Phase 1 req).

class AudioEngine final : public juce::AudioIODeviceCallback
{
public:
    AudioEngine() = default;
    ~AudioEngine() override = default;

    // ---- Real-time-safe controls (atomics; validated before store) --------
    void setMonitoringEnabled(bool enabled) noexcept { monitoringEnabled_.store(enabled, std::memory_order_relaxed); }
    [[nodiscard]] bool isMonitoringEnabled() const noexcept { return monitoringEnabled_.load(std::memory_order_relaxed); }

    void setMasterMute(bool muted) noexcept { masterMute_.store(muted, std::memory_order_relaxed); }
    [[nodiscard]] bool isMasterMute() const noexcept { return masterMute_.load(std::memory_order_relaxed); }

    void setGlobalBypass(bool bypass) noexcept { globalBypass_.store(bypass, std::memory_order_relaxed); }
    [[nodiscard]] bool isGlobalBypass() const noexcept { return globalBypass_.load(std::memory_order_relaxed); }

    // Master gain: finite, clamped to [0, kMaxMasterGain]; rejects invalid.
    void setMasterGain(float gain) noexcept { masterGain_.store(clampFinite(gain, 0.0f, kMaxMasterGain), std::memory_order_relaxed); }
    [[nodiscard]] float masterGain() const noexcept { return masterGain_.load(std::memory_order_relaxed); }

    // Conservative output ceiling: finite, clamped to [0, kMaxOutputCeiling].
    void setOutputCeiling(float ceiling) noexcept { outputCeiling_.store(clampFinite(ceiling, 0.0f, kMaxOutputCeiling), std::memory_order_relaxed); }
    [[nodiscard]] float outputCeiling() const noexcept { return outputCeiling_.load(std::memory_order_relaxed); }

    // Input conditioning (mono mic path).
    void setInputChannel(int channel) noexcept { inputChannel_.store(channel < 0 ? 0 : channel, std::memory_order_relaxed); }
    void setMixAllInputsToMono(bool mix) noexcept { mixAllInputsToMono_.store(mix, std::memory_order_relaxed); }

    // ---- Metering (lock-free snapshot reads) -----------------------------
    [[nodiscard]] MeterSnapshot inputMeter() const noexcept { return metering_.input.snapshot(); }
    [[nodiscard]] MeterSnapshot outputMeter() const noexcept { return metering_.output.snapshot(); }

    // ---- Diagnostics (non-blocking reads; call from non-audio thread) ----
    [[nodiscard]] AudioDiagnostics diagnostics() const noexcept;

    // ---- juce::AudioIODeviceCallback -------------------------------------
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) noexcept override;

    void audioDeviceAboutToStart(juce::AudioIODevice* device) noexcept override;
    void audioDeviceStopped() noexcept override;
    void audioDeviceError(const juce::String& errorMessage) noexcept override;

    // Safe state reset; no reallocation. Not called on the audio thread.
    void reset() noexcept;

private:
    PassThroughConfig snapshotConfig() const noexcept;

    // ---- Real-time controls (atomic) -------------------------------------
    std::atomic<bool> monitoringEnabled_{false};  // monitoring is opt-in
    std::atomic<bool> masterMute_{true};          // safe default: muted
    std::atomic<bool> globalBypass_{false};
    std::atomic<float> masterGain_{1.0f};
    std::atomic<float> outputCeiling_{1.0f};
    std::atomic<int> inputChannel_{0};
    std::atomic<bool> mixAllInputsToMono_{false};

    // ---- Lock-free metering ----------------------------------------------
    MeteringService metering_;

    // ---- Diagnostics (atomic; no locks) ----------------------------------
    std::atomic<bool> running_{false};
    std::atomic<bool> deviceError_{false};
    std::atomic<long long> callbackCount_{0};
    std::atomic<long long> xrunCount_{0};
    std::atomic<long long> audioDeviceErrorCount_{0};
    std::atomic<int> lastNumSamples_{0};

    // Stored as micros in atomic<long long> to avoid locking on duration.
    std::atomic<long long> lastCallbackDurationUsMicros_{0};
    std::atomic<long long> maxCallbackDurationUsMicros_{0};

    // Set in audioDeviceAboutToStart (not audio thread), read for diagnostics.
    std::atomic<double> sampleRate_{0.0};
    std::atomic<int> blockSizeSamples_{0};
    std::atomic<int> numInputChannels_{0};
    std::atomic<int> numOutputChannels_{0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};

} // namespace radiomic
