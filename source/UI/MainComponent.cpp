#include "MainComponent.h"

#include <algorithm>
#include <cmath>

#include "DSP/Compressor.h"
#include "DSP/DeEsser.h"
#include "DSP/DownwardExpander.h"
#include "DSP/HighPassFilter.h"
#include "DSP/Limiter.h"
#include "DSP/ParametricEQ.h"

namespace radiomic
{

namespace
{
constexpr int kMeterRefreshHz = 25;
const juce::String kStageNames[dsp::DspProcessor::kNumStages] = {"HPF", "Expander", "De-esser", "EQ", "Compressor", "Limiter"};
}

juce::String MainComponent::fmtDb(float linear)
{
    const float p = std::max(linear, 0.0f);
    if (p <= 0.0001f) return "-inf dB";
    return juce::String(juce::Decibels::gainToDecibels(p), 1) + " dB";
}

ModulePanel::ModulePanel(dsp::DspProcessor& chain, dsp::DspProcessor::Stage stage, juce::String title)
    : chain_(chain), stage_(stage), title_(std::move(title))
{
    addAndMakeVisible(titleLabel_); titleLabel_.setText(title_, juce::dontSendNotification); titleLabel_.setFont(juce::FontOptions(16.0f)); titleLabel_.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(enableButton_); enableButton_.setButtonText("Enabled"); enableButton_.setToggleState(chain_.isStageEnabled(stage_), juce::dontSendNotification);
    enableButton_.onClick = [this] { chain_.setStageEnabled(stage_, enableButton_.getToggleState()); };
    addAndMakeVisible(resetButton_); resetButton_.onClick = [this] { if (auto* m = chain_.module(stage_)) { m->reset(); refreshFromChain(); } };
    addAndMakeVisible(grLabel_); grLabel_.setJustificationType(juce::Justification::centredRight); grLabel_.setText("GR: 0.0 dB", juce::dontSendNotification);
    buildControls();
}

void ModulePanel::buildControls()
{
    params_.clear();
    auto* m = chain_.module(stage_);
    if (m == nullptr) return;
    for (const auto& def : m->parameters())
    {
        ParamControl pc; pc.id = def.id; pc.name = def.name; pc.unit = def.unit;
        pc.slider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        pc.slider->setRange(def.minValue, def.maxValue, def.step > 0.0f ? def.step : 0.0);
        pc.slider->setValue(m->getParameter(def.id, def.defaultValue), juce::dontSendNotification);
        if (def.skew > 0.0f && def.skew != 1.0f) pc.slider->setSkewFactor(def.skew);
        pc.slider->setTextValueSuffix(def.unit.empty() ? "" : (" " + juce::String(def.unit)));
        pc.slider->setScrollWheelEnabled(true); pc.slider->setDoubleClickReturnValue(true, def.defaultValue);
        std::string id = def.id; auto* slider = pc.slider.get();
        pc.slider->onValueChange = [this, id, slider] { chain_.setParameter(stage_, id, (float)slider->getValue()); };
        pc.label = std::make_unique<juce::Label>(); pc.label->setText(juce::String(def.name) + (def.unit.empty() ? "" : (" (" + juce::String(def.unit) + ")")), juce::dontSendNotification); pc.label->setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(*pc.slider); addAndMakeVisible(*pc.label); params_.push_back(std::move(pc));
    }
}

void ModulePanel::refreshFromChain()
{
    auto* m = chain_.module(stage_); if (m == nullptr) return;
    enableButton_.setToggleState(chain_.isStageEnabled(stage_), juce::dontSendNotification);
    for (auto& pc : params_) if (pc.slider != nullptr) pc.slider->setValue(m->getParameter(pc.id, pc.slider->getValue()), juce::dontSendNotification);
}

void ModulePanel::setGainReductionDb(float db) { grLabel_.setText("GR: " + juce::String(db, 1) + " dB", juce::dontSendNotification); }

void ModulePanel::paint(juce::Graphics& g) { auto r = getLocalBounds(); g.setColour(findColour(juce::ResizableWindow::backgroundColourId).contrasting(0.06f)); g.fillRoundedRectangle(r.toFloat().reduced(2.0f), 4.0f); }

void ModulePanel::resized()
{
    auto r = getLocalBounds().reduced(6);
    auto top = r.removeFromTop(24);
    titleLabel_.setBounds(top.removeFromLeft(140)); grLabel_.setBounds(top.removeFromRight(100)); enableButton_.setBounds(top.removeFromLeft(100)); resetButton_.setBounds(top.removeFromLeft(70));
    r.removeFromTop(4); const int rowH = 24;
    for (auto& pc : params_) { auto row = r.removeFromTop(rowH); pc.label->setBounds(row.removeFromLeft(150)); pc.slider->setBounds(row); r.removeFromTop(2); }
}

MainComponent::MainComponent()
{
    setOpaque(true); populateChain();

    addAndMakeVisible(typeBox_); addAndMakeVisible(inputBox_); addAndMakeVisible(outputBox_); addAndMakeVisible(bufferBox_);
    addAndMakeVisible(monitoringButton_); addAndMakeVisible(muteButton_); addAndMakeVisible(bypassButton_);
    monitoringButton_.setToggleState(false, juce::dontSendNotification); muteButton_.setToggleState(true, juce::dontSendNotification); bypassButton_.setToggleState(false, juce::dontSendNotification);
    monitoringButton_.onClick = [this] { applyControls(); }; muteButton_.onClick = [this] { applyControls(); }; bypassButton_.onClick = [this] { applyControls(); };

    masterGainSlider_.setRange(0.0, 4.0, 0.001); masterGainSlider_.setValue(1.0, juce::dontSendNotification); masterGainSlider_.setSliderStyle(juce::Slider::LinearHorizontal); masterGainSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    masterGainSlider_.onValueChange = [this] { engine_.setMasterGain((float)masterGainSlider_.getValue()); };
    addAndMakeVisible(masterGainSlider_); addAndMakeVisible(masterGainLabel_); masterGainLabel_.setText("Master gain", juce::dontSendNotification);

    addAndMakeVisible(refreshButton_); addAndMakeVisible(startButton_); addAndMakeVisible(stopButton_);
    refreshButton_.onClick = [this] { refreshDevices(); }; startButton_.onClick = [this] { startAudio(); }; stopButton_.onClick = [this] { stopAudio(); };

    statusLabel_.setJustificationType(juce::Justification::topLeft); diagLabel_.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(statusLabel_); addAndMakeVisible(diagLabel_); addAndMakeVisible(inputMeterLabel_); addAndMakeVisible(outputMeterLabel_); addAndMakeVisible(feedbackLabel_);
    feedbackLabel_.setText("Warning: use headphones when monitoring to avoid acoustic feedback. Monitoring off + muted by default.", juce::dontSendNotification); feedbackLabel_.setColour(juce::Label::textColourId, juce::Colours::orange);
    inputMeterLabel_.setText("Input: -inf dB", juce::dontSendNotification); outputMeterLabel_.setText("Output: -inf dB", juce::dontSendNotification); statusLabel_.setText("Status: idle", juce::dontSendNotification);

    addAndMakeVisible(presetBox_); addAndMakeVisible(applyPresetButton_); addAndMakeVisible(savePresetButton_); addAndMakeVisible(loadPresetButton_); addAndMakeVisible(neutralButton_); addAndMakeVisible(voiceButton_);
    applyPresetButton_.onClick = [this] { int sel = presetBox_.getSelectedId(); if (sel == 1) applyPresetJson(presets::PresetService::neutralPresetJson()); else if (sel == 2) applyPresetJson(presets::PresetService::conservativeVoicePresetJson()); };
    neutralButton_.onClick = [this] { applyPresetJson(presets::PresetService::neutralPresetJson()); };
    voiceButton_.onClick = [this] { applyPresetJson(presets::PresetService::conservativeVoicePresetJson()); };
    savePresetButton_.onClick = [this] { auto fc = std::make_shared<juce::FileChooser>("Save preset", juce::File(), "*.json"); fc->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles, [this, fc](const juce::FileChooser& f) { presetService_.saveToFile("User", engine_.dsp(), f.getResult()); }); };
    loadPresetButton_.onClick = [this] { auto fc = std::make_shared<juce::FileChooser>("Load preset", juce::File(), "*.json"); fc->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, fc](const juce::FileChooser& f) { if (presetService_.loadFromFile(engine_.dsp(), f.getResult())) refreshModules(); }); };

    engine_.setMonitoringEnabled(false); engine_.setMasterMute(true); engine_.setGlobalBypass(false); engine_.setMasterGain(1.0f);

    refreshDevices(); applyControls(); refreshModules(); refreshPresetList(); startTimerHz(kMeterRefreshHz);
}

