#include "PresetService.h"

#include <cmath>

#include <memory>
#include "DSP/HighPassFilter.h"
#include "DSP/DownwardExpander.h"
#include "DSP/DeEsser.h"
#include "DSP/ParametricEQ.h"
#include "DSP/Compressor.h"
#include "DSP/Limiter.h"

namespace radiomic::presets
{

juce::String PresetService::serializePreset(const std::string& name, const dsp::DspProcessor& chain)
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty("schemaVersion", kPresetSchemaVersion);
    root->setProperty("type", "radiomic-preset");
    root->setProperty("name", juce::String(name));
    const juce::String chainJson = chain.saveState();
    juce::var chainVar = juce::JSON::parse(chainJson);
    root->setProperty("state", chainVar);
    return juce::JSON::toString(juce::var(root.get()), false);
}

std::optional<Preset> PresetService::parsePreset(const juce::String& jsonText)
{
    juce::var root;
    if (juce::JSON::parse(jsonText, root).failed() || !root.isObject())
        return std::nullopt;
    if (root.hasProperty("type") && root["type"].toString() != "radiomic-preset" && root["type"].toString().isNotEmpty())
    {
    }
    Preset p;
    p.schemaVersion = kPresetSchemaVersion;
    if (root.hasProperty("schemaVersion"))
    {
        const juce::var v = root["schemaVersion"];
        if (v.isInt() || v.isInt64() || v.isDouble())
            p.schemaVersion = static_cast<int>(v);
    }
    if (root.hasProperty("name"))
        p.name = root["name"].toString().toStdString();
    const juce::var state = root["state"];
    if (!state.isObject())
        return std::nullopt;
    p.stateJson = juce::JSON::toString(state, false);
    return p;
}

bool PresetService::applyPreset(dsp::DspProcessor& chain, const juce::String& jsonText) const
{
    auto parsed = parsePreset(jsonText);
    if (!parsed)
        return false;
    return applyPreset(chain, *parsed);
}

bool PresetService::applyPreset(dsp::DspProcessor& chain, const Preset& preset) const
{
    const bool ok = chain.loadState(preset.stateJson);
    return ok;
}

bool PresetService::saveToFile(const std::string& name, const dsp::DspProcessor& chain, const juce::File& file) const
{
    const juce::String json = serializePreset(name, chain);
    return file.replaceWithText(json);
}

bool PresetService::loadFromFile(dsp::DspProcessor& chain, const juce::File& file) const
{
    if (!file.existsAsFile())
        return false;
    const juce::String json = file.loadFileAsString();
    return applyPreset(chain, json);
}

namespace
{
void populateStandardChain(dsp::DspProcessor& chain)
{
    chain.prepare({48000.0, 64, 1});
    chain.setModule(dsp::DspProcessor::Stage::HPF, std::make_unique<dsp::HighPassFilter>());
    chain.setModule(dsp::DspProcessor::Stage::Expander, std::make_unique<dsp::DownwardExpander>());
    chain.setModule(dsp::DspProcessor::Stage::DeEsser, std::make_unique<dsp::DeEsser>());
    chain.setModule(dsp::DspProcessor::Stage::EQ, std::make_unique<dsp::ParametricEQ>());
    chain.setModule(dsp::DspProcessor::Stage::Compressor, std::make_unique<dsp::Compressor>());
    chain.setModule(dsp::DspProcessor::Stage::Limiter, std::make_unique<dsp::Limiter>());
    chain.reset();
}
}

juce::String PresetService::neutralPresetJson()
{
    dsp::DspProcessor chain; populateStandardChain(chain);
    return PresetService::serializePreset("Neutral", chain);
}

