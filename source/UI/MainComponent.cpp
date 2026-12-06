#include "MainComponent.h"

#include <algorithm>
#include <cmath>

#include "DSP/Compressor.h"
#include "DSP/DeEsser.h"
#include "DSP/DownwardExpander.h"
#include "DSP/HighPassFilter.h"
#include "DSP/Limiter.h"
#include "DSP/ParametricEQ.h"

#include "Audio/VirtualMicRouter.h"

namespace radiomic
{

namespace
{
constexpr int kMeterRefreshHz = 25;
constexpr int kRowH = 24;
constexpr int kGap = 4;
constexpr int kParamRowH = 24;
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
    addAndMakeVisible(titleLabel_);
    titleLabel_.setText(title_, juce::dontSendNotification);
    titleLabel_.setFont(juce::FontOptions(16.0f));
    titleLabel_.setJustificationType(juce::Justification::centredLeft);

    addAndMakeVisible(enableButton_);
    enableButton_.setToggleState(chain_.isStageEnabled(stage_), juce::dontSendNotification);
    enableButton_.onClick = [this] { if (beforeChange) beforeChange(); chain_.setStageEnabled(stage_, enableButton_.getToggleState()); };

    addAndMakeVisible(resetButton_);
    resetButton_.onClick = [this] { if (beforeChange) beforeChange(); if (auto* m = chain_.module(stage_)) { m->reset(); refreshFromChain(); } };

    addAndMakeVisible(grLabel_);
    grLabel_.setJustificationType(juce::Justification::centredRight);
    grLabel_.setText("GR: 0.0 dB", juce::dontSendNotification);

    buildControls();
}

void ModulePanel::buildControls()
{
    params_.clear();
    auto* m = chain_.module(stage_);
    if (m == nullptr) return;

    for (const auto& def : m->parameters())
    {
        ParamControl pc;
        pc.id = def.id;
        pc.name = def.name;
        pc.unit = def.unit;

        pc.slider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        pc.slider->setRange(def.minValue, def.maxValue, def.step > 0.0f ? def.step : 0.0);
        pc.slider->setValue(m->getParameter(def.id, def.defaultValue), juce::dontSendNotification);
        if (def.skew > 0.0f && def.skew != 1.0f) pc.slider->setSkewFactor(def.skew);
        pc.slider->setTextValueSuffix(def.unit.empty() ? "" : (" " + juce::String(def.unit)));
        pc.slider->setScrollWheelEnabled(true);
        pc.slider->setDoubleClickReturnValue(true, def.defaultValue);

        std::string id = def.id;
        auto* slider = pc.slider.get();
        pc.slider->onDragStart = [this] { if (beforeChange) beforeChange(); };
        pc.slider->onValueChange = [this, id, slider] { chain_.setParameter(stage_, id, static_cast<float>(slider->getValue())); repaint(); };

        pc.label = std::make_unique<juce::Label>();
        pc.label->setText(juce::String(def.name) + (def.unit.empty() ? "" : (" (" + juce::String(def.unit) + ")")), juce::dontSendNotification);
        pc.label->setJustificationType(juce::Justification::centredLeft);

        addAndMakeVisible(*pc.slider);
        addAndMakeVisible(*pc.label);
        params_.push_back(std::move(pc));
    }
}

void ModulePanel::refreshFromChain()
{
    auto* m = chain_.module(stage_);
    if (m == nullptr) return;
    enableButton_.setToggleState(chain_.isStageEnabled(stage_), juce::dontSendNotification);
    for (auto& pc : params_)
        if (pc.slider != nullptr)
            pc.slider->setValue(m->getParameter(pc.id, pc.slider->getValue()), juce::dontSendNotification);
}

void ModulePanel::setGainReductionDb(float db)
{
    grLabel_.setText("GR: " + juce::String(db, 1) + " dB", juce::dontSendNotification);
}

int ModulePanel::preferredHeight() const noexcept
{
    const int curve = stage_ == dsp::DspProcessor::Stage::EQ ? 110 : 0;
    return 12 + 24 + 4 + static_cast<int>(params_.size()) * (kParamRowH + 2) + curve;
}

void ModulePanel::paint(juce::Graphics& g)
{
    g.setColour(findColour(juce::ResizableWindow::backgroundColourId).contrasting(0.06f));
    g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2.0f), 4.0f);

    if (stage_ != dsp::DspProcessor::Stage::EQ || curveArea_.isEmpty())
        return;

    const auto* eq = dynamic_cast<const dsp::ParametricEQ*>(chain_.module(stage_));
    if (eq == nullptr)
        return;

    auto area = curveArea_.toFloat();
    g.setColour(findColour(juce::ResizableWindow::backgroundColourId).contrasting(0.12f));
    g.fillRoundedRectangle(area, 3.0f);

    g.setColour(findColour(juce::ResizableWindow::backgroundColourId).contrasting(0.25f));
    for (double f : {100.0, 1000.0, 10000.0})
    {
        const float x = area.getX() + area.getWidth() * static_cast<float>(std::log10(f / 20.0) / std::log10(1000.0));
        g.drawVerticalLine(static_cast<int>(x), area.getY() + 2.0f, area.getBottom() - 2.0f);
    }
    g.drawHorizontalLine(static_cast<int>(area.getCentreY()), area.getX() + 2.0f, area.getRight() - 2.0f);

    juce::Path curve;
    bool started = false;
    for (int px = 0; px < static_cast<int>(area.getWidth()); ++px)
    {
        const double f = 20.0 * std::pow(1000.0, px / double(std::max(1.0, area.getWidth() - 1.0)));
        const double db = std::clamp(static_cast<double>(eq->magnitudeResponseDb(f)), -24.0, 24.0);
        const float y = area.getCentreY() - static_cast<float>(db / 24.0) * (area.getHeight() * 0.5f - 3.0f);
        const juce::Point<float> pt(area.getX() + static_cast<float>(px), y);
        if (!started) { curve.startNewSubPath(pt); started = true; }
        else curve.lineTo(pt);
    }
    g.setColour(juce::Colours::lightgreen);
    g.strokePath(curve, juce::PathStrokeType(1.5f));
}

