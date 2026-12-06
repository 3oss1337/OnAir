# OnAir

A standalone, low-latency microphone processor. Capture a live microphone,
process it, and optionally monitor the result through a chosen output device -
all locally, no cloud. **C++20 + JUCE.**

The architectural source of truth is [`docs/architecture.md`](docs/architecture.md);
the sequential plan is [`docs/plan.md`](docs/plan.md); progress is in
[`docs/implementation-log.md`](docs/implementation-log.md).

## Features

**Implemented (Phases 0-11 + hardening):**

- **Standalone JUCE application** - opens a window; no plugin/virtual-mic
  output in this version. (`OnAir.exe`)
- **Audio device management** - enumerate audio backends, input/output
  devices, hardware channels, sample rates, and buffer sizes; **explicit**
  microphone + output selection; no loopback auto-selection; no silent
  fallback; start / stop; device-change + disconnect handling; safe re-prepare;
  driver-reported latency display.
- **Real-time audio engine** - a single streaming callback on the audio
  thread; **nothing allocates, locks, blocks, or does I/O inside it**;
  32-bit float; mono internally; optional stereo output; variable block
  sizes; zero-length and short blocks handled; non-finite (NaN/Inf) input
  sanitized; safe bypass/failure path; DSP skipped while muted.
- **Six-stage vocal chain** - high-pass filter, downward expander, de-esser,
  parametric EQ, compressor, sample-peak limiter, in that fixed order.
- **Safe monitoring** - output monitoring is **opt-in**; **master mute**;
  **global bypass**; **master output gain**; conservative output ceiling.
- **Input conditioning** - choose a physical input channel or mix inputs to
  mono; silence on unconnected channels; finite-value guard.
- **Lock-free metering** - input + output **peak and RMS**, plus per-module
  gain reduction, published via atomics and read by the UI at ~25 Hz.
- **Diagnostics** - backend, device, active sample rate, block size, channel
  counts, latency, callback count, last/worst callback duration, error counts.
- **UI** - six clearly labeled module panels with sliders for every parameter,
  per-module enable/bypass and reset, gain-reduction meters, **EQ response
  curve**, preset browser with save/load/delete, neutral + conservative voice
  presets, device selectors, **undo (Ctrl+Z)**.
- **Presets** - versioned JSON state, validated and clamped on load;
  malformed/unknown fields are safe.
- **Clean C++20 CMake build**, **pinned JUCE 9.0.6**, automated **CTest**
  suite (13 tests).

**Roadmap / limitations (documented, not claimed as done):**

- **No virtual-microphone device** - other apps cannot select OnAir as a
  microphone without a separate virtual cable driver. See
  [`docs/virtual-microphone.md`](docs/virtual-microphone.md).
- **Limiter** - 4x-oversampled **true-peak estimation** with lookahead; it
  is not certified ITU-R BS.1770 true-peak limiting. Lookahead adds latency,
  reported in the diagnostics line.
- **No linear-phase, convolution, or FFT processing** - by design, to keep
  latency and CPU low.
- **ASIO is not enabled** in this build (no ASIO SDK); WASAPI/DirectSound on
  Windows, CoreAudio on macOS (macOS build unverified).
- Hardware audio verification and listening tests are manual steps.

## Build

Requires a C++20 compiler (MSVC 2022 on Windows / Xcode Clang on macOS),
**CMake >= 3.22**, and network on first configure to fetch the pinned JUCE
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

or `cmake --preset windows-msvc; cmake --build --preset windows-msvc`.

Output app: `build/.../OnAir.exe` (Windows) / `OnAir` (macOS).

## Virtual microphone (optional)

OnAir does not create a system microphone by itself - Windows only exposes a mic if a driver creates one. To use the processed voice in other apps (Discord, Zoom, OBS, browsers), install a virtual audio cable such as **VB-CABLE**:

- Origin: **www.vb-cable.com** (VB-Audio). VB-CABLE is **donationware** - all participations are welcome.
- Install it from the official site with administrator rights, then reboot. The package may be copied as-is, but it must not be bundled into another installer without the author's agreement, so OnAir does not ship it.
- In OnAir: output = `CABLE In 16 Ch (VB-Audio Virtual Cable)` (older versions: `CABLE Input`), enable **Output to virtual mic**, **Monitor output**, and unmute.
- In the other app: microphone = `CABLE Output (VB-Audio Virtual Cable)`.
- To hear yourself while doing this: enable "Listen to this device" on the `CABLE Output` recording device.

Use headphones to avoid feedback.

## Installer

`installer/OnAir.iss` builds a per-user Windows installer with Inno Setup 6:

```powershell
ISCC installer/OnAir.iss
```

Output: `installer/Output/OnAir-Setup-<version>.exe`. VB-CABLE is **not** bundled (its donationware license requires a distribution agreement with VB-Audio); the installer only offers to open its official download page. Installer output is gitignored - attach it to a GitHub release instead of committing it.

## Run tests

```sh
ctest --test-dir build -C Release --output-on-failure
```

(or `ctest --test-dir build --output-on-failure` on single-config generators;
individual test binaries such as `radiomic_tests`, `hpf_tests`,
`virtual_mic_tests`, `chain_tests`, and `benchmark` can also be run directly.)

## Run

Launch the app. Pick a **backend**, **microphone**, **input channel** and
**output**, choose a buffer, press **Start**. Monitoring stays **off** and
**muted** until you enable it; use **headphones** when monitoring to avoid
acoustic feedback. The banner at the top always shows the monitoring state.

To route the processed voice to other apps, select a virtual cable as output
(see `docs/virtual-microphone.md`); no driver ships with this project.

## Dependencies

- **JUCE 9.0.6** (pinned; `FetchContent`; SHA-256 verified) - only
  third-party framework. **C++20.** **CMake >= 3.22.** No other libraries.

## Layout

```
CMakeLists.txt  CMakePresets.json
source/   App/ Audio/ DSP/ Parameters/ Presets/ UI/ Diagnostics/
Tests/    Audio/ DSP/ State/ Integration/
docs/     architecture.md plan.md implementation-log.md release-checklist.md virtual-microphone.md
```

## Platforms

Windows 11 verified for build/tests; macOS via JUCE/CoreAudio is untested.
ASIO is not enabled (no SDK).

## Notes

MVP limiting is **sample-peak, not true-peak**, with no lookahead. See
`docs/implementation-log.md` for exact status, limitations, and test results.
