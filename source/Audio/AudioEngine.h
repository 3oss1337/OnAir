
















#pragma once

#include <array>
#include <atomic>

#include <juce_audio_devices/juce_audio_devices.h>

#include "MeteringService.h"
#include "PassThrough.h"

#include "DSP/DspProcessor.h"

namespace radiomic
{

struct AudioDiagnostics
{
    bool running = false;
    bool deviceError = false;
    double sampleRate = 0.0;          
    int blockSizeSamples = 0;         
    int numInputChannels = 0;
    int numOutputChannels = 0;
    long long callbackCount = 0;
    long long xrunCount = 0;          
    long long audioDeviceErrorCount = 0;
    double lastCallbackDurationUs = 0.0;  
    double maxCallbackDurationUs = 0.0;   
    int lastNumSamples = 0;
    int dspLatencySamples = 0;           
};






class AudioEngine final : public juce::AudioIODeviceCallback
{
public:
    AudioEngine() = default;
    ~AudioEngine() override = default;

    
    void setMonitoringEnabled(bool enabled) noexcept { monitoringEnabled_.store(enabled, std::memory_order_relaxed); }
    [[nodiscard]] bool isMonitoringEnabled() const noexcept { return monitoringEnabled_.load(std::memory_order_relaxed); }

    void setMasterMute(bool muted) noexcept { masterMute_.store(muted, std::memory_order_relaxed); }
    [[nodiscard]] bool isMasterMute() const noexcept { return masterMute_.load(std::memory_order_relaxed); }

    void setGlobalBypass(bool bypass) noexcept { globalBypass_.store(bypass, std::memory_order_relaxed); dsp_.setGlobalBypass(bypass); }
    [[nodiscard]] bool isGlobalBypass() const noexcept { return globalBypass_.load(std::memory_order_relaxed); }

    
    void setMasterGain(float gain) noexcept { masterGain_.store(clampFinite(gain, 0.0f, kMaxMasterGain), std::memory_order_relaxed); }
    [[nodiscard]] float masterGain() const noexcept { return masterGain_.load(std::memory_order_relaxed); }

    
    void setOutputCeiling(float ceiling) noexcept { outputCeiling_.store(clampFinite(ceiling, 0.0f, kMaxOutputCeiling), std::memory_order_relaxed); }
    [[nodiscard]] float outputCeiling() const noexcept { return outputCeiling_.load(std::memory_order_relaxed); }

    
    void setInputChannel(int channel) noexcept { inputChannel_.store(channel < 0 ? 0 : channel, std::memory_order_relaxed); }
    void setMixAllInputsToMono(bool mix) noexcept { mixAllInputsToMono_.store(mix, std::memory_order_relaxed); }

    
    [[nodiscard]] MeterSnapshot inputMeter() const noexcept { return metering_.input.snapshot(); }
    [[nodiscard]] MeterSnapshot outputMeter() const noexcept { return metering_.output.snapshot(); }

    
    [[nodiscard]] AudioDiagnostics diagnostics() const noexcept;

    
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) noexcept override;

    void audioDeviceAboutToStart(juce::AudioIODevice* device) noexcept override;
    void audioDeviceStopped() noexcept override;
    void audioDeviceError(const juce::String& errorMessage) noexcept override;

    
    void reset() noexcept;

public:
    [[nodiscard]] dsp::DspProcessor& dsp() noexcept { return dsp_; }
    [[nodiscard]] const dsp::DspProcessor& dsp() const noexcept { return dsp_; }
    static constexpr int kMaxChunk = 512;

private:
    PassThroughConfig snapshotConfig() const noexcept;

    
    std::atomic<bool> monitoringEnabled_{false};  
    std::atomic<bool> masterMute_{true};          
    std::atomic<bool> globalBypass_{false};
    std::atomic<float> masterGain_{1.0f};
    std::atomic<float> outputCeiling_{1.0f};
    std::atomic<int> inputChannel_{0};
    std::atomic<bool> mixAllInputsToMono_{false};

    
    MeteringService metering_;

    
    std::array<float, kMaxChunk> monoScratch_{};
    dsp::DspProcessor dsp_;
    bool emitting_ = false;

    
    std::atomic<bool> running_{false};
    std::atomic<bool> deviceError_{false};
    std::atomic<long long> callbackCount_{0};
    std::atomic<long long> xrunCount_{0};
    std::atomic<long long> audioDeviceErrorCount_{0};
    std::atomic<int> lastNumSamples_{0};
    std::atomic<int> dspLatencySamples_{0};

    
    std::atomic<long long> lastCallbackDurationUsMicros_{0};
    std::atomic<long long> maxCallbackDurationUsMicros_{0};

    
    std::atomic<double> sampleRate_{0.0};
    std::atomic<int> blockSizeSamples_{0};
    std::atomic<int> numInputChannels_{0};
    std::atomic<int> numOutputChannels_{0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};

} 