MainComponent::~MainComponent() { stopTimer(); stopAudio(); service_.close(); }

void MainComponent::populateChain()
{
    using namespace dsp; auto& chain = engine_.dsp();
    chain.prepare({48000.0, AudioEngine::kMaxChunk, 1});
    chain.setModule(DspProcessor::Stage::HPF, std::make_unique<HighPassFilter>());
    chain.setModule(DspProcessor::Stage::Expander, std::make_unique<DownwardExpander>());
    chain.setModule(DspProcessor::Stage::DeEsser, std::make_unique<DeEsser>());
    chain.setModule(DspProcessor::Stage::EQ, std::make_unique<ParametricEQ>());
    chain.setModule(DspProcessor::Stage::Compressor, std::make_unique<Compressor>());
    chain.setModule(DspProcessor::Stage::Limiter, std::make_unique<Limiter>());
    chain.reset();
}

void MainComponent::refreshModules()
{
    modules_.clear();
    for (int s = 0; s < dsp::DspProcessor::kNumStages; ++s) { auto panel = std::make_unique<ModulePanel>(engine_.dsp(), static_cast<dsp::DspProcessor::Stage>(s), kStageNames[s]); addAndMakeVisible(*panel); modules_.push_back(std::move(panel)); }
    resized();
}

void MainComponent::refreshPresetList() { presetBox_.clear(juce::dontSendNotification); presetBox_.addItem("Neutral", 1); presetBox_.addItem("Conservative voice", 2); }

