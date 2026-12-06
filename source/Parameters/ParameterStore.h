// Phase 2 — ParameterStore (docs/architecture.md §4.1/§7; plan §5).
//
// Validated parameter definitions + stable IDs + defaults + versioned
// serialization. **Safe parameter transfer from UI/control thread to audio
// thread** without data races or allocation in the audio path:
//   - per-parameter `std::atomic<float>` (single-writer, lock-free reads);
//   - non-finite rejected; out-of-range clamped before DSP;
//   - coherent `snapshot()` via seqlock (off audio thread);
//   - `revision()` counter.
//
// Construction / serialization / snapshot allocate — call OFF the audio
// thread. `setParameter` / `getParameter` are noexcept, no-alloc, lock-free.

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

    // ---- Validated set / get (noexcept, lock-free, no alloc) ------------
    // Returns true if applied. Non-finite -> rejected (false, no change).
    // Out-of-range -> clamped + applied. Unknown id -> false.
    bool setParameter(std::string_view id, float value) noexcept;
    [[nodiscard]] float getParameter(std::string_view id, float fallback = 0.0f) const noexcept;

    // ---- Definitions -----------------------------------------------------
    [[nodiscard]] const ParameterDef* find(std::string_view id) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return defs_.size(); }
    [[nodiscard]] const ParameterDef& definition(std::size_t index) const noexcept { return defs_[index]; }
    [[nodiscard]] float valueAt(std::size_t index) const noexcept;

    // Reset all to defaults. noexcept; no alloc. (`reset` does not reallocate.)
    void resetToDefaults() noexcept;

    // ---- Coherent snapshot + revision -----------------------------------
    // Seqlock read; off audio thread. Returns all id+value pairs.
    [[nodiscard]] std::vector<ParameterValue> snapshot() const;
    [[nodiscard]] std::uint64_t revision() const noexcept { return revision_.load(std::memory_order_acquire); }

    // ---- Versioned serialization (off audio thread) ---------------------
    // Canonical JSON: { "schemaVersion":1, "parameters": { id: value,... } }
    [[nodiscard]] juce::String saveToJson() const;
    // Validate + clamp; malformed/unknown/missing handled safely (no crash);
    // schema migration path. Returns false if document unusable; partial
    // valid params still applied where safe. Call OFF audio thread.
    bool loadFromJson(const juce::String& jsonText);

    static constexpr int schemaVersion() noexcept { return kParameterSchemaVersion; }

private:
    [[nodiscard]] std::size_t indexOf(std::string_view id) const noexcept;

    std::vector<ParameterDef> defs_;
    std::vector<std::unique_ptr<std::atomic<float>>> values_;

    // seqlock for coherent multi-param snapshot.
    std::atomic<std::uint32_t> seq_{0};
    std::atomic<std::uint64_t> revision_{0};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ParameterStore)
};

} // namespace radiomic::parameters
