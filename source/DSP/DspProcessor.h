// Phase 2 — Ordered DspProcessor chain (docs/architecture.md §4/§5.2; plan §5).
//
// FIXED processing order (central; not reorderable in first release; not
// silently changed): HPF → Expander → De-esser → EQ → Compressor → Limiter.
//
// SIX stage slots. Phase 2 provides the FRAMEWORK; concrete modules are
// added in Phases 3–8 (no placeholder DSP). Slots may be empty (skipped).
// Per-module enable/bypass + global bypass. Real-time safe `process`.
// No dynamic allocation in `process`. 

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string_view>

#include "DspModule.h"

namespace radiomic::dsp
{

class DspProcessor
{
public:
    // Fixed chain length + order (architecture §5.2; not reorderable v1).
    static constexpr int kNumStages = 6;

    enum class Stage : int
    {
        HPF = 0,
        Expander = 1,
        DeEsser = 2,
        EQ = 3,
        Compressor = 4,
        Limiter = 5
    };

    // Suggested stable module ids (architecture §7).
    static constexpr std::array<std::string_view, kNumStages> kStageIds = {
        "hpf", "expander", "deesser", "eq", "compressor", "limiter"
    };

    // Human-readable stage names (not order-changeable).
    static constexpr std::array<std::string_view, kNumStages> kStageNames = {
        "High-pass filter", "Downward expander", "De-esser",
        "Parametric EQ", "Compressor", "Limiter"
    };

    // Documented order string.
    static constexpr std::string_view kProcessingOrder =
        "HPF -> Expander -> De-esser -> EQ -> Compressor -> Limiter";

    // ---- Prepare / reset (NOT on audio thread; may allocate) ------------
    // `prepare` when sample rate / max block / channels change; resets;
    // prepares all present modules. NOT called inside `process`. No
    // allocation occurs in `process` afterward. (§5.1)
    void prepare(const ProcessSpec& spec);
    void reset() noexcept;
    [[nodiscard]] bool isPrepared() const noexcept { return prepared_; }
    [[nodiscard]] ProcessSpec processSpec() const noexcept { return spec_; }

    // ---- Real-time processing (audio thread; noexcept; no allocation) ---
    // Runs enabled modules in FIXED order; sanitizes finite + denormal;
    // bypassed/empty slots leave signal unchanged; global bypass passthrough.
    // `numSamples==0`/null safe. noexcept. No heap/blocking/IO. (AGENTS;§6)
    void process(AudioBlock& block) noexcept;

    // ---- Slots (off audio thread; NOT concurrent with process) ----------
    // Ownership transfer; calls `prepare(spec)` on the module if prepared.
    // Setting a module must not race with `process` (call off audio / before
    // start). No placeholder DSP is installed. 
    void setModule(Stage stage, std::unique_ptr<DspModule> module);
    [[nodiscard]] DspModule* module(Stage stage) noexcept;
    [[nodiscard]] const DspModule* module(Stage stage) const noexcept;

    // ---- Enable / bypass -------------------------------------------------
    void setStageEnabled(Stage stage, bool enabled) noexcept;
    [[nodiscard]] bool isStageEnabled(Stage stage) const noexcept;
    void setGlobalBypass(bool bypass) noexcept { globalBypass_.store(bypass, std::memory_order_relaxed); }
    [[nodiscard]] bool isGlobalBypass() const noexcept { return globalBypass_.load(std::memory_order_relaxed); }

    // ---- Parameter transfer (noexcept; safe UI->audio via atomics) ------
    void setParameter(Stage stage, ParameterId id, float value) noexcept;
    [[nodiscard]] float getParameter(Stage stage, ParameterId id, float fallback = 0.0f) const noexcept;

    // Stage <-> int helpers.
    [[nodiscard]] static int stageIndex(Stage s) noexcept { return static_cast<int>(s); }

private:
    [[nodiscard]] static bool validStage(Stage s) noexcept
    {
        const int i = static_cast<int>(s);
        return i >= 0 && i < kNumStages;
    }

    std::array<std::unique_ptr<DspModule>, kNumStages> stages_{};
    ProcessSpec spec_{};
    std::atomic<bool> globalBypass_{false};
    bool prepared_ = false;
};

} // namespace radiomic::dsp
