// Phase 1 — AudioDeviceService (architecture §4.1): device enumeration,
// explicit input/output selection, start/stop, device-change + disconnect
// handling, sample-rate + block-size reporting, backend exposure.
//
// Built on JUCE `juce::AudioDeviceManager`. NOT on the audio thread; calls
// here may allocate. Real-time callback work is in AudioEngine.
//
// Safety (architecture §9, plan §18): explicit input/output selection; NEVER
// auto-select a loopback/unrelated device as microphone input; NO silent
// fallback to a different device/routing; errors are surfaced; device
// disconnect/reconfigure stops safely and can re-prepare.

#pragma once

#include <functional>
#include <string>
#include <vector>

#include <juce_audio_devices/juce_audio_devices.h>

namespace radiomic
{

struct DeviceSelection
{
    std::string typeName;        // e.g. "Windows Audio", "WASAPI", "CoreAudio", "ASIO"; empty = current
    std::string inputDeviceName; // explicit microphone; empty = none
    std::string outputDeviceName;// explicit output; empty = none
    double sampleRate = 0.0;     // 0 = let device choose sensible rate; reported back
    int bufferSizeSamples = 0;   // 0 = device default; suggest 64; reported back
    // Channel selection (hardware channels). -1 = device default set.
    int inputChannel = -1;
    int outputChannel = -1;
    bool useDefaultInputChannels = true;
    bool useDefaultOutputChannels = true;
};

struct DeviceDiagnostics
{
    std::string deviceName;
    std::string deviceType;
    std::string backend;         // == deviceType; explicit
    double sampleRate = 0.0;
    int bufferSizeSamples = 0;
    int numInputChannels = 0;
    int numOutputChannels = 0;
    bool inputConnected = false;
    bool outputConnected = false;
    std::string lastError;
};

class AudioDeviceService final : private juce::ChangeListener
{
public:
    // Suggested buffer sizes (plan §18); only sizes the backend supports are
    // returned by getAvailableBufferSizes(). Default suggestion = 64; 32 is
    // advanced. Smaller buffers = lower latency but higher dropout risk.
    static constexpr int kSuggestedBufferSize = 64;
    static constexpr int kAdvancedLowLatencyBufferSize = 32;

    AudioDeviceService();
    ~AudioDeviceService() override;

    // ---- Enumeration (NOT on audio thread) -------------------------------
    [[nodiscard]] std::vector<std::string> getAvailableDeviceTypes();
    [[nodiscard]] std::vector<std::string> getAvailableInputDevices(const std::string& typeName = "");
    [[nodiscard]] std::vector<std::string> getAvailableOutputDevices(const std::string& typeName = "");
    [[nodiscard]] std::vector<std::string> getInputChannelNames();   // current device
    [[nodiscard]] std::vector<std::string> getOutputChannelNames();  // current device
    [[nodiscard]] std::vector<double> getAvailableSampleRates();     // current device
    [[nodiscard]] std::vector<int> getAvailableBufferSizes();        // current device; caller can show 32/64/128/256 subset

    // ---- Backend selection -----------------------------------------------
    bool setCurrentDeviceType(const std::string& typeName);  // no silent fallback

    // ---- Explicit start/stop ---------------------------------------------
    // Open explicit devices + start callbacks. Returns false + lastError on
    // failure; NEVER silently substitutes another device or routing.
    bool openAndStart(const DeviceSelection& selection, juce::AudioIODeviceCallback* callback);
    void stop();    // remove callback + stop device safely
    void close();   // stop + close device
    bool isRunning() const noexcept;

    // ---- Callback plumbing -----------------------------------------------
    void addAudioCallback(juce::AudioIODeviceCallback* callback);
    void removeAudioCallback(juce::AudioIODeviceCallback* callback);

    // ---- Diagnostics (not on audio thread) -------------------------------
    [[nodiscard]] DeviceDiagnostics diagnostics() const;
    [[nodiscard]] std::string lastError() const { return lastError_; }

    // ---- Device-change / disconnect notification -------------------------
    void setDeviceChangeHandler(std::function<void()> handler) { deviceChangeHandler_ = std::move(handler); }

private:
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    juce::AudioDeviceManager manager_;
    juce::AudioIODeviceCallback* activeCallback_ = nullptr;
    std::string lastError_;
    std::function<void()> deviceChangeHandler_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioDeviceService)
};

} // namespace radiomic
