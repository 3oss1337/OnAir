#include "Phase1Component.h"

#include <algorithm>
#include <cmath>

namespace radiomic
{

namespace
{
constexpr int kMeterRefreshHz = 25; // 20-30 Hz (architecture §8/§14)

juce::String fmtDb(float linear)
{
    const float p = std::max(linear, 0.0f);
    if (p <= 0.0001f)
        return "-inf dB";
    return juce::String(juce::Decibels::gainToDecibels(p), 1) + " dB";
}
} // namespace

Phase1Component::Phase1Component()
{
    setOpaque(true);

    typeLabel_.setText("Backend", juce::dontSendNotification);
    inputLabel_.setText("Input (microphone)", juce::dontSendNotification);
    outputLabel_.setText("Output (monitor)", juce::dontSendNotification);
    bufferLabel_.setText("Buffer (samples)", juce::dontSendNotification);

    addAndMakeVisible(typeLabel_);
    addAndMakeVisible(typeBox_);
    addAndMakeVisible(inputLabel_);
    addAndMakeVisible(inputBox_);
    addAndMakeVisible(outputLabel_);
    addAndMakeVisible(outputBox_);
    addAndMakeVisible(bufferLabel_);
    addAndMakeVisible(bufferBox_);

    // Safe defaults: monitoring OFF, master mute ON, bypass off. (§9)
    monitoringButton_.setToggleState(false, juce::dontSendNotification);
    muteButton_.setToggleState(true, juce::dontSendNotification);
    bypassButton_.setToggleState(false, juce::dontSendNotification);

    addAndMakeVisible(monitoringButton_);
    addAndMakeVisible(muteButton_);
    addAndMakeVisible(bypassButton_);
    addAndMakeVisible(refreshButton_);
    addAndMakeVisible(startButton_);
    addAndMakeVisible(stopButton_);

    monitoringButton_.onClick = [this] { applyControls(); };
    muteButton_.onClick = [this] { applyControls(); };
    bypassButton_.onClick = [this] { applyControls(); };
    refreshButton_.onClick = [this] { refreshDevices(); };
    startButton_.onClick = [this] { startAudio(); };
    stopButton_.onClick = [this] { stopAudio(); };

    statusLabel_.setJustificationType(juce::Justification::topLeft);
    diagLabel_.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(statusLabel_);
    addAndMakeVisible(diagLabel_);
    addAndMakeVisible(inputMeterLabel_);
    addAndMakeVisible(outputMeterLabel_);

    statusLabel_.setText("Status: idle", juce::dontSendNotification);
    inputMeterLabel_.setText("Input: -inf dB", juce::dontSendNotification);
    outputMeterLabel_.setText("Output: -inf dB", juce::dontSendNotification);

    // Match safe engine defaults.
    engine_.setMonitoringEnabled(false);
    engine_.setMasterMute(true);
    engine_.setGlobalBypass(false);
    engine_.setMasterGain(1.0f);

    refreshDevices();
    applyControls();

    startTimerHz(kMeterRefreshHz);
}

Phase1Component::~Phase1Component()
{
    stopTimer();
    stopAudio();
    service_.close();
}

void Phase1Component::applyControls()
{
    engine_.setMonitoringEnabled(monitoringButton_.getToggleState());
    engine_.setMasterMute(muteButton_.getToggleState());
    engine_.setGlobalBypass(bypassButton_.getToggleState());
}

void Phase1Component::refreshDevices()
{
    const auto currentType = typeBox_.getText();

    typeBox_.clear(juce::dontSendNotification);
    int id = 1;
    for (const auto& t : service_.getAvailableDeviceTypes())
        typeBox_.addItem(t, id++);

    if (currentType.isNotEmpty())
        typeBox_.setText(currentType, juce::dontSendNotification);
    if (typeBox_.getSelectedId() == 0 && typeBox_.getNumItems() > 0)
        typeBox_.setSelectedId(1, juce::dontSendNotification);

    const juce::String type = typeBox_.getText();

    inputBox_.clear(juce::dontSendNotification);
    id = 1;
    inputBox_.addItem("(none)", id++);
    for (const auto& name : service_.getAvailableInputDevices(type.toStdString()))
        inputBox_.addItem(name, id++);
    inputBox_.setSelectedId(1, juce::dontSendNotification); // no loopback auto-select

    outputBox_.clear(juce::dontSendNotification);
    id = 1;
    outputBox_.addItem("(none)", id++);
    for (const auto& name : service_.getAvailableOutputDevices(type.toStdString()))
        outputBox_.addItem(name, id++);
    outputBox_.setSelectedId(1, juce::dontSendNotification);

    bufferBox_.clear(juce::dontSendNotification);
    id = 1;
    auto sizes = service_.getAvailableBufferSizes();
    // Always offer suggested sizes; intersect with supported where known. (§18)
    static const int kSuggested[4] = {32, 64, 128, 256};
    if (sizes.empty())
    {
        for (int s : kSuggested) { bufferBox_.addItem(juce::String(s), id++); }
    }
    else
    {
        for (int s : kSuggested)
            if (std::find(sizes.begin(), sizes.end(), s) != sizes.end())
                bufferBox_.addItem(juce::String(s), id++);
        if (bufferBox_.getNumItems() == 0)
            for (int s : sizes) bufferBox_.addItem(juce::String(s), id++);
    }
    bufferBox_.setText(juce::String(AudioDeviceService::kSuggestedBufferSize), juce::dontSendNotification);
}

void Phase1Component::startAudio()
{
    stopAudio();

    DeviceSelection sel;
    sel.typeName = typeBox_.getText().toStdString();

    const juce::String in = inputBox_.getText();
    const juce::String out = outputBox_.getText();
    sel.inputDeviceName = (in == "(none)") ? std::string() : in.toStdString();
    sel.outputDeviceName = (out == "(none)") ? std::string() : out.toStdString();

    const int buf = bufferBox_.getText().getIntValue();
    sel.bufferSizeSamples = buf > 0 ? buf : AudioDeviceService::kSuggestedBufferSize;
    sel.sampleRate = 0.0; // use device-native; suggest 48 kHz subject to support; reported back
    sel.useDefaultInputChannels = true;
    sel.useDefaultOutputChannels = true;

    applyControls();

    if (service_.openAndStart(sel, &engine_))
    {
        statusLabel_.setText("Status: running", juce::dontSendNotification);
    }
    else
    {
        // No silent fallback; surface actionable error; keep app usable.
        statusLabel_.setText("Status: could not start — " + service_.lastError(), juce::dontSendNotification);
    }
}

void Phase1Component::stopAudio()
{
    service_.removeAudioCallback(&engine_);
    service_.stop();
    statusLabel_.setText("Status: stopped", juce::dontSendNotification);
}

void Phase1Component::timerCallback()
{
    // Read lock-free snapshots; no DSP on UI thread; modest refresh.
    const auto inMet = engine_.inputMeter();
    const auto outMet = engine_.outputMeter();
    const auto d = engine_.diagnostics();
    const auto svc = service_.diagnostics();

    inputMeterLabel_.setText("Input: " + fmtDb(inMet.peak) + " peak / " + fmtDb(inMet.rms) + " RMS",
                             juce::dontSendNotification);
    outputMeterLabel_.setText("Output: " + fmtDb(outMet.peak) + " peak / " + fmtDb(outMet.rms) + " RMS",
                              juce::dontSendNotification);

    juce::String diag;
    diag << "backend=" << svc.backend
         << "  device=" << svc.deviceName
         << "  rate=" << juce::String(svc.sampleRate, 1) << " Hz"
         << "  block=" << juce::String(svc.bufferSizeSamples)
         << "  inCh=" << juce::String(svc.numInputChannels)
         << "  outCh=" << juce::String(svc.numOutputChannels)
         << "  lastBlock=" << juce::String(d.lastNumSamples)
         << "\ncallbacks=" << juce::String(d.callbackCount)
         << "  errors=" << juce::String(d.audioDeviceErrorCount)
         << "  lastUs=" << juce::String(d.lastCallbackDurationUs, 1)
         << "  maxUs=" << juce::String(d.maxCallbackDurationUs, 1)
         << "  monitoring=" << (engine_.isMonitoringEnabled() ? "on" : "off")
         << "  muted=" << (engine_.isMasterMute() ? "yes" : "no");
    if (!svc.lastError.empty())
        diag << "\nerror: " << svc.lastError;
    diagLabel_.setText(diag, juce::dontSendNotification);
}

void Phase1Component::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void Phase1Component::resized()
{
    auto r = getLocalBounds().reduced(8);
    const int rowH = 26;
    const int gap = 4;

    auto row = [&](juce::Component& c) { c.setBounds(r.removeFromTop(rowH)); r.removeFromTop(gap); };

    // Backend + device rows: label + control
    {
        auto a = r.removeFromTop(rowH); typeLabel_.setBounds(a.removeFromLeft(160)); typeBox_.setBounds(a); r.removeFromTop(gap);
        auto b = r.removeFromTop(rowH); inputLabel_.setBounds(b.removeFromLeft(160)); inputBox_.setBounds(b); r.removeFromTop(gap);
        auto c = r.removeFromTop(rowH); outputLabel_.setBounds(c.removeFromLeft(160)); outputBox_.setBounds(c); r.removeFromTop(gap);
        auto d = r.removeFromTop(rowH); bufferLabel_.setBounds(d.removeFromLeft(160)); bufferBox_.setBounds(d); r.removeFromTop(gap);
    }

    {
        auto a = r.removeFromTop(rowH);
        monitoringButton_.setBounds(a.removeFromLeft(220));
        muteButton_.setBounds(a.removeFromLeft(140));
        bypassButton_.setBounds(a.removeFromLeft(140));
        r.removeFromTop(gap);
        auto b = r.removeFromTop(rowH);
        refreshButton_.setBounds(b.removeFromLeft(140));
        startButton_.setBounds(b.removeFromLeft(80));
        stopButton_.setBounds(b.removeFromLeft(80));
        r.removeFromTop(gap);
    }

    inputMeterLabel_.setBounds(r.removeFromTop(rowH)); r.removeFromTop(gap);
    outputMeterLabel_.setBounds(r.removeFromTop(rowH)); r.removeFromTop(gap);
    statusLabel_.setBounds(r.removeFromTop(rowH)); r.removeFromTop(gap);
    diagLabel_.setBounds(r);

    (void) row;
}

} // namespace radiomic
