// Phase 3 — High-pass filter (docs/architecture.md §5.3; plan §6).
//
// Stable **second-order high-pass biquad** (RBJ cookbook, Butterworth Q),
// **cascaded sections** for steeper slopes. **12 dB/oct** (1 section) or
// **24 dB/oct** (2 sections); selectable slope/order. Module id `hpf`; first
// stage in the fixed chain (§5.2). 
//
// - **Cutoff validation**: finite; clamped to [kMinCutoffHz, safe max below
//   Nyquist]; safe at all supported rates (44.1/48/88.2/96 kHz); NaN rejected.
// - **Smooth coefficient changes** to avoid zipper noise / clicks: cutoff is
//   smoothed; **target coefficients redesigned ONCE PER BLOCK** (control
//   rate), NOT per sample (§14); per-sample **coefficient smoothing** toward
//   target; no expensive per-sample transcendental redesign in callback.
// - **Direct Form II Transposed**; per-section state; **denormal flush**;
//   **non-finite output never emitted**; no allocation in `process`; noexcept.
// - `prepare` allocates section storage; `reset` clears state WITHOUT
//   reallocating; slope changes never reallocate (kMaxSections preallocated).
// - **Bypass** via `DspModule::setEnabled`/`setBypass`; `DspProcessor` skips
//   disabled. **reset/prepare** safe. 
// - Phase 3 does NOT reimplement any other chain stage.

#pragma once

#include <array>
#include <atomic>
#include <cstddef>

#include "Denormal.h"
#include "DspModule.h"
#include "SmoothedValue.h"

namespace radiomic::dsp
{

class HighPassFilter final : public DspModule
{
public:
    // Stable automation-ready parameter ids (§7). 
    static constexpr ParameterId kParamCutoff = "hpf.cutoff";   // Hz
    static constexpr ParameterId kParamSlope = "hpf.slope";     // dB/oct: 12 or 24

    // Slope options (second-order sections; asymptotic dB/oct). 
    static constexpr int kSlope12DbPerOctave = 12;
    static constexpr int kSlope24DbPerOctave = 24;

    // Bounds. Safe upper bound below Nyquist (never allow cutoff >= Nyquist).
    static constexpr float kMinCutoffHz = 1.0f;
    static constexpr float kMaxCutoffFractionOfNyquist = 0.45f; // < 0.5
    static constexpr float kDefaultCutoffHz = 80.0f;            // plan §16
    static constexpr int kDefaultSlopeDbPerOctave = kSlope12DbPerOctave; // plan §16
    static constexpr int kMaxSections = 2;                       // preallocated; 24 dB/oct
    static constexpr double kPi = 3.14159265358979323846;

    // Smoothing time for cutoff + coefficient changes (ms). 
    static constexpr double kSmoothingMs = 15.0;

    HighPassFilter();
    ~HighPassFilter() override = default;

    // ---- DspModule -------------------------------------------------------
    void prepare(const ProcessSpec& spec) override;
    void reset() noexcept override;
    void process(AudioBlock& block) noexcept override;
    void setParameter(ParameterId id, float value) noexcept override;
    [[nodiscard]] std::string_view moduleId() const noexcept override { return "hpf"; }
    [[nodiscard]] float getParameter(ParameterId id, float fallback = 0.0f) const noexcept override;

    // ---- Readback --------------------------------------------------------
    [[nodiscard]] float cutoffHz() const noexcept { return cutoffSmoothed_.target(); }
    [[nodiscard]] int slopeDbPerOctave() const noexcept { return slopeDb_.load(std::memory_order_relaxed); }
    [[nodiscard]] int numSections() const noexcept { return numSections_.load(std::memory_order_relaxed); }
    [[nodiscard]] double sampleRate() const noexcept { return sampleRate_; }

    // ---- Slope helpers ---------------------------------------------------
    [[nodiscard]] static int slopeToSections(int slopeDbPerOctave) noexcept
    {
        return slopeDbPerOctave >= kSlope24DbPerOctave ? 2 : 1; // 24->2, 12->1
    }
    // Validate: only 12/24 supported; invalid -> default 12. noexcept.
    [[nodiscard]] static int sanitizeSlope(float value) noexcept;

    // ---- Cutoff validation (noexcept; clamp; safe < Nyquist) ------------
    [[nodiscard]] float clampCutoff(float hz) const noexcept;
    [[nodiscard]] float safeMaxCutoffHz() const noexcept;

    // ---- RBJ design (no allocation; off-callback; control rate) ---------
    struct BiquadCoeffs { float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f; };
    // Second-order HPF, Butterworth Q for `q`. Returns normalized (a0=1).
    [[nodiscard]] static BiquadCoeffs designHighPass(double sampleRate, double cutoffHz, double q) noexcept;
    // Butterworth section Q for k-th of N sections. noexcept.
    [[nodiscard]] static double butterworthSectionQ(int sectionIndex, int numSections) noexcept;

private:
    struct Section
    {
        BiquadCoeffs current{};   // smoothed applied coeffs
        BiquadCoeffs target{};    // recomputed per block (control rate)
        float s1 = 0.0f;          // DF2T state
        float s2 = 0.0f;
    };

    void recomputeTargets(float cutoffHz) noexcept; // once per block; no alloc
    void clearState() noexcept;                     // no realloc
    void snapCoefficients() noexcept;

    // fixed preallocated storage (no callback allocation)
    std::array<Section, kMaxSections> sections_{};

    double sampleRate_ = 48000.0;
    int maxBlockSize_ = 0;

    SmoothedValue cutoffSmoothed_;          // smoothed cutoff (target atomic)
    std::atomic<int> slopeDb_{kDefaultSlopeDbPerOctave};
    std::atomic<int> numSections_{1};

    float coeffSmooth_ = 0.0f;              // per-sample coefficient smoothing
    bool prepared_ = false;

    // non-copyable (atomics + owned state); virtual dtor in base.
    HighPassFilter(const HighPassFilter&) = delete;
    HighPassFilter& operator=(const HighPassFilter&) = delete;
};

} // namespace radiomic::dsp
