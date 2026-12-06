











#pragma once

#include <functional>
#include <string>
#include <vector>

#include <juce_audio_devices/juce_audio_devices.h>

namespace radiomic
{

struct DeviceSelection
{
    std::string typeName;        
    std::string inputDeviceName; 
    std::string outputDeviceName;
    double sampleRate = 0.0;     
    int bufferSizeSamples = 0;   
    
    int inputChannel = -1;
    int outputChannel = -1;
    bool useDefaultInputChannels = true;
    bool useDefaultOutputChannels = true;
};

struct DeviceDiagnostics
{
    std::string deviceName;
    std::string deviceType;
    std::string backend;         
    double sampleRate = 0.0;
    int bufferSizeSamples = 0;
    int numInputChannels = 0;
    int numOutputChannels = 0;
    bool inputConnected = false;
    bool outputConnected = false;
    int inputLatencySamples = 0;
    int outputLatencySamples = 0;
    double inputLatencyMs = 0.0;
    double outputLatencyMs = 0.0;
    double roundTripLatencyMs = 0.0;
    std::string lastError;
};

class AudioDeviceService final : private juce::ChangeListener
{
public:
    
    
    
    static constexpr int kSuggestedBufferSize = 64;
    static constexpr int kAdvancedLowLatencyBufferSize = 32;

    AudioDeviceService();
    ~AudioDeviceService() override;

    
    [[nodiscard]] std::vector<std::string> getAvailableDeviceTypes();
    [[nodiscard]] std::vector<std::string> getAvailableInputDevices(const std::string& typeName = "");
    [[nodiscard]] std::vector<std::string> getAvailableOutputDevices(const std::string& typeName = "");
    [[nodiscard]] std::vector<std::string> getInputChannelNames();   
    [[nodiscard]] std::vector<std::string> getOutputChannelNames();  
    [[nodiscard]] std::vector<double> getAvailableSampleRates();     
    [[nodiscard]] std::vector<int> getAvailableBufferSizes();        

    
    bool setCurrentDeviceType(const std::string& typeName);  

    
    
    
    bool openAndStart(const DeviceSelection& selection, juce::AudioIODeviceCallback* callback);
    void stop();    
    void close();   
    bool isRunning() const noexcept;

    
    void addAudioCallback(juce::AudioIODeviceCallback* callback);
    void removeAudioCallback(juce::AudioIODeviceCallback* callback);

    
    [[nodiscard]] DeviceDiagnostics diagnostics() const;
    [[nodiscard]] std::string lastError() const { return lastError_; }

    
    void setDeviceChangeHandler(std::function<void()> handler) { deviceChangeHandler_ = std::move(handler); }

private:
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    juce::AudioDeviceManager manager_;
    juce::AudioIODeviceCallback* activeCallback_ = nullptr;
    std::string lastError_;
    std::function<void()> deviceChangeHandler_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioDeviceService)
};

} 
