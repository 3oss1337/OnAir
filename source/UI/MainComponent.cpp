#include "MainComponent.h"

#include <algorithm>
#include <cmath>

#include "Audio/VirtualMicRouter.h"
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
constexpr int kRowH = 24;
constexpr int kParamRowH = 24;
const juce::String kStageNames[dsp::DspProcessor::kNumStages] = {"High-pass", "Expander", "De-esser", "Equalizer", "Compressor", "Limiter"};

void styleLabel(juce::Label& label, float size, juce::Colour colour, bool bold = false)
{
    label.setFont(juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)));
    label.setColour(juce::Label::textColourId, colour);
    label.setJustificationType(juce::Justification::centredLeft);
}
}

ModulePanel::ModulePanel(dsp::DspProcessor& chain, dsp::DspProcessor::Stage stage, juce::String title)
    : chain_(chain), stage_(stage), title_(std::move(title))
{
    addAndMakeVisible(titleLabel_);
    titleLabel_.setText(title_, juce::dontSendNotification);
    styleLabel(titleLabel_, 15.0f, theme::accent, true);

    addAndMakeVisible(enableButton_);
    enableButton_.setToggleState(chain_.isStageEnabled(stage_), juce::dontSendNotification);
    enableButton_.onClick = [this] { if (beforeChange) beforeChange(); chain_.setStageEnabled(stage_, enableButton_.getToggleState()); };

    addAndMakeVisible(resetButton_);
    resetButton_.onClick = [this] { if (beforeChange) beforeChange(); if (auto* m = chain_.module(stage_)) { m->reset(); refreshFromChain(); } };

    addAndMakeVisible(grLabel_);
    grLabel_.setJustificationType(juce::Justification::centredRight);
    styleLabel(grLabel_, 12.0f, theme::textMuted);
    grLabel_.setText("GR 0.0 dB", juce::dontSendNotification);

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
        pc.slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 18);
        pc.slider->setTextValueSuffix(def.unit.empty() ? "" : (" " + juce::String(def.unit)));
        pc.slider->setScrollWheelEnabled(true);
        pc.slider->setDoubleClickReturnValue(true, def.defaultValue);

        std::string id = def.id;
        auto* slider = pc.slider.get();
        pc.slider->onDragStart = [this] { if (beforeChange) beforeChange(); };
        pc.slider->onValueChange = [this, id, slider] { chain_.setParameter(stage_, id, static_cast<float>(slider->getValue())); repaint(); };

        pc.label = std::make_unique<juce::Label>();
        styleLabel(*pc.label, 12.0f, theme::textMuted);
        pc.label->setText(juce::String(def.name) + (def.unit.empty() ? "" : (" (" + juce::String(def.unit) + ")")), juce::dontSendNotification);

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
    repaint();
}

void ModulePanel::setGainReductionDb(float db)
{
    grLabel_.setText("GR " + juce::String(db, 1) + " dB", juce::dontSendNotification);
}

int ModulePanel::preferredHeight() const noexcept
{
    const int curve = stage_ == dsp::DspProcessor::Stage::EQ ? 112 : 0;
    return 14 + 26 + 6 + static_cast<int>(params_.size()) * (kParamRowH + 4) + curve;
}

void ModulePanel::paint(juce::Graphics& g)
{
    auto card = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(theme::panel);
    g.fillRoundedRectangle(card, 8.0f);
    g.setColour(theme::outline);
    g.drawRoundedRectangle(card, 8.0f, 1.0f);

    if (stage_ != dsp::DspProcessor::Stage::EQ || curveArea_.isEmpty())
        return;

    const auto* eq = dynamic_cast<const dsp::ParametricEQ*>(chain_.module(stage_));
    if (eq == nullptr)
        return;

    auto area = curveArea_.toFloat();
    g.setColour(theme::background);
    g.fillRoundedRectangle(area, 5.0f);

    g.setColour(theme::outline.withAlpha(0.7f));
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
    g.setColour(theme::accent);
    g.strokePath(curve, juce::PathStrokeType(1.5f));
}

void ModulePanel::resized()
{
    auto r = getLocalBounds().reduced(10);
    auto top = r.removeFromTop(26);
    titleLabel_.setBounds(top.removeFromLeft(130));
    grLabel_.setBounds(top.removeFromRight(90));
    enableButton_.setBounds(top.removeFromLeft(110));
    resetButton_.setBounds(top.removeFromLeft(64));
    r.removeFromTop(6);
    for (auto& pc : params_)
    {
        auto row = r.removeFromTop(kParamRowH);
        pc.label->setBounds(row.removeFromLeft(140));
        pc.slider->setBounds(row);
        r.removeFromTop(4);
    }
    curveArea_ = stage_ == dsp::DspProcessor::Stage::EQ ? r.reduced(0, 2) : juce::Rectangle<int>();
}

