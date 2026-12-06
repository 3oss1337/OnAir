# RadioMic

A standalone, low-latency microphone processor. Capture a live microphone,
process it, and optionally monitor the result through a chosen output device —
all locally, no cloud. **C++20 + JUCE.**

The architectural source of truth is [`docs/architecture.md`](docs/architecture.md);
the sequential plan is [`docs/plan.md`](docs/plan.md); progress is in
[`docs/implementation-log.md`](docs/implementation-log.md).

## Features

**Implemented today (Phases 0–1):**

- **Standalone JUCE application** — opens a window; no plugin/virtual-mic
  output in this version. (`RadioMic.exe`)
- **Audio device management** — enumerate audio backends, input/output
  devices, hardware channels, sample rates, and buffer sizes; **explicit**
  microphone + output selection; no loopback auto-selection; no silent
  fallback; start / stop; device-change + disconnect handling; safe re-prepare.
- **Real-time audio engine** — a single streaming callback on the audio
  thread; **nothing allocates, locks, blocks, or does I/O inside it**;
  32-bit float; mono internally; optional stereo output; variable block
  sizes; zero-length and short blocks handled; non-finite (NaN/Inf) input
  sanitized; safe bypass/failure path.
- **Safe monitoring** — output monitoring is **opt-in**; **master mute**;
  **global bypass** plumbing; **master output gain**; conservative output
  ceiling; safe passthrough only (no DSP yet); no feedback-by-default.
- **Input conditioning** — choose a physical input channel or mix inputs to
  mono; silence on unconnected channels; finite-value guard.
- **Lock-free metering** — input + output **peak and RMS**, published via
  atomics and read by the UI at ~25 Hz; never blocks audio.
- **Diagnostics** — backend, device, active sample rate, block size, channel
  counts, callback count, last/worst callback duration, error counts; clear
  messages when no device is available.
- **Small buffer support** — 32 / 64 / 128 / 256 samples where the backend
  supports them; suggested 64, 32 advanced; smaller = lower latency, higher
  dropout risk; device-native sample rate.
- **DSP framework** � ordered six-stage `DspProcessor`, common `DspModule` contract, fixed chain, per-module bypass + global bypass, **no concrete effects yet**.`r`n- **Parameter infrastructure** � stable IDs, validated ranges/defaults/units, lock-free atomic transfer, smoothing, finite/denormal guards, **versioned JSON** state. `r`n- **Clean C++20 CMake build**, **pinned JUCE 9.0.6**, automated **CTest** suite. Real-time constraints are honored (no allocations, locks, or I/O on
  the audio thread). 

**Roadmap (not yet implemented; see `docs/plan.md`, one phase at a time):**
a fixed six-stage chain — **HPF → Downward expander → De-esser → Parametric
EQ → Compressor → Limiter** — with a common `DspModule` contract, validated
parameters, smoothing, gain-reduction telemetry, a versioned parameter store,
and presets; full UI; sample-peak limiter (no lookahead, not true-peak);
performance verification. Nothing here claims those DSP stages are done yet.

## Build

Requires a C++20 compiler (MSVC 2022 on Windows / Xcode Clang on macOS),
**CMake ≥ 3.22**, and network on first configure to fetch the pinned JUCE
**9.0.6** source archive. 

```sh
cmake -S . -B build
cmake --build build --config Release
```

Windows (MSVC 2022) explicitly:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

or `cmake --preset windows-msvc && cmake --build --preset windows-msvc`.

Output app: `build/.../RadioMic.exe` (Windows) / `RadioMic` (macOS).

## Run tests

```sh
ctest --test-dir build -C Release --output-on-failure
```

(or `ctest --test-dir build --output-on-failure` on single-config generators;
tests can also run the built `radiomic_tests` / `passthrough_tests` binaries
directly.)

## Run

Launch the app. Pick a **backend**, **microphone**, and **output**, choose a
buffer, press **Start**. Monitoring stays **off** and **muted** until you
enable it; **use headphones** when monitoring to avoid acoustic feedback.
No device? The app stays usable and shows a clear status.

## Dependencies

- **JUCE 9.0.6** (pinned; `FetchContent`; SHA-256 verified) — only
  third-party framework. **C++20.** **CMake ≥ 3.22.** No other libraries.

## Layout

```
CMakeLists.txt  CMakePresets.json
source/   App/ Audio/ DSP/ Parameters/ Presets/ UI/ Diagnostics/
Tests/    Audio/ DSP/ State/ Integration/
docs/     architecture.md plan.md implementation-log.md
```

## Platforms

Windows + macOS (JUCE); Windows backend selection exposes what the driver
supports (no silent fallback). ASIO is **not** enabled in this build (no ASIO
SDK); CoreAudio on macOS. Hardware verification is a documented manual step.

## Notes

MVP limiting (when added) is **sample-peak, not true-peak**; no lookahead.
See `docs/implementation-log.md` for exact status, limitations, and test
results. 