void ModulePanel::resized()
{
    auto r = getLocalBounds().reduced(6);
    auto top = r.removeFromTop(24);
    titleLabel_.setBounds(top.removeFromLeft(140));
    grLabel_.setBounds(top.removeFromRight(100));
    enableButton_.setBounds(top.removeFromLeft(100));
    resetButton_.setBounds(top.removeFromLeft(70));
    r.removeFromTop(4);
    for (auto& pc : params_)
    {
        auto row = r.removeFromTop(kParamRowH);
        pc.label->setBounds(row.removeFromLeft(150));
        pc.slider->setBounds(row);
        r.removeFromTop(2);
    }
    curveArea_ = stage_ == dsp::DspProcessor::Stage::EQ ? r.reduced(2) : juce::Rectangle<int>();
}

MainComponent::MainComponent()
{
    setOpaque(true);
    setWantsKeyboardFocus(true);
    populateChain();

    addAndMakeVisible(monitorBanner_);
    monitorBanner_.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    monitorBanner_.setJustificationType(juce::Justification::centredLeft);

    addAndMakeVisible(typeBox_); addAndMakeVisible(inputBox_); addAndMakeVisible(outputBox_); addAndMakeVisible(inputChannelBox_); addAndMakeVisible(bufferBox_);
    typeBox_.setTextWhenNothingSelected("Backend");
    inputBox_.setTextWhenNothingSelected("Input microphone");
    outputBox_.setTextWhenNothingSelected("Output device");
    inputChannelBox_.setTextWhenNothingSelected("Input channel");
    bufferBox_.setTextWhenNothingSelected("Buffer");

    addAndMakeVisible(monitoringButton_); addAndMakeVisible(muteButton_); addAndMakeVisible(bypassButton_);
    monitoringButton_.setToggleState(false, juce::dontSendNotification);
    muteButton_.setToggleState(true, juce::dontSendNotification);
    bypassButton_.setToggleState(false, juce::dontSendNotification);
    monitoringButton_.onClick = [this] { applyControls(); };
    muteButton_.onClick = [this] { applyControls(); };
    bypassButton_.onClick = [this] { applyControls(); };

    addAndMakeVisible(virtualMicButton_);
    virtualMicButton_.setToggleState(false, juce::dontSendNotification);
    virtualMicButton_.onClick = [this] { updateVirtualMicHint(); };
    outputBox_.onChange = [this] { updateVirtualMicHint(); };

    addAndMakeVisible(virtualMicHint_);
    virtualMicHint_.setJustificationType(juce::Justification::centredLeft);
    virtualMicHint_.setColour(juce::Label::textColourId, juce::Colours::lightblue);

    masterGainSlider_.setRange(0.0, 4.0, 0.001);
    masterGainSlider_.setValue(1.0, juce::dontSendNotification);
    masterGainSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    masterGainSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    masterGainSlider_.onValueChange = [this] { engine_.setMasterGain(static_cast<float>(masterGainSlider_.getValue())); };
    addAndMakeVisible(masterGainSlider_);
    addAndMakeVisible(masterGainLabel_);
    masterGainLabel_.setText("Master gain", juce::dontSendNotification);

    addAndMakeVisible(refreshButton_); addAndMakeVisible(startButton_); addAndMakeVisible(stopButton_);
    refreshButton_.onClick = [this] { refreshDevices(); };
    startButton_.onClick = [this] { startAudio(); };
    stopButton_.onClick = [this] { stopAudio(); };

    statusLabel_.setJustificationType(juce::Justification::topLeft);
    diagLabel_.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(statusLabel_); addAndMakeVisible(diagLabel_); addAndMakeVisible(inputMeterLabel_); addAndMakeVisible(outputMeterLabel_); addAndMakeVisible(feedbackLabel_);
    feedbackLabel_.setText("Use headphones when monitoring to avoid acoustic feedback.", juce::dontSendNotification);
    feedbackLabel_.setColour(juce::Label::textColourId, juce::Colours::orange);
    inputMeterLabel_.setText("Input: -inf dB", juce::dontSendNotification);
    outputMeterLabel_.setText("Output: -inf dB", juce::dontSendNotification);
    statusLabel_.setText("Status: idle", juce::dontSendNotification);

    addAndMakeVisible(presetBox_); addAndMakeVisible(applyPresetButton_); addAndMakeVisible(savePresetButton_); addAndMakeVisible(loadPresetButton_); addAndMakeVisible(deletePresetButton_); addAndMakeVisible(neutralButton_); addAndMakeVisible(voiceButton_);
    applyPresetButton_.onClick = [this]
    {
        pushUndo();
        const int sel = presetBox_.getSelectedId();
        if (sel == 1) applyPresetJson(presets::PresetService::neutralPresetJson());
        else if (sel == 2) applyPresetJson(presets::PresetService::conservativeVoicePresetJson());
        else if (sel > 2 && sel - 3 < static_cast<int>(savedPresets_.size()))
            if (presetService_.loadFromFile(engine_.dsp(), savedPresets_[static_cast<size_t>(sel - 3)])) refreshModules();
    };
    neutralButton_.onClick = [this] { pushUndo(); applyPresetJson(presets::PresetService::neutralPresetJson()); };
    voiceButton_.onClick = [this] { pushUndo(); applyPresetJson(presets::PresetService::conservativeVoicePresetJson()); };
    deletePresetButton_.onClick = [this]
    {
        const int sel = presetBox_.getSelectedId();
        if (sel > 2 && sel - 3 < static_cast<int>(savedPresets_.size()))
        {
            savedPresets_[static_cast<size_t>(sel - 3)].deleteFile();
            refreshPresetList();
        }
    };
    savePresetButton_.onClick = [this]
    {
        auto fc = std::make_shared<juce::FileChooser>("Save preset", juce::File(), "*.json");
        fc->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                        [this, fc](const juce::FileChooser& f) { if (presetService_.saveToFile("User", engine_.dsp(), f.getResult())) refreshPresetList(); });
    };
    loadPresetButton_.onClick = [this]
    {
        auto fc = std::make_shared<juce::FileChooser>("Load preset", juce::File(), "*.json");
        fc->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                        [this, fc](const juce::FileChooser& f) { if (presetService_.loadFromFile(engine_.dsp(), f.getResult())) refreshModules(); });
    };

    inputChannelBox_.onChange = [this]
    {
        if (service_.isRunning())
        {
            startAudio();
        }
    };

    engine_.setMonitoringEnabled(false);
    engine_.setMasterMute(true);
    engine_.setGlobalBypass(false);
    engine_.setMasterGain(1.0f);

    addAndMakeVisible(modulesViewport_);
    modulesViewport_.setViewedComponent(&modulesContainer_, false);
    modulesViewport_.setScrollBarsShown(true, false);

    refreshDevices();
    applyControls();
    updateVirtualMicHint();
    refreshModules();
    refreshPresetList();
    startTimerHz(kMeterRefreshHz);
}

