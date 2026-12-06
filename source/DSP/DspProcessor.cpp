#include "DspProcessor.h"

#include "Denormal.h"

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
