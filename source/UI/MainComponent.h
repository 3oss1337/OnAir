#pragma once

#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/AudioDeviceService.h"
#include "Audio/AudioEngine.h"
#include "Presets/PresetService.h"

namespace radiomic
{

class ModulePanel final : public juce::Component
{
public:
    ModulePanel(dsp::DspProcessor& chain, dsp::DspProcessor::Stage stage, juce::String title);

    void paint(juce::Graphics&) override;
    void resized() override;

    void setGainReductionDb(float db);
    void refreshFromChain();

    dsp::DspProcessor::Stage stage() const noexcept { return stage_; }

private:
    void buildControls();

    dsp::DspProcessor& chain_;
    dsp::DspProcessor::Stage stage_;
    juce::String title_;

    juce::ToggleButton enableButton_{"Bypass-safe enable"};
    juce::TextButton resetButton_{"Reset"};
    juce::Label titleLabel_;
    juce::Label grLabel_;

    struct ParamControl
    {
        std::string id;
        std::string name;
        std::string unit;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
    };
    std::vector<ParamControl> params_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulePanel)
};

class MainComponent final : public juce::Component, private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshDevices();
    void startAudio();
    void stopAudio();
    void applyControls();
    void populateChain();
    void refreshModules();
    void applyPresetJson(const juce::String& json);
    void refreshPresetList();

    static juce::String fmtDb(float linear);

    AudioDeviceService service_;
    AudioEngine engine_;
    presets::PresetService presetService_;

    juce::ComboBox typeBox_, inputBox_, outputBox_, bufferBox_;
    juce::ToggleButton monitoringButton_{"Monitor output (opt-in)"};
    juce::ToggleButton muteButton_{"Master mute"};
    juce::ToggleButton bypassButton_{"Global bypass"};
    juce::Slider masterGainSlider_;
    juce::Label masterGainLabel_;
    juce::TextButton refreshButton_{"Refresh"};
    juce::TextButton startButton_{"Start"};
    juce::TextButton stopButton_{"Stop"};
    juce::Label statusLabel_, diagLabel_, inputMeterLabel_, outputMeterLabel_, feedbackLabel_;

    juce::ComboBox presetBox_;
    juce::TextButton applyPresetButton_{"Apply"};
    juce::TextButton savePresetButton_{"Save..."};
    juce::TextButton loadPresetButton_{"Load..."};
    juce::TextButton neutralButton_{"Neutral"};
    juce::TextButton voiceButton_{"Conservative voice"};

    std::vector<std::unique_ptr<ModulePanel>> modules_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

} 