MainComponent::~MainComponent()
{
    stopTimer();
    stopAudio();
    service_.close();
}

void MainComponent::populateChain()
{
    using namespace dsp;
    auto& chain = engine_.dsp();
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
    for (int s = 0; s < dsp::DspProcessor::kNumStages; ++s)
    {
        auto panel = std::make_unique<ModulePanel>(engine_.dsp(), static_cast<dsp::DspProcessor::Stage>(s), kStageNames[s]);
        panel->beforeChange = [this] { pushUndo(); };
        modulesContainer_.addAndMakeVisible(*panel);
        modules_.push_back(std::move(panel));
    }

    int totalHeight = 0;
    for (auto& mp : modules_) totalHeight += mp->preferredHeight() + kGap;
    modulesContainer_.setSize(std::max(1, modulesViewport_.getMaximumVisibleWidth()), std::max(1, totalHeight));
    resized();
}

juce::File MainComponent::presetDirectory()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("OnAir").getChildFile("Presets");
    dir.createDirectory();
    return dir;
}

void MainComponent::refreshPresetList()
{
    const int previous = presetBox_.getSelectedId();
    presetBox_.clear(juce::dontSendNotification);
    presetBox_.addItem("Neutral", 1);
    presetBox_.addItem("Conservative voice", 2);
    savedPresets_.clear();
    int id = 3;
    for (const auto& file : presetDirectory().findChildFiles(juce::File::findFiles, false, "*.json"))
    {
        savedPresets_.push_back(file);
        presetBox_.addItem(file.getFileNameWithoutExtension(), id++);
    }
    presetBox_.setSelectedId(previous > 0 && previous <= presetBox_.getNumItems() ? previous : 1, juce::dontSendNotification);
}

