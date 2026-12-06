#include "AudioDeviceService.h"

#include <algorithm>

namespace radiomic
{

namespace
{
[[nodiscard]] std::vector<std::string> toStdVector(const juce::StringArray& a)
{
    std::vector<std::string> out;
    out.reserve(static_cast<size_t>(a.size()));
    for (const auto& s : a)
        out.push_back(s.toStdString());
    return out;
}

[[nodiscard]] juce::AudioIODeviceType* findType(juce::AudioDeviceManager& m, const std::string& typeName)
{
    auto& types = m.getAvailableDeviceTypes();
    for (auto* t : types)
    {
        if (t != nullptr && (typeName.empty() || t->getTypeName().toStdString() == typeName))
            return t;
    }
    return m.getCurrentDeviceTypeObject();
}
} // namespace

AudioDeviceService::AudioDeviceService()
{
    manager_.addChangeListener(this);

    // Populate available backends WITHOUT auto-opening/auto-selecting a
    // device. No loopback auto-selection. Failure is non-fatal here; explicit
    // openAndStart() surfaces errors. (Phase 1; not on audio thread.)
    // NOTE: ASIO is not enabled in this build (no ASIO SDK; JUCE_ASIO=0);
    // on Windows, WASAPI Shared/Exclusive + DirectSound are exposed; macOS
    // CoreAudio via JUCE. No silent fallback. (See implementation log.)
    manager_.initialise(/*maxNumInputChannelsNeeded*/ 0,
                        /*maxNumOutputChannelsNeeded*/ 0,
                        /*savedState*/ nullptr,
                        /*selectDefaultOnFailure*/ false);
}

AudioDeviceService::~AudioDeviceService()
{
    manager_.removeChangeListener(this);
    close();
}

// ---------------------------------------------------------------------------
std::vector<std::string> AudioDeviceService::getAvailableDeviceTypes()
{
    std::vector<std::string> names;
    auto& types = manager_.getAvailableDeviceTypes();
    names.reserve(static_cast<size_t>(types.size()));
    for (auto* t : types)
    {
        if (t != nullptr)
            names.push_back(t->getTypeName().toStdString());
    }
    return names;
}

std::vector<std::string> AudioDeviceService::getAvailableInputDevices(const std::string& typeName)
{
    if (auto* t = findType(manager_, typeName))
    {
        t->scanForDevices();
        return toStdVector(t->getDeviceNames(/*wantInputNames*/ true));
    }
    return {};
}

std::vector<std::string> AudioDeviceService::getAvailableOutputDevices(const std::string& typeName)
{
    if (auto* t = findType(manager_, typeName))
    {
        t->scanForDevices();
        return toStdVector(t->getDeviceNames(/*wantInputNames*/ false));
    }
    return {};
}

std::vector<std::string> AudioDeviceService::getInputChannelNames()
{
    if (auto* d = manager_.getCurrentAudioDevice())
        return toStdVector(d->getInputChannelNames());
    return {};
}

std::vector<std::string> AudioDeviceService::getOutputChannelNames()
{
    if (auto* d = manager_.getCurrentAudioDevice())
        return toStdVector(d->getOutputChannelNames());
    return {};
}

std::vector<double> AudioDeviceService::getAvailableSampleRates()
{
    std::vector<double> rates;
    if (auto* d = manager_.getCurrentAudioDevice())
    {
        auto a = d->getAvailableSampleRates();
        rates.assign(a.begin(), a.end());
    }
    return rates;
}

std::vector<int> AudioDeviceService::getAvailableBufferSizes()
{
    std::vector<int> sizes;
    if (auto* d = manager_.getCurrentAudioDevice())
    {
        auto a = d->getAvailableBufferSizes();
        sizes.assign(a.begin(), a.end());
    }
    return sizes;
}

bool AudioDeviceService::setCurrentDeviceType(const std::string& typeName)
{
    auto& types = manager_.getAvailableDeviceTypes();
    for (auto* t : types)
    {
        if (t != nullptr && t->getTypeName().toStdString() == typeName)
        {
            manager_.setCurrentAudioDeviceType(juce::String(typeName), true);
            return true;
        }
    }
    lastError_ = "Unknown device type: " + typeName;  // no silent fallback
    return false;
}

// ---------------------------------------------------------------------------
bool AudioDeviceService::openAndStart(const DeviceSelection& selection,
                                      juce::AudioIODeviceCallback* callback)
{
    // Stop any current device safely before reconfiguring (architecture §9).
    close();
    lastError_.clear();

    if (!selection.typeName.empty())
    {
        if (!setCurrentDeviceType(selection.typeName))
            return false;
    }

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    setup.outputDeviceName = juce::String(selection.outputDeviceName);
    setup.inputDeviceName = juce::String(selection.inputDeviceName);
    setup.sampleRate = selection.sampleRate;
    setup.bufferSize = selection.bufferSizeSamples;
    setup.useDefaultInputChannels = selection.useDefaultInputChannels;
    setup.useDefaultOutputChannels = selection.useDefaultOutputChannels;

    if (!selection.useDefaultInputChannels && selection.inputChannel >= 0)
    {
        setup.inputChannels.clear();
        setup.inputChannels.setBit(selection.inputChannel, true);
    }
    if (!selection.useDefaultOutputChannels && selection.outputChannel >= 0)
    {
        setup.outputChannels.clear();
        setup.outputChannels.setBit(selection.outputChannel, true);
    }

    const juce::String err = manager_.setAudioDeviceSetup(setup, /*treatAsChosenDevice*/ true);
    if (err.isNotEmpty())
    {
        lastError_ = err.toStdString();  // no silent fallback
        return false;
    }

    if (manager_.getCurrentAudioDevice() == nullptr)
    {
        lastError_ = "No audio device opened (check availability; no loopback auto-selected).";
        return false;
    }

    if (callback != nullptr)
    {
        activeCallback_ = callback;
        manager_.addAudioCallback(callback);  // starts callbacks
    }

    lastError_.clear();
    return true;
}

void AudioDeviceService::stop()
{
    // Safe ordering: remove callback first (JUCE stops invoking + drains),
    // then stop device. No deallocation of callback-owned state here.
    if (activeCallback_ != nullptr)
    {
        manager_.removeAudioCallback(activeCallback_);
        activeCallback_ = nullptr;
    }
    if (auto* d = manager_.getCurrentAudioDevice())
        d->stop();
}

void AudioDeviceService::close()
{
    stop();
    manager_.closeAudioDevice();
}

bool AudioDeviceService::isRunning() const noexcept
{
    if (auto* d = manager_.getCurrentAudioDevice())
        return d->isPlaying();
    return false;
}

void AudioDeviceService::addAudioCallback(juce::AudioIODeviceCallback* callback)
{
    manager_.addAudioCallback(callback);
}

void AudioDeviceService::removeAudioCallback(juce::AudioIODeviceCallback* callback)
{
    manager_.removeAudioCallback(callback);  // safe removal; JUCE stops callback first
}

// ---------------------------------------------------------------------------
DeviceDiagnostics AudioDeviceService::diagnostics() const
{
    DeviceDiagnostics d;
    if (auto* dev = manager_.getCurrentAudioDevice())
    {
        d.deviceName = dev->getName().toStdString();
        d.deviceType = dev->getTypeName().toStdString();
        d.backend = d.deviceType;
        d.sampleRate = dev->getCurrentSampleRate();
        d.bufferSizeSamples = dev->getCurrentBufferSizeSamples();
        const int inBits = dev->getActiveInputChannels().countNumberOfSetBits();
        const int outBits = dev->getActiveOutputChannels().countNumberOfSetBits();
        d.numInputChannels = inBits;
        d.numOutputChannels = outBits;
        d.inputConnected = inBits > 0;
        d.outputConnected = outBits > 0;
    }
    d.lastError = lastError_;
    return d;
}

// ---------------------------------------------------------------------------
void AudioDeviceService::changeListenerCallback(juce::ChangeBroadcaster*)
{
    // Message thread. Re-read current setup; do NOT auto-select loopback;
    // disconnect leaves device stopped; no silent fallback. Engine re-prepare
    // is driven via JUCE audio callbacks (audioDeviceAboutToStart/Stopped).
    if (manager_.getCurrentAudioDevice() == nullptr)
        lastError_ = "Audio device changed/disconnected; no device currently open.";

    if (deviceChangeHandler_)
        deviceChangeHandler_();
}

} // namespace radiomic