MainComponent::MainComponent()
{
    juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel_);
    setOpaque(true);
    setWantsKeyboardFocus(true);
    populateChain();
    presetService_.applyPreset(engine_.dsp(), presets::PresetService::laptopMicPresetJson());

    addAndMakeVisible(statusPill_);

    auto addCombo = [this](juce::Label& label, juce::ComboBox& box, const juce::String& text) {
        addAndMakeVisible(label);
        styleLabel(label, 11.0f, theme::textMuted, true);
        label.setText(text, juce::dontSendNotification);
        addAndMakeVisible(box);
    };
    addCombo(backendLabel_, typeBox_, "BACKEND");
    addCombo(inputLabel_, inputBox_, "MICROPHONE");
    addCombo(channelLabel_, inputChannelBox_, "INPUT CHANNEL");
    addCombo(outputLabel_, outputBox_, "OUTPUT DEVICE");
    addCombo(bufferLabel_, bufferBox_, "BUFFER");

    addAndMakeVisible(monitoringButton_);
    addAndMakeVisible(muteButton_);
    addAndMakeVisible(bypassButton_);
    addAndMakeVisible(virtualMicButton_);
    monitoringButton_.setToggleState(false, juce::dontSendNotification);
    muteButton_.setToggleState(true, juce::dontSendNotification);
    bypassButton_.setToggleState(false, juce::dontSendNotification);
    virtualMicButton_.setToggleState(false, juce::dontSendNotification);
    monitoringButton_.onClick = [this] { applyControls(); };
    muteButton_.onClick = [this] { applyControls(); };
    bypassButton_.onClick = [this] { applyControls(); };
    virtualMicButton_.onClick = [this]
    {
        if (virtualMicButton_.getToggleState())
        {
            selectCableOutputIfAvailable();
            monitoringButton_.setToggleState(true, juce::dontSendNotification);
            applyControls();
            if (service_.isRunning())
                startAudio();
        }
        updateVirtualMicHint();
    };
    outputBox_.onChange = [this] { updateVirtualMicHint(); };

    addAndMakeVisible(masterGainLabel_);
    styleLabel(masterGainLabel_, 11.0f, theme::textMuted, true);
    masterGainLabel_.setText("MASTER GAIN", juce::dontSendNotification);
    masterGainSlider_.setRange(0.0, 4.0, 0.001);
    masterGainSlider_.setValue(1.0, juce::dontSendNotification);
    masterGainSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    masterGainSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 18);
    masterGainSlider_.onValueChange = [this] { engine_.setMasterGain(static_cast<float>(masterGainSlider_.getValue())); };
    addAndMakeVisible(masterGainSlider_);

    addAndMakeVisible(refreshButton_);
    addAndMakeVisible(startButton_);
    addAndMakeVisible(stopButton_);
    refreshButton_.onClick = [this] { refreshDevices(); };
    startButton_.onClick = [this] { startAudio(); };
    stopButton_.onClick = [this] { stopAudio(); };

    addAndMakeVisible(inputMeter_);
    addAndMakeVisible(outputMeter_);

    addAndMakeVisible(diagEditor_);
    diagEditor_.setMultiLine(true);
    diagEditor_.setReadOnly(true);
    diagEditor_.setCaretVisible(false);
    diagEditor_.setWantsKeyboardFocus(false);
    diagEditor_.setInterceptsMouseClicks(false, false);
    diagEditor_.setFont(juce::Font(juce::FontOptions(11.0f)));
    diagEditor_.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    diagEditor_.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    diagEditor_.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    diagEditor_.setColour(juce::TextEditor::textColourId, theme::textMuted);

    addAndMakeVisible(statusLabel_);
    styleLabel(statusLabel_, 12.0f, theme::text);
    statusLabel_.setText("Idle", juce::dontSendNotification);

    addAndMakeVisible(feedbackLabel_);
    styleLabel(feedbackLabel_, 11.0f, theme::warning);
    feedbackLabel_.setText("Use headphones when monitoring to avoid feedback.", juce::dontSendNotification);

    addAndMakeVisible(virtualMicHint_);
    styleLabel(virtualMicHint_, 11.0f, theme::accent2);

    addAndMakeVisible(presetBox_);
    addAndMakeVisible(applyPresetButton_);
    addAndMakeVisible(savePresetButton_);
    addAndMakeVisible(loadPresetButton_);
    addAndMakeVisible(deletePresetButton_);
    addAndMakeVisible(neutralButton_);
    addAndMakeVisible(voiceButton_);
    applyPresetButton_.onClick = [this]
    {
        pushUndo();
        const int sel = presetBox_.getSelectedId();
        if (sel == 1) applyPresetJson(presets::PresetService::neutralPresetJson());
        else if (sel == 2) applyPresetJson(presets::PresetService::conservativeVoicePresetJson());
        else if (sel == 3) applyPresetJson(presets::PresetService::laptopMicPresetJson());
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
        auto fc = std::make_shared<juce::FileChooser>("Save preset", presetDirectory(), "*.json");
        fc->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                        [this, fc](const juce::FileChooser& f) { if (presetService_.saveToFile("User", engine_.dsp(), f.getResult())) refreshPresetList(); });
    };
    loadPresetButton_.onClick = [this]
    {
        auto fc = std::make_shared<juce::FileChooser>("Load preset", presetDirectory(), "*.json");
        fc->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                        [this, fc](const juce::FileChooser& f) { if (presetService_.loadFromFile(engine_.dsp(), f.getResult())) { refreshModules(); refreshPresetList(); } });
    };

    inputChannelBox_.onChange = [this] { if (service_.isRunning()) startAudio(); };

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
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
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
    presetBox_.addItem("Laptop mic", 3);
    savedPresets_.clear();
    int id = 3;
    for (const auto& file : presetDirectory().findChildFiles(juce::File::findFiles, false, "*.json"))
    {
        savedPresets_.push_back(file);
        presetBox_.addItem(file.getFileNameWithoutExtension(), id++);
    }
    presetBox_.setSelectedId(previous > 0 && previous <= presetBox_.getNumItems() ? previous : 3, juce::dontSendNotification);
}