void MainComponent::pushUndo()
{
    undoStack_.push_back(engine_.dsp().saveState());
    if (undoStack_.size() > 50)
        undoStack_.erase(undoStack_.begin());
}

void MainComponent::undo()
{
    if (undoStack_.empty())
        return;
    const juce::String state = undoStack_.back();
    undoStack_.pop_back();
    if (engine_.dsp().loadState(state))
        refreshModules();
}

bool MainComponent::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress(static_cast<int>('z'), juce::ModifierKeys::ctrlModifier, 0))
    {
        undo();
        return true;
    }
    return false;
}

void MainComponent::applyPresetJson(const juce::String& json)
{
    if (presetService_.applyPreset(engine_.dsp(), json)) refreshModules();
}

void MainComponent::applyControls()
{
    engine_.setMonitoringEnabled(monitoringButton_.getToggleState());
    engine_.setMasterMute(muteButton_.getToggleState());
    engine_.setGlobalBypass(bypassButton_.getToggleState());
    updateMonitorBanner();
}

void MainComponent::updateVirtualMicHint()
{
    virtualMicHint_.setText(juce::String(virtualmic::hintFor(virtualMicButton_.getToggleState(), outputBox_.getText().toStdString())), juce::dontSendNotification);
}

void MainComponent::updateMonitorBanner()
{
    const bool monitoring = engine_.isMonitoringEnabled();
    const bool muted = engine_.isMasterMute();

    if (!monitoring)
    {
        monitorBanner_.setText("MONITORING OFF - enable 'Monitor output' to hear processed audio (input meter works now)", juce::dontSendNotification);
        monitorBanner_.setColour(juce::Label::textColourId, juce::Colours::orange);
    }
    else if (muted)
    {
        monitorBanner_.setText("MUTED - turn off 'Master mute' to hear processed audio", juce::dontSendNotification);
        monitorBanner_.setColour(juce::Label::textColourId, juce::Colours::orange);
    }
    else
    {
        monitorBanner_.setText("MONITORING ON - use headphones to avoid feedback", juce::dontSendNotification);
        monitorBanner_.setColour(juce::Label::textColourId, juce::Colours::lightgreen);
    }
}

