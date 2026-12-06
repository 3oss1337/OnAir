












#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <juce_core/juce_core.h>

#include "Parameter.h"

namespace radiomic::parameters
{

class ParameterStore
{
public:
    explicit ParameterStore(std::vector<ParameterDef> definitions);

    
    
    
    bool setParameter(std::string_view id, float value) noexcept;
    [[nodiscard]] float getParameter(std::string_view id, float fallback = 0.0f) const noexcept;

    
    [[nodiscard]] const ParameterDef* find(std::string_view id) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return defs_.size(); }
    [[nodiscard]] const ParameterDef& definition(std::size_t index) const noexcept { return defs_[index]; }
    [[nodiscard]] float valueAt(std::size_t index) const noexcept;

    
    void resetToDefaults() noexcept;

    
    
    [[nodiscard]] std::vector<ParameterValue> snapshot() const;
    [[nodiscard]] std::uint64_t revision() const noexcept { return revision_.load(std::memory_order_acquire); }

    
    
    [[nodiscard]] juce::String saveToJson() const;
    
    
    
    bool loadFromJson(const juce::String& jsonText);

    static constexpr int schemaVersion() noexcept { return kParameterSchemaVersion; }

private:
    [[nodiscard]] std::size_t indexOf(std::string_view id) const noexcept;

    std::vector<ParameterDef> defs_;
    std::vector<std::unique_ptr<std::atomic<float>>> values_;

    
    std::atomic<std::uint32_t> seq_{0};
    std::atomic<std::uint64_t> revision_{0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ParameterStore)
};

} 