void MainComponent::applyPresetJson(const juce::String& json) { if (presetService_.applyPreset(engine_.dsp(), json)) refreshModules(); }

void MainComponent::applyControls() { engine_.setMonitoringEnabled(monitoringButton_.getToggleState()); engine_.setMasterMute(muteButton_.getToggleState()); engine_.setGlobalBypass(bypassButton_.getToggleState()); }

void MainComponent::refreshDevices()
{
    const auto curType = typeBox_.getText();
    typeBox_.clear(juce::dontSendNotification); int id = 1; for (const auto& t : service_.getAvailableDeviceTypes()) typeBox_.addItem(t, id++);
    if (curType.isNotEmpty()) typeBox_.setText(curType, juce::dontSendNotification); if (typeBox_.getSelectedId() == 0 && typeBox_.getNumItems() > 0) typeBox_.setSelectedId(1, juce::dontSendNotification);
    const juce::String type = typeBox_.getText();
    inputBox_.clear(juce::dontSendNotification); id = 1; inputBox_.addItem("(none)", id++); for (const auto& n : service_.getAvailableInputDevices(type.toStdString())) inputBox_.addItem(n, id++); inputBox_.setSelectedId(1, juce::dontSendNotification);
    outputBox_.clear(juce::dontSendNotification); id = 1; outputBox_.addItem("(none)", id++); for (const auto& n : service_.getAvailableOutputDevices(type.toStdString())) outputBox_.addItem(n, id++); outputBox_.setSelectedId(1, juce::dontSendNotification);
    bufferBox_.clear(juce::dontSendNotification); id = 1; auto sizes = service_.getAvailableBufferSizes();
    static const int kSuggested[4] = {32, 64, 128, 256};
    if (sizes.empty()) { for (int s : kSuggested) bufferBox_.addItem(juce::String(s), id++); }
    else { for (int s : kSuggested) if (std::find(sizes.begin(), sizes.end(), s) != sizes.end()) bufferBox_.addItem(juce::String(s), id++); if (bufferBox_.getNumItems() == 0) for (int s : sizes) bufferBox_.addItem(juce::String(s), id++); }
    bufferBox_.setText(juce::String(AudioDeviceService::kSuggestedBufferSize), juce::dontSendNotification);
}

void MainComponent::startAudio()
{
    stopAudio(); DeviceSelection sel; sel.typeName = typeBox_.getText().toStdString();
    const juce::String in = inputBox_.getText(); const juce::String out = outputBox_.getText();
    sel.inputDeviceName = (in == "(none)") ? std::string() : in.toStdString(); sel.outputDeviceName = (out == "(none)") ? std::string() : out.toStdString();
    const int buf = bufferBox_.getText().getIntValue(); sel.bufferSizeSamples = buf > 0 ? buf : AudioDeviceService::kSuggestedBufferSize; sel.sampleRate = 0.0;
    applyControls();
    if (service_.openAndStart(sel, &engine_)) statusLabel_.setText("Status: running", juce::dontSendNotification);
    else statusLabel_.setText("Status: could not start - " + service_.lastError(), juce::dontSendNotification);
}

void MainComponent::stopAudio() { service_.removeAudioCallback(&engine_); service_.stop(); statusLabel_.setText("Status: stopped", juce::dontSendNotification); }