void MainComponent::refreshDevices()
{
    const auto curType = typeBox_.getText();
    typeBox_.clear(juce::dontSendNotification);
    int id = 1;
    for (const auto& t : service_.getAvailableDeviceTypes()) typeBox_.addItem(t, id++);
    if (curType.isNotEmpty()) typeBox_.setText(curType, juce::dontSendNotification);
    if (typeBox_.getSelectedId() == 0 && typeBox_.getNumItems() > 0) typeBox_.setSelectedId(1, juce::dontSendNotification);
    const juce::String type = typeBox_.getText();

    inputBox_.clear(juce::dontSendNotification);
    id = 1;
    inputBox_.addItem("(none)", id++);
    for (const auto& n : service_.getAvailableInputDevices(type.toStdString())) inputBox_.addItem(n, id++);
    inputBox_.setSelectedId(1, juce::dontSendNotification);

    outputBox_.clear(juce::dontSendNotification);
    id = 1;
    outputBox_.addItem("(none)", id++);
    for (const auto& n : service_.getAvailableOutputDevices(type.toStdString())) outputBox_.addItem(n, id++);
    outputBox_.setSelectedId(1, juce::dontSendNotification);

    bufferBox_.clear(juce::dontSendNotification);
    id = 1;
    const auto sizes = service_.getAvailableBufferSizes();
    static const int kSuggested[4] = {32, 64, 128, 256};
    if (sizes.empty())
    {
        for (int s : kSuggested) bufferBox_.addItem(juce::String(s), id++);
    }
    else
    {
        for (int s : kSuggested) if (std::find(sizes.begin(), sizes.end(), s) != sizes.end()) bufferBox_.addItem(juce::String(s), id++);
        if (bufferBox_.getNumItems() == 0) for (int s : sizes) bufferBox_.addItem(juce::String(s), id++);
    }
    bufferBox_.setText(juce::String(AudioDeviceService::kSuggestedBufferSize), juce::dontSendNotification);

    refreshChannelList();
    updateVirtualMicHint();
}

void MainComponent::refreshChannelList()
{
    const int previous = inputChannelBox_.getSelectedId();
    inputChannelBox_.clear(juce::dontSendNotification);
    inputChannelBox_.addItem("(default)", 1);
    int id = 2;
    for (const auto& name : service_.getInputChannelNames()) inputChannelBox_.addItem(name, id++);
    inputChannelBox_.setSelectedId(previous > 0 && previous <= inputChannelBox_.getNumItems() ? previous : 1, juce::dontSendNotification);
}

void MainComponent::startAudio()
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
    sel.sampleRate = 0.0;

    const int channelId = inputChannelBox_.getSelectedId();
    sel.useDefaultInputChannels = channelId <= 1;
    sel.inputChannel = channelId > 1 ? channelId - 2 : -1;

    applyControls();

    if (service_.openAndStart(sel, &engine_))
    {
        juce::String status = "Status: running";
        if (virtualMicButton_.getToggleState() && !virtualmic::isLikelyVirtualCable(out.toStdString()))
            status += " (warning: output is not a virtual cable)";
        statusLabel_.setText(status, juce::dontSendNotification);
        refreshChannelList();
        updateVirtualMicHint();
    }
    else
    {
        statusLabel_.setText("Status: could not start - " + service_.lastError(), juce::dontSendNotification);
    }
}

void MainComponent::stopAudio()
{
    service_.removeAudioCallback(&engine_);
    service_.stop();
    statusLabel_.setText("Status: stopped", juce::dontSendNotification);
}

