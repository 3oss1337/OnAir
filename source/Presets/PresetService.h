#pragma once

#include <optional>
#include <string>

#include <juce_core/juce_core.h>

#include "DSP/DspProcessor.h"

namespace radiomic::presets
{

inline constexpr int kPresetSchemaVersion = 1;

struct Preset
{
    std::string name;
    int schemaVersion = kPresetSchemaVersion;
    juce::String stateJson;
};

class PresetService
{
public:
    PresetService() = default;

    [[nodiscard]] static juce::String serializePreset(const std::string& name, const dsp::DspProcessor& chain);
    [[nodiscard]] static std::optional<Preset> parsePreset(const juce::String& jsonText);

    bool applyPreset(dsp::DspProcessor& chain, const juce::String& jsonText) const;
    bool applyPreset(dsp::DspProcessor& chain, const Preset& preset) const;

    bool saveToFile(const std::string& name, const dsp::DspProcessor& chain, const juce::File& file) const;
    bool loadFromFile(dsp::DspProcessor& chain, const juce::File& file) const;

    [[nodiscard]] static juce::String neutralPresetJson();
    [[nodiscard]] static juce::String conservativeVoicePresetJson();
    [[nodiscard]] static juce::String laptopMicPresetJson();

    bool applyNeutralPreset(dsp::DspProcessor& chain) const { return applyPreset(chain, neutralPresetJson()); }
    bool applyConservativeVoicePreset(dsp::DspProcessor& chain) const { return applyPreset(chain, conservativeVoicePresetJson()); }

    [[nodiscard]] static int schemaVersion() noexcept { return kPresetSchemaVersion; }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetService)
};

} 