juce::String PresetService::conservativeVoicePresetJson()
{
    dsp::DspProcessor chain; populateStandardChain(chain);
    using dsp::DspProcessor;
    chain.setParameter(DspProcessor::Stage::HPF, "hpf.cutoff", 80.0f);
    chain.setParameter(DspProcessor::Stage::HPF, "hpf.slope", 12.0f);
    chain.setParameter(DspProcessor::Stage::Expander, "expander.threshold", -45.0f);
    chain.setParameter(DspProcessor::Stage::Expander, "expander.ratio", 2.0f);
    chain.setParameter(DspProcessor::Stage::Expander, "expander.attack", 5.0f);
    chain.setParameter(DspProcessor::Stage::Expander, "expander.release", 80.0f);
    chain.setParameter(DspProcessor::Stage::Expander, "expander.range", 12.0f);
    chain.setParameter(DspProcessor::Stage::DeEsser, "deesser.frequency", 6500.0f);
    chain.setParameter(DspProcessor::Stage::DeEsser, "deesser.threshold", -30.0f);
    chain.setParameter(DspProcessor::Stage::DeEsser, "deesser.maxReduction", 4.0f);
    chain.setParameter(DspProcessor::Stage::Compressor, "compressor.threshold", -18.0f);
    chain.setParameter(DspProcessor::Stage::Compressor, "compressor.ratio", 3.0f);
    chain.setParameter(DspProcessor::Stage::Compressor, "compressor.attack", 10.0f);
    chain.setParameter(DspProcessor::Stage::Compressor, "compressor.release", 100.0f);
    chain.setParameter(DspProcessor::Stage::Compressor, "compressor.knee", 6.0f);
    chain.setParameter(DspProcessor::Stage::Compressor, "compressor.makeup", 0.0f);
    chain.setParameter(DspProcessor::Stage::Limiter, "limiter.ceiling", -1.0f);
    chain.setParameter(DspProcessor::Stage::Limiter, "limiter.release", 50.0f);
    return PresetService::serializePreset("Conservative Voice", chain);
}

juce::String PresetService::laptopMicPresetJson()
{
    dsp::DspProcessor chain; populateStandardChain(chain);
    using D = dsp::DspProcessor;
    chain.setParameter(D::Stage::HPF, "hpf.cutoff", 100.0f);
    chain.setParameter(D::Stage::HPF, "hpf.slope", 24.0f);
    chain.setParameter(D::Stage::Expander, "expander.threshold", -40.0f);
    chain.setParameter(D::Stage::Expander, "expander.ratio", 3.0f);
    chain.setParameter(D::Stage::Expander, "expander.attack", 3.0f);
    chain.setParameter(D::Stage::Expander, "expander.release", 150.0f);
    chain.setParameter(D::Stage::Expander, "expander.range", 15.0f);
    chain.setParameter(D::Stage::DeEsser, "deesser.frequency", 6500.0f);
    chain.setParameter(D::Stage::DeEsser, "deesser.bandwidth", 1500.0f);
    chain.setParameter(D::Stage::DeEsser, "deesser.threshold", -34.0f);
    chain.setParameter(D::Stage::DeEsser, "deesser.maxReduction", 5.0f);
    chain.setParameter(D::Stage::DeEsser, "deesser.attack", 1.0f);
    chain.setParameter(D::Stage::DeEsser, "deesser.release", 60.0f);
    chain.setParameter(D::Stage::EQ, "eq.band1.frequency", 200.0f);
    chain.setParameter(D::Stage::EQ, "eq.band1.gain", -2.0f);
    chain.setParameter(D::Stage::EQ, "eq.band1.q", 0.7f);
    chain.setParameter(D::Stage::EQ, "eq.band2.frequency", 400.0f);
    chain.setParameter(D::Stage::EQ, "eq.band2.gain", -2.5f);
    chain.setParameter(D::Stage::EQ, "eq.band2.q", 1.2f);
    chain.setParameter(D::Stage::EQ, "eq.band3.frequency", 3200.0f);
    chain.setParameter(D::Stage::EQ, "eq.band3.gain", 3.0f);
    chain.setParameter(D::Stage::EQ, "eq.band3.q", 0.8f);
    chain.setParameter(D::Stage::EQ, "eq.band4.frequency", 9000.0f);
    chain.setParameter(D::Stage::EQ, "eq.band4.gain", -1.5f);
    chain.setParameter(D::Stage::EQ, "eq.band4.q", 0.7f);
    chain.setParameter(D::Stage::Compressor, "compressor.threshold", -30.0f);
    chain.setParameter(D::Stage::Compressor, "compressor.ratio", 3.5f);
    chain.setParameter(D::Stage::Compressor, "compressor.attack", 10.0f);
    chain.setParameter(D::Stage::Compressor, "compressor.release", 150.0f);
    chain.setParameter(D::Stage::Compressor, "compressor.knee", 8.0f);
    chain.setParameter(D::Stage::Compressor, "compressor.makeup", 4.0f);
    chain.setParameter(D::Stage::Limiter, "limiter.ceiling", -1.0f);
    chain.setParameter(D::Stage::Limiter, "limiter.release", 60.0f);
    return PresetService::serializePreset("Laptop mic", chain);
}

} 
