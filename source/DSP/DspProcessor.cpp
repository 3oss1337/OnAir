#include "DspProcessor.h"

#include "Denormal.h"

#include <cmath>

namespace radiomic::dsp
{

void DspProcessor::prepare(const ProcessSpec& spec)
{
    spec_ = spec;
    for (auto& stage : stages_)
    {
        if (stage)
            stage->prepare(spec_);
    }
    
    for (auto& stage : stages_)
    {
        if (stage)
            stage->reset();
    }
    prepared_ = true;
}

int DspProcessor::latencySamples() const noexcept
{
    int total = 0;
    for (const auto& stage : stages_)
        if (stage) total += stage->latencySamples();
    return total;
}

void DspProcessor::reset() noexcept
{
    for (auto& stage : stages_)
    {
        if (stage)
            stage->reset();
    }
}

void DspProcessor::process(AudioBlock& block) noexcept
{
    
    if (block.samples == nullptr || block.numSamples <= 0)
        return;

    const int n = block.numSamples;

    if (!prepared_ || globalBypass_.load(std::memory_order_relaxed))
    {
        
        sanitizeBlock(block.samples, n);
        return;
    }

    
    for (int s = 0; s < kNumStages; ++s)
    {
        DspModule* m = stages_[static_cast<std::size_t>(s)].get();
        if (m == nullptr)
            continue;
        if (!m->isEnabled())
            continue; 
        m->process(block);
    }

    
    sanitizeBlock(block.samples, n);
}

void DspProcessor::setModule(Stage stage, std::unique_ptr<DspModule> module)
{
    if (!validStage(stage))
        return;
    stages_[static_cast<std::size_t>(stageIndex(stage))] = std::move(module);
    if (prepared_ && stages_[static_cast<std::size_t>(stageIndex(stage))])
    {
        stages_[static_cast<std::size_t>(stageIndex(stage))]->prepare(spec_);
        stages_[static_cast<std::size_t>(stageIndex(stage))]->reset();
    }
}

DspModule* DspProcessor::module(Stage stage) noexcept
{
    if (!validStage(stage))
        return nullptr;
    return stages_[static_cast<std::size_t>(stageIndex(stage))].get();
}

const DspModule* DspProcessor::module(Stage stage) const noexcept
{
    if (!validStage(stage))
        return nullptr;
    return stages_[static_cast<std::size_t>(stageIndex(stage))].get();
}

void DspProcessor::setStageEnabled(Stage stage, bool enabled) noexcept
{
    if (DspModule* m = module(stage))
        m->setEnabled(enabled);
}

bool DspProcessor::isStageEnabled(Stage stage) const noexcept
{
    if (const DspModule* m = module(stage))
        return m->isEnabled();
    return false;
}


juce::String DspProcessor::saveState() const
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty("schemaVersion", parameters::kParameterSchemaVersion);
    root->setProperty("processingOrder", juce::String(std::string(kProcessingOrder)));
    root->setProperty("globalBypass", globalBypass_.load(std::memory_order_relaxed));

    juce::Array<juce::var> stageArray;
    for (int s = 0; s < kNumStages; ++s)
    {
        juce::DynamicObject::Ptr st = new juce::DynamicObject();
        st->setProperty("index", s);
        st->setProperty("id", juce::String(std::string(kStageIds[static_cast<std::size_t>(s)])));
        const DspModule* m = module(static_cast<Stage>(s));
        st->setProperty("enabled", m ? m->isEnabled() : false);
        st->setProperty("present", m != nullptr);
        juce::DynamicObject::Ptr params = new juce::DynamicObject();
        if (m != nullptr)
        {
            for (const auto& p : m->parameters())
                params->setProperty(juce::Identifier(p.id), static_cast<double>(m->getParameter(p.id, p.defaultValue)));
        }
        st->setProperty("parameters", juce::var(params.get()));
        stageArray.add(juce::var(st.get()));
    }
    root->setProperty("stages", stageArray);
    return juce::JSON::toString(juce::var(root.get()), false);
}

bool DspProcessor::loadState(const juce::String& jsonText)
{
    juce::var root;
    if (juce::JSON::parse(jsonText, root).failed() || !root.isObject())
        return false;
    if (root.hasProperty("schemaVersion"))
    {
        const juce::var v = root["schemaVersion"];
        if ((v.isInt() || v.isInt64() || v.isDouble()) && static_cast<int>(v) > parameters::kParameterSchemaVersion)
        {
        }
    }
    if (root.hasProperty("globalBypass"))
        setGlobalBypass(static_cast<bool>(root["globalBypass"]));
    const juce::var stages = root["stages"];
    if (!stages.isArray())
        return false;
    const juce::Array<juce::var>* arr = stages.getArray();
    if (arr == nullptr)
        return false;
    for (const auto& sv : *arr)
    {
        if (!sv.isObject())
            continue;
        int idx = -1;
        if (sv.hasProperty("index") && (sv["index"].isInt() || sv["index"].isInt64() || sv["index"].isDouble()))
            idx = static_cast<int>(sv["index"]);
        else if (sv.hasProperty("id"))
        {
            const std::string id = sv["id"].toString().toStdString();
            for (int k = 0; k < kNumStages; ++k)
                if (kStageIds[static_cast<std::size_t>(k)] == id) { idx = k; break; }
        }
        if (idx < 0 || idx >= kNumStages)
            continue;
        const Stage stage = static_cast<Stage>(idx);
        DspModule* m = module(stage);
        if (sv.hasProperty("enabled"))
            setStageEnabled(stage, static_cast<bool>(sv["enabled"]));
        if (m == nullptr)
            continue;
        const juce::var params = sv["parameters"];
        if (!params.isObject())
            continue;
        const juce::DynamicObject* po = params.getDynamicObject();
        if (po == nullptr)
            continue;
        for (const auto& prop : po->getProperties())
        {
            const juce::var& val = prop.value;
            if (!(val.isDouble() || val.isInt() || val.isInt64() || val.isBool()))
                continue;
            const float numeric = static_cast<float>(static_cast<double>(val));
            if (!std::isfinite(numeric))
                continue;
            m->setParameter(prop.name.toString().toStdString(), numeric);
        }
    }
    return true;
}
void DspProcessor::setParameter(Stage stage, ParameterId id, float value) noexcept
{
    if (DspModule* m = module(stage))
        m->setParameter(id, value);
}

float DspProcessor::getParameter(Stage stage, ParameterId id, float fallback) const noexcept
{
    if (const DspModule* m = module(stage))
        return m->getParameter(id, fallback);
    return fallback;
}

} 
