#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/AudioDeviceService.h"
#include "Audio/AudioEngine.h"
#include "OnAirLookAndFeel.h"
#include "Presets/PresetService.h"
#include "Widgets.h"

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
    [[nodiscard]] int preferredHeight() const noexcept;

    std::function<void()> beforeChange;

    dsp::DspProcessor::Stage stage() const noexcept { return stage_; }

private:
    void buildControls();

    dsp::DspProcessor& chain_;
    dsp::DspProcessor::Stage stage_;
    juce::String title_;

    juce::ToggleButton enableButton_{"Enabled"};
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
    juce::Rectangle<int> curveArea_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulePanel)
};

class MainComponent final : public juce::Component, private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void timerCallback() override;
    void pushUndo();
    void undo();
    static juce::File presetDirectory();
    void refreshDevices();
    void refreshChannelList();
    void startAudio();
    void stopAudio();
    void applyControls();
    void updateMonitorBanner();
    void updateVirtualMicHint();
    void selectCableOutputIfAvailable();
    void populateChain();
    void refreshModules();
    void applyPresetJson(const juce::String& json);
    void refreshPresetList();

    OnAirLookAndFeel lookAndFeel_;

    AudioDeviceService service_;
    AudioEngine engine_;
    presets::PresetService presetService_;

    StatusPill statusPill_;

    juce::Label backendLabel_, inputLabel_, channelLabel_, outputLabel_, bufferLabel_;
    juce::ComboBox typeBox_, inputBox_, outputBox_, inputChannelBox_, bufferBox_;
    juce::ToggleButton monitoringButton_{"Monitor output"};
    juce::ToggleButton muteButton_{"Master mute"};
    juce::ToggleButton bypassButton_{"Global bypass"};
    juce::ToggleButton virtualMicButton_{"Virtual mic output"};
    juce::Slider masterGainSlider_;
    juce::Label masterGainLabel_;
    juce::TextButton refreshButton_{"Refresh"};
    juce::TextButton startButton_{"Start"};
    juce::TextButton stopButton_{"Stop"};
    juce::Label statusLabel_, feedbackLabel_, virtualMicHint_;
    juce::TextEditor diagEditor_;

    MeterBar inputMeter_{"IN"};
    MeterBar outputMeter_{"OUT"};

    juce::ComboBox presetBox_;
    juce::TextButton applyPresetButton_{"Apply"};
    juce::TextButton savePresetButton_{"Save"};
    juce::TextButton loadPresetButton_{"Load"};
    juce::TextButton deletePresetButton_{"Delete"};
    juce::TextButton neutralButton_{"Neutral"};
    juce::TextButton voiceButton_{"Voice"};
    std::vector<juce::File> savedPresets_;
    std::vector<juce::String> undoStack_;

    juce::Component modulesContainer_;
    juce::Viewport modulesViewport_;
    std::vector<std::unique_ptr<ModulePanel>> modules_;

    juce::Rectangle<int> headerArea_, deviceCardArea_, bottomArea_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

} 
