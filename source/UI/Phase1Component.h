// Phase 1 — Minimal app wiring + UI for audio engine + device lifecycle.
//
// NOT the final UI (that is Phase 10). Just enough to satisfy Phase 1:
// explicit input/output selection, see input activity, start/stop, NO output
// monitoring unexpectedly (monitoring opt-in + master mute default on),
// master mute + global bypass plumbing, meters, diagnostics.
//
// UI thread NEVER performs DSP; it reads lock-free meter snapshots at ~25 Hz
// (architecture §8; §14). Real-time work stays in AudioEngine::callback.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/AudioDeviceService.h"
#include "Audio/AudioEngine.h"

namespace radiomic
{

class Phase1Component final : public juce::Component, private juce::Timer
{
public:
    Phase1Component();
    ~Phase1Component() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshDevices();
    void startAudio();
    void stopAudio();
    void applyControls();

    // ---- Audio (engine + service) ---------------------------------------
    AudioDeviceService service_;
    AudioEngine engine_;

    // ---- Controls -------------------------------------------------------
    juce::ComboBox typeBox_, inputBox_, outputBox_, bufferBox_;
    juce::ToggleButton monitoringButton_{"Monitor output (opt-in)"};
    juce::ToggleButton muteButton_{"Master mute"};
    juce::ToggleButton bypassButton_{"Global bypass"};
    juce::TextButton refreshButton_{"Refresh devices"};
    juce::TextButton startButton_{"Start"};
    juce::TextButton stopButton_{"Stop"};

    // ---- Readouts -------------------------------------------------------
    juce::Label typeLabel_, inputLabel_, outputLabel_, bufferLabel_;
    juce::Label statusLabel_, diagLabel_, inputMeterLabel_, outputMeterLabel_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Phase1Component)
};

} // namespace radiomic
