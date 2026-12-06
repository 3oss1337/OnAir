// Phase 2 — Common DSP contract (docs/architecture.md §5.1).
//
// Each processor implements a small, testable interface. Keep UI and
// device-specific types out of individual DSP algorithms; `AudioBlock` is a
// non-owning view; no JUCE types here. Real-time safe `process`.
//
//   class DspModule {
//       virtual void prepare(const ProcessSpec&);
//       virtual void reset();
//       virtual void process(AudioBlock&) noexcept;
//       virtual void setParameter(ParameterId, float) noexcept;
//   };
//
// Added beyond the architecture minimum (documented): enable/bypass,
// `moduleId`, safe parameter read; `reset` noexcept; `noexcept` process.
// Phase 2 implements the FRAMEWORK only — no concrete DSP effects here
// (those are Phases 3–8; no placeholder DSP).

#pragma once

#include <atomic>
#include <cstddef>
#include <string_view>

namespace radiomic::dsp
{

// Stable string parameter id (e.g. "hpf.cutoff", "compressor.threshold").
// Automation-ready; never a transient pointer. (§7)
using ParameterId = std::string_view;

struct ProcessSpec
{
    double sampleRate = 48000.0;  // active device rate (not assumed fixed)
    int maxBlockSize = 0;         // max samples/callback; preallocate to this
    int numChannels = 1;          // mono internally (Phase 1/§18); kept general
};

// Non-owning audio view. No allocation. Mono internally; `numSamples` may
// vary per callback and be 0. `samples` null + numSamples<=0 = no-op.
struct AudioBlock
{
    float* samples = nullptr;  // contiguous; caller-owned; valid for numSamples
    int numSamples = 0;

    [[nodiscard]] bool empty() const noexcept { return samples == nullptr || numSamples <= 0; }
};

class DspModule
{
public:
    virtual ~DspModule() = default;

    // ---- Architecture §5.1 contract -------------------------------------
    // Called when sample rate / max block / channel config changes; NOT on
    // the audio thread; may allocate; prepares state; does not reallocate in
    // reset. After prepare, no further allocation in process.
    virtual void prepare(const ProcessSpec& spec) = 0;

    // Clear filter/detector state WITHOUT reallocating. noexcept. (§5.1)
    virtual void reset() noexcept = 0;

    // Real-time critical path. MUST NOT allocate, block, lock, do I/O, throw,
    // or call UI. Handle empty/variable blocks. noexcept. (AGENTS; §6)
    virtual void process(AudioBlock& block) noexcept = 0;

    // Validated parameter set; invalid values clamped/rejected before DSP;
    // safe transfer from control thread via atomics. noexcept. (§6/§7)
    virtual void setParameter(ParameterId id, float value) noexcept = 0;

    // ---- Documented additions -------------------------------------------
    // Stable module id (e.g. "hpf"). (§7 suggested ids.)
    [[nodiscard]] virtual std::string_view moduleId() const noexcept = 0;

    // Read back current validated value (for state save / UI); noexcept.
    [[nodiscard]] virtual float getParameter(ParameterId id, float fallback = 0.0f) const noexcept
    {
        (void) id;
        return fallback;
    }

    // Per-module enable/bypass (§3 "Every module must have enable/bypass").
    // Bypassed module leaves signal unchanged within tolerance. atomic.
    void setEnabled(bool enabled) noexcept { enabled_.store(enabled, std::memory_order_relaxed); }
    [[nodiscard]] bool isEnabled() const noexcept { return enabled_.load(std::memory_order_relaxed); }

    // Convenience alias.
    void setBypass(bool bypass) noexcept { setEnabled(!bypass); }
    [[nodiscard]] bool isBypassed() const noexcept { return !isEnabled(); }

private:
    std::atomic<bool> enabled_{true};
};

} // namespace radiomic::dsp
