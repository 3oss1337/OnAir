// Phase 1 — MeteringService (architecture §4): lock-free publication of
// peak/RMS. Audio thread publishes via relaxed atomics; UI/diagnostics read
// snapshots at modest rate (20-30 Hz). No allocation, no locks, no blocking.

#pragma once

#include <atomic>
#include <cmath>

namespace radiomic
{

struct MeterSnapshot
{
    float peak = 0.0f;
    float rms = 0.0f;
};

// Single lock-free meter (peak + RMS). Trivially safe: one writer (audio),
// any number of readers. `memory_order_relaxed` is sufficient for telemetry.
class AtomicMeter
{
public:
    void publishPeak(float p) noexcept { peak_.store(sanitize(p), std::memory_order_relaxed); }
    void publishRms(float r) noexcept { rms_.store(sanitize(r), std::memory_order_relaxed); }

    [[nodiscard]] float peak() const noexcept { return peak_.load(std::memory_order_relaxed); }
    [[nodiscard]] float rms() const noexcept { return rms_.load(std::memory_order_relaxed); }

    [[nodiscard]] MeterSnapshot snapshot() const noexcept { return {peak(), rms()}; }

    void reset() noexcept
    {
        peak_.store(0.0f, std::memory_order_relaxed);
        rms_.store(0.0f, std::memory_order_relaxed);
    }

private:
    static float sanitize(float v) noexcept
    {
        if (!std::isfinite(v) || v < 0.0f)
            return 0.0f;
        return v;
    }

    std::atomic<float> peak_{0.0f};
    std::atomic<float> rms_{0.0f};
};

class MeteringService
{
public:
    AtomicMeter input;
    AtomicMeter output;

    void reset() noexcept
    {
        input.reset();
        output.reset();
    }
};

} // namespace radiomic