void MainComponent::applyPresetJson(const juce::String& json)
{
    if (presetService_.applyPreset(engine_.dsp(), json)) refreshModules();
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

void MainComponent::applyControls()
{
    engine_.setMonitoringEnabled(monitoringButton_.getToggleState());
    engine_.setMasterMute(muteButton_.getToggleState());
    engine_.setGlobalBypass(bypassButton_.getToggleState());
    updateMonitorBanner();
}

void MainComponent::updateMonitorBanner()
{
    if (!engine_.isMonitoringEnabled())
        statusPill_.setStatus("MONITORING OFF", theme::warning);
    else if (engine_.isMasterMute())
        statusPill_.setStatus("MUTED", theme::warning);
    else
        statusPill_.setStatus("MONITORING ON", theme::accent);
}

void MainComponent::selectCableOutputIfAvailable()
{
    for (int i = 1; i <= outputBox_.getNumItems(); ++i)
    {
        if (virtualmic::isLikelyVirtualCable(outputBox_.getItemText(i - 1).toStdString()))
        {
            outputBox_.setSelectedId(i, juce::dontSendNotification);
            return;
        }
    }
}

void MainComponent::updateVirtualMicHint()
{
    virtualMicHint_.setText(juce::String(virtualmic::hintFor(virtualMicButton_.getToggleState(), outputBox_.getText().toStdString())), juce::dontSendNotification);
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
    if (virtualMicButton_.getToggleState())
        selectCableOutputIfAvailable();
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
        const auto diag = service_.diagnostics();
        juce::String status = "Running";
        if (diag.numInputChannels <= 0)
            status += " - warning: no input channels (select a microphone)";
        if (diag.numOutputChannels <= 0)
            status += " - warning: no output channels (select an output device)";
        if (virtualMicButton_.getToggleState() && !virtualmic::isLikelyVirtualCable(out.toStdString()))
            status += " - warning: output is not a virtual cable";
        statusLabel_.setText(status, juce::dontSendNotification);
        refreshChannelList();
        updateVirtualMicHint();
    }
    else
    {
        statusLabel_.setText("Could not start - " + service_.lastError(), juce::dontSendNotification);
    }
}

void MainComponent::stopAudio()
{
    service_.removeAudioCallback(&engine_);
    service_.stop();
    statusLabel_.setText("Stopped", juce::dontSendNotification);
}