void MainComponent::timerCallback()
{
    const auto inMet = engine_.inputMeter(); const auto outMet = engine_.outputMeter();
    const auto d = engine_.diagnostics(); const auto svc = service_.diagnostics();
    inputMeterLabel_.setText("Input: " + fmtDb(inMet.peak) + " / " + fmtDb(inMet.rms) + " RMS", juce::dontSendNotification);
    outputMeterLabel_.setText("Output: " + fmtDb(outMet.peak) + " / " + fmtDb(outMet.rms) + " RMS", juce::dontSendNotification);

    juce::String diag;
    diag << "backend=" << svc.backend << "  device=" << svc.deviceName;
    diag << "  rate=" << juce::String(svc.sampleRate, 1) << " Hz  block=" << juce::String(svc.bufferSizeSamples);
    diag << "  inCh=" << juce::String(svc.numInputChannels) << "  outCh=" << juce::String(svc.numOutputChannels);
    diag << "  cb=" << juce::String(d.callbackCount) << "  err=" << juce::String(d.audioDeviceErrorCount);
    diag << "  us=" << juce::String(d.lastCallbackDurationUs, 1) << "/" << juce::String(d.maxCallbackDurationUs, 1);
    diag << "  monitoring=" << (engine_.isMonitoringEnabled() ? "on" : "off") << "  muted=" << (engine_.isMasterMute() ? "yes" : "no");
    if (!svc.lastError.empty()) diag << "\nerror: " << svc.lastError;
    diagLabel_.setText(diag, juce::dontSendNotification);

    for (auto& mp : modules_) { auto stage = mp->stage(); float gr = 0.0f; if (auto* m = engine_.dsp().module(stage)) gr = m->gainReductionDb(); mp->setGainReductionDb(gr); }
}

void MainComponent::paint(juce::Graphics& g) { g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId)); }

void MainComponent::resized()
{
    auto r = getLocalBounds().reduced(8); const int rowH = 24; const int gap = 4;
    auto topBar = r.removeFromTop(rowH * 7 + gap * 6); r.removeFromTop(gap);

    auto presetRow = r.removeFromTop(rowH); presetBox_.setBounds(presetRow.removeFromLeft(200)); applyPresetButton_.setBounds(presetRow.removeFromLeft(70)); neutralButton_.setBounds(presetRow.removeFromLeft(100)); voiceButton_.setBounds(presetRow.removeFromLeft(140)); savePresetButton_.setBounds(presetRow.removeFromLeft(90)); loadPresetButton_.setBounds(presetRow.removeFromLeft(90)); r.removeFromTop(gap);
    inputMeterLabel_.setBounds(r.removeFromTop(rowH)); outputMeterLabel_.setBounds(r.removeFromTop(rowH)); r.removeFromTop(gap);
    statusLabel_.setBounds(r.removeFromTop(rowH)); feedbackLabel_.setBounds(r.removeFromTop(rowH)); r.removeFromTop(gap);

    const int deviceW = 340; auto dev = r.removeFromLeft(deviceW);
    dev.removeFromTop(rowH * 7 + gap * 7);
    typeBox_.setBounds(topBar.removeFromTop(rowH).removeFromLeft(deviceW)); topBar.removeFromTop(gap);
    inputBox_.setBounds(topBar.removeFromTop(rowH).removeFromLeft(deviceW)); topBar.removeFromTop(gap);
    outputBox_.setBounds(topBar.removeFromTop(rowH).removeFromLeft(deviceW)); topBar.removeFromTop(gap);
    bufferBox_.setBounds(topBar.removeFromTop(rowH).removeFromLeft(deviceW)); topBar.removeFromTop(gap);
    auto b5 = topBar.removeFromTop(rowH); refreshButton_.setBounds(b5.removeFromLeft(90)); startButton_.setBounds(b5.removeFromLeft(70)); stopButton_.setBounds(b5.removeFromLeft(70)); topBar.removeFromTop(gap);
    auto b6 = topBar.removeFromTop(rowH); monitoringButton_.setBounds(b6.removeFromLeft(180)); muteButton_.setBounds(b6.removeFromLeft(120)); bypassButton_.setBounds(b6.removeFromLeft(120)); topBar.removeFromTop(gap);
    auto b7 = topBar.removeFromTop(rowH); masterGainLabel_.setBounds(b7.removeFromLeft(100)); masterGainSlider_.setBounds(b7.removeFromLeft(deviceW));
    diagLabel_.setBounds(dev);

    r.removeFromLeft(8); const int n = (int)modules_.size();
    if (n > 0) { const int panelW = r.getWidth() / 2; const int panelH = std::max(120, (r.getHeight() - (n / 2) * gap) / ((n + 1) / 2)); for (int i = 0; i < n; ++i) { int col = i % 2; int row = i / 2; modules_[(size_t)i]->setBounds(r.getX() + col * panelW, r.getY() + row * (panelH + gap), panelW - 4, panelH); } }
}

} 