void MainComponent::timerCallback()
{
    const auto inMet = engine_.inputMeter();
    const auto outMet = engine_.outputMeter();
    const auto d = engine_.diagnostics();
    const auto svc = service_.diagnostics();

    inputMeterLabel_.setText("Input: " + fmtDb(inMet.peak) + " peak / " + fmtDb(inMet.rms) + " RMS", juce::dontSendNotification);
    outputMeterLabel_.setText("Output: " + fmtDb(outMet.peak) + " peak / " + fmtDb(outMet.rms) + " RMS", juce::dontSendNotification);

    juce::String diag;
    diag << "backend=" << svc.backend << "  device=" << svc.deviceName;
    diag << "  rate=" << juce::String(svc.sampleRate, 1) << " Hz  block=" << juce::String(svc.bufferSizeSamples);
    if (svc.sampleRate > 0.0) diag << " (" << juce::String(1000.0 * svc.bufferSizeSamples / svc.sampleRate, 2) << " ms/buffer)";
    diag << "  inCh=" << juce::String(svc.numInputChannels) << "  outCh=" << juce::String(svc.numOutputChannels);
    diag << "  latency in/out/total=" << juce::String(svc.inputLatencyMs, 2) << "/" << juce::String(svc.outputLatencyMs, 2) << "/" << juce::String(svc.roundTripLatencyMs, 2) << " ms";
    diag << "  cb=" << juce::String(d.callbackCount) << "  err=" << juce::String(d.audioDeviceErrorCount);
    diag << "  us=" << juce::String(d.lastCallbackDurationUs, 1) << "/" << juce::String(d.maxCallbackDurationUs, 1);
    diag << "  dspLatency=" << juce::String(d.dspLatencySamples) << " samples";
    diag << "  monitoring=" << (engine_.isMonitoringEnabled() ? "on" : "off") << "  muted=" << (engine_.isMasterMute() ? "yes" : "no");
    if (!svc.lastError.empty()) diag << "\nerror: " << svc.lastError;
    diagLabel_.setText(diag, juce::dontSendNotification);

    updateMonitorBanner();

    for (auto& mp : modules_)
    {
        float gr = 0.0f;
        if (auto* m = engine_.dsp().module(mp->stage())) gr = m->gainReductionDb();
        mp->setGainReductionDb(gr);
    }
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void MainComponent::resized()
{
    auto r = getLocalBounds().reduced(8);

    monitorBanner_.setBounds(r.removeFromTop(28));
    r.removeFromTop(kGap);

    auto presetRow = r.removeFromTop(kRowH);
    presetBox_.setBounds(presetRow.removeFromLeft(200)); presetRow.removeFromLeft(kGap);
    applyPresetButton_.setBounds(presetRow.removeFromLeft(70)); presetRow.removeFromLeft(kGap);
    neutralButton_.setBounds(presetRow.removeFromLeft(100)); presetRow.removeFromLeft(kGap);
    voiceButton_.setBounds(presetRow.removeFromLeft(140)); presetRow.removeFromLeft(kGap);
    savePresetButton_.setBounds(presetRow.removeFromLeft(90)); presetRow.removeFromLeft(kGap);
    loadPresetButton_.setBounds(presetRow.removeFromLeft(90));
    r.removeFromTop(kGap);

    auto metersRow = r.removeFromTop(kRowH);
    inputMeterLabel_.setBounds(metersRow.removeFromLeft(metersRow.getWidth() / 2));
    outputMeterLabel_.setBounds(metersRow);
    r.removeFromTop(kGap);

    auto statusRow = r.removeFromTop(kRowH);
    statusLabel_.setBounds(statusRow.removeFromLeft(statusRow.getWidth() / 2));
    feedbackLabel_.setBounds(statusRow);
    r.removeFromTop(kGap);

    virtualMicHint_.setBounds(r.removeFromTop(kRowH));
    r.removeFromTop(kGap);

    auto dev = r.removeFromLeft(360);
    r.removeFromLeft(8);

    auto devRow = [&dev](juce::Component& c) { c.setBounds(dev.removeFromTop(kRowH)); dev.removeFromTop(kGap); };
    devRow(typeBox_);
    devRow(inputBox_);
    devRow(outputBox_);
    devRow(inputChannelBox_);
    devRow(bufferBox_);

    auto buttonsRow = dev.removeFromTop(kRowH);
    refreshButton_.setBounds(buttonsRow.removeFromLeft(90)); buttonsRow.removeFromLeft(kGap);
    startButton_.setBounds(buttonsRow.removeFromLeft(70)); buttonsRow.removeFromLeft(kGap);
    stopButton_.setBounds(buttonsRow.removeFromLeft(70));
    dev.removeFromTop(kGap);

    monitoringButton_.setBounds(dev.removeFromTop(kRowH));
    dev.removeFromTop(kGap);
    virtualMicButton_.setBounds(dev.removeFromTop(kRowH));
    dev.removeFromTop(kGap);
    auto togglesRow = dev.removeFromTop(kRowH);
    muteButton_.setBounds(togglesRow.removeFromLeft(140)); togglesRow.removeFromLeft(kGap);
    bypassButton_.setBounds(togglesRow.removeFromLeft(140));
    dev.removeFromTop(kGap);

    auto gainRow = dev.removeFromTop(kRowH);
    masterGainLabel_.setBounds(gainRow.removeFromLeft(100));
    masterGainSlider_.setBounds(gainRow);
    dev.removeFromTop(kGap);

    diagLabel_.setBounds(dev);

    modulesViewport_.setBounds(r);

    int y = 0;
    const int width = std::max(1, modulesViewport_.getMaximumVisibleWidth());
    modulesContainer_.setSize(width, modulesContainer_.getHeight());
    for (auto& mp : modules_)
    {
        const int h = mp->preferredHeight();
        mp->setBounds(0, y, width, h);
        y += h + kGap;
    }
    modulesContainer_.setSize(width, std::max(1, y));
}

} 