void MainComponent::timerCallback()
{
    const auto inMet = engine_.inputMeter();
    const auto outMet = engine_.outputMeter();
    const auto d = engine_.diagnostics();
    const auto svc = service_.diagnostics();

    inputMeter_.setLevels(inMet.peak, inMet.rms);
    outputMeter_.setLevels(outMet.peak, outMet.rms);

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
    if (!svc.lastError.empty()) diag << "  error: " << svc.lastError;
    diagEditor_.setText(diag, false);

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
    g.fillAll(theme::background);

    auto header = headerArea_;
    g.setColour(theme::text);
    g.setFont(juce::Font(juce::FontOptions(28.0f, juce::Font::bold)));
    g.drawText("OnAir", header.removeFromLeft(120), juce::Justification::centredLeft);
    g.setColour(theme::accent);
    g.fillEllipse(header.getX() + 2.0f, header.getCentreY() - 3.0f, 6.0f, 6.0f);
    header.removeFromLeft(14);
    g.setColour(theme::textMuted);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText("low-latency microphone processor", header.removeFromLeft(240), juce::Justification::centredLeft);

    auto card = deviceCardArea_.toFloat();
    g.setColour(theme::panel);
    g.fillRoundedRectangle(card, 10.0f);
    g.setColour(theme::outline);
    g.drawRoundedRectangle(card, 10.0f, 1.0f);

    g.setColour(theme::outline);
    g.drawHorizontalLine(bottomArea_.getY() - 4, 12.0f, static_cast<float>(getWidth()) - 12.0f);
}

void MainComponent::resized()
{
    auto r = getLocalBounds().reduced(12);
    headerArea_ = r.removeFromTop(56);
    {
        auto statusArea = headerArea_;
        statusPill_.setBounds(statusArea.removeFromRight(170).reduced(0, 16));
    }
    r.removeFromTop(6);

    auto presetRow = r.removeFromTop(26);
    presetBox_.setBounds(presetRow.removeFromLeft(200)); presetRow.removeFromLeft(6);
    applyPresetButton_.setBounds(presetRow.removeFromLeft(60)); presetRow.removeFromLeft(6);
    neutralButton_.setBounds(presetRow.removeFromLeft(70)); presetRow.removeFromLeft(6);
    voiceButton_.setBounds(presetRow.removeFromLeft(70)); presetRow.removeFromLeft(6);
    savePresetButton_.setBounds(presetRow.removeFromLeft(60)); presetRow.removeFromLeft(6);
    loadPresetButton_.setBounds(presetRow.removeFromLeft(60)); presetRow.removeFromLeft(6);
    deletePresetButton_.setBounds(presetRow.removeFromLeft(60));
    r.removeFromTop(4);
    virtualMicHint_.setBounds(r.removeFromTop(18));
    r.removeFromTop(6);

    bottomArea_ = r.removeFromBottom(64);
    {
        auto b = bottomArea_;
        auto meterRow = b.removeFromTop(24);
        inputMeter_.setBounds(meterRow.removeFromLeft(meterRow.getWidth() / 2 - 6));
        meterRow.removeFromLeft(12);
        outputMeter_.setBounds(meterRow);
        b.removeFromTop(2);
        diagEditor_.setBounds(b);
    }
    r.removeFromBottom(8);

    deviceCardArea_ = r.removeFromLeft(340);
    {
        auto d = deviceCardArea_.reduced(14);
        d.removeFromTop(6);
        auto comboRow = [&d](juce::Label& label, juce::ComboBox& box) {
            label.setBounds(d.removeFromTop(14));
            box.setBounds(d.removeFromTop(26));
            d.removeFromTop(5);
        };
        comboRow(backendLabel_, typeBox_);
        comboRow(inputLabel_, inputBox_);
        comboRow(channelLabel_, inputChannelBox_);
        comboRow(outputLabel_, outputBox_);
        comboRow(bufferLabel_, bufferBox_);

        d.removeFromTop(3);
        auto buttonsRow = d.removeFromTop(26);
        refreshButton_.setBounds(buttonsRow.removeFromLeft(84)); buttonsRow.removeFromLeft(6);
        startButton_.setBounds(buttonsRow.removeFromLeft(70)); buttonsRow.removeFromLeft(6);
        stopButton_.setBounds(buttonsRow.removeFromLeft(70));
        d.removeFromTop(12);

        monitoringButton_.setBounds(d.removeFromTop(22));
        virtualMicButton_.setBounds(d.removeFromTop(22));
        auto toggles = d.removeFromTop(22);
        muteButton_.setBounds(toggles.removeFromLeft(140)); toggles.removeFromLeft(6);
        bypassButton_.setBounds(toggles.removeFromLeft(140));
        d.removeFromTop(12);

        masterGainLabel_.setBounds(d.removeFromTop(14));
        masterGainSlider_.setBounds(d.removeFromTop(22));
        d.removeFromTop(10);
        statusLabel_.setBounds(d.removeFromTop(20));
        feedbackLabel_.setBounds(d.removeFromTop(30));
    }
    r.removeFromLeft(12);

    modulesViewport_.setBounds(r);
    const int width = std::max(1, modulesViewport_.getMaximumVisibleWidth());
    int y = 0;
    for (auto& mp : modules_)
    {
        const int h = mp->preferredHeight();
        mp->setBounds(0, y, width, h);
        y += h + 6;
    }
    modulesContainer_.setSize(width, std::max(1, y));
}

} 
