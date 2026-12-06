# Execution Plan --- Real-Time Microphone Processor

## 1. Agent objective

Implement the microphone-processing application described in
`architecture.md`. Deliver a buildable, tested standalone desktop
application with this fixed processing chain:

`High-pass filter → Downward expander → De-esser → Parametric EQ → Compressor → Limiter`

The agent must work in small, verifiable increments. Do not implement
the entire application in one pass. Do not claim a feature is complete
until its tests pass and its behavior is documented.

## 2. Operating rules for the agent

1.  Read `architecture.md` before changing code.
2.  Inspect the repository and existing toolchain before choosing or
    modifying dependencies.
3.  If the repository is empty, initialize a C++20 JUCE project using
    CMake. Pin or otherwise reproducibly specify the JUCE version.
4.  Keep DSP algorithms independent of UI and audio-device code.
5.  Keep the audio callback allocation-free, non-blocking, and
    exception-free.
6.  Add tests with each DSP feature; do not defer all tests until the
    end.
7.  Build and run the relevant tests after each phase.
8.  Record commands, outcomes, assumptions, and unresolved issues in
    `docs/implementation-log.md`.
9.  Do not silently change the chain order or omit a requested module.
10. If a platform-specific requirement cannot be completed in the
    current environment, implement the abstraction, document the
    limitation, and leave a reproducible manual verification procedure.

## 3. Phase 0 --- Repository reconnaissance and project setup

### Tasks

-   Inspect the repository, available compiler, CMake, operating system,
    and existing CI.
-   Confirm whether JUCE is already present. Avoid introducing a second
    framework unnecessarily.
-   Create or normalize the CMake project for C++20.
-   Establish source, test, and documentation directories according to
    `architecture.md`.
-   Add formatting and static-analysis conventions where practical.
-   Add a minimal application target and a test target.

### Acceptance criteria

-   A clean configure and build succeeds.
-   The application launches a basic window.
-   Automated tests can be executed from a documented command.
-   Dependency versions and build prerequisites are documented in
    `README.md`.

### Deliverables

-   Project skeleton.
-   `CMakeLists.txt`.
-   Build/run instructions.
-   Initial implementation log.

## 4. Phase 1 --- Audio engine and device lifecycle

### Tasks

-   Implement `AudioDeviceService` using JUCE audio-device abstractions.
-   Enumerate input/output devices and available channels.
-   Allow explicit microphone input and output selection.
-   Implement start, stop, device-change, and device-disconnect
    handling.
-   Implement a minimal callback that safely copies input to output only
    when monitoring is explicitly enabled.
-   Support variable callback block sizes and active device sample
    rates.
-   Add input/output peak and RMS metering using non-blocking
    publication.
-   Add master mute and global bypass plumbing.

### Acceptance criteria

-   User can select a microphone and see input activity.
-   Start/stop and device switching do not crash.
-   No output monitoring is enabled unexpectedly.
-   No heap allocation, mutex, filesystem operation, or blocking logging
    occurs in the callback.
-   Callback handles zero-length and variable-length blocks safely.
-   Device sample rate and block size are visible in diagnostics.

## 5. Phase 2 --- DSP framework and parameter infrastructure

### Tasks

-   Define the common `DspModule` contract.
-   Implement the ordered `DspProcessor` chain with six stage slots.
-   Add module enable/bypass controls.
-   Implement stable parameter IDs, defaults, ranges, units, and
    validation.
-   Implement safe parameter transfer from UI/control thread to audio
    thread.
-   Implement smoothing utilities for continuous parameter changes.
-   Add finite-value and denormal safeguards.
-   Implement state serialization with a schema version.

### Acceptance criteria

-   The chain processes a signal in the documented order.
-   A bypassed module leaves the signal unchanged within test tolerance.
-   Parameter changes do not create avoidable clicks or data races.
-   Invalid values are clamped or rejected before DSP use.
-   State can be saved, loaded, and round-tripped in tests.
-   No dynamic allocation occurs in the processing callback.

## 6. Phase 3 --- High-pass filter

### Tasks

-   Implement a second-order high-pass biquad.
-   Support a selectable slope using cascaded sections (minimum 12 and
    24 dB/octave).
-   Add cutoff parameter validation against sample rate/Nyquist.
-   Smooth coefficient changes.
-   Add frequency-response and stability tests.

### Acceptance criteria

-   Low frequencies are attenuated according to the selected
    cutoff/slope.
-   Passband behavior is within documented tolerance.
-   No instability or non-finite output at supported sample rates.
-   Bypass and reset work correctly.

## 7. Phase 4 --- Downward expander

### Tasks

-   Implement the envelope detector selected in the architecture
    (document the choice).
-   Implement a downward expansion curve below threshold.
-   Add threshold, ratio, attack, release, and maximum
    attenuation/range.
-   Add gain smoothing and gain-reduction telemetry.
-   Add transfer-curve and time-behavior tests.

### Acceptance criteria

-   Signals above threshold are substantially unaffected.
-   Signals below threshold are attenuated progressively, not
    hard-muted.
-   Maximum attenuation is bounded by the range parameter.
-   Attack/release behavior is stable and does not chatter under a
    steady signal near threshold.
-   Speech-like test signals retain quiet syllables better than a hard
    gate.

## 8. Phase 5 --- De-esser

### Tasks

-   Implement a split-band detector/audio-path design.
-   Add adjustable center frequency, bandwidth, threshold, maximum
    reduction, attack, and release.
-   Keep detector filtering separate from the audible path except for
    its gain-control effect.
-   Add gain-reduction telemetry.
-   Add tests with sibilance-band and non-sibilance-band signals.

### Acceptance criteria

-   Increasing sibilance-band energy triggers gain reduction.
-   Low-frequency energy alone does not cause significant de-essing.
-   Maximum reduction is bounded.
-   Bypass preserves the input.
-   Listening check does not produce obvious lisping at the default
    preset.

## 9. Phase 6 --- Parametric EQ

### Tasks

-   Implement four bands: low shelf, two bell bands, high shelf.
-   Add per-band enable, frequency, gain, and Q.
-   Validate parameter ranges and smooth coefficient updates.
-   Add response tests for boost, cut, shelf, and neutral settings.
-   Add an optional response-curve visualization only after DSP
    correctness is established.

### Acceptance criteria

-   Each band produces the expected response.
-   Neutral settings are effectively flat.
-   Extreme valid settings remain stable.
-   Parameter changes do not produce avoidable clicks.

## 10. Phase 7 --- Compressor

### Tasks

-   Implement a downward compressor with threshold, ratio, attack,
    release, knee, and makeup gain.
-   Implement the documented detector mode; RMS is the default
    recommendation.
-   Implement gain computation in dB with safe linear conversion.
-   Add gain-reduction telemetry.
-   Add static transfer-curve and dynamic-envelope tests.

### Acceptance criteria

-   Signals below threshold are not compressed beyond the defined knee
    behavior.
-   Signals above threshold follow the expected ratio within tolerance.
-   Attack/release response is stable.
-   Makeup gain is applied as specified.
-   No NaN/Inf or callback allocation occurs.

## 11. Phase 8 --- Limiter

### Tasks

-   Implement a sample-peak limiter as the MVP.
-   Add ceiling and release parameters.
-   Add lookahead only if it can be implemented and latency-reported
    correctly; otherwise explicitly defer it.
-   Add output peak and limiter-reduction telemetry.
-   Test impulses, full-scale tones, transients, and rapid level
    changes.

### Acceptance criteria

-   Processed output does not exceed the configured sample-peak ceiling
    in the defined test cases.
-   Limiter recovers smoothly after transients.
-   No instability or non-finite output occurs.
-   Documentation clearly states that MVP limiting is sample-peak, not
    true-peak limiting.

## 12. Phase 9 --- Presets and persistence

### Tasks

-   Implement versioned preset save/load.
-   Include every module parameter and enable state.
-   Add a neutral/default preset and a conservative voice preset.
-   Validate malformed, missing, out-of-range, and unknown fields.
-   Add schema migration tests.
-   Ensure disk access occurs outside the audio callback.

### Acceptance criteria

-   Preset round-trip reproduces all parameter values.
-   Invalid preset files do not crash the application.
-   Unknown future fields are handled safely.
-   Preset loading during playback does not block the audio thread.

## 13. Phase 10 --- User interface and integration

### Tasks

-   Build the main interface with:
    -   Input device/channel selection.
    -   Input and output meters.
    -   Six clearly labeled processing modules.
    -   Per-module bypass and parameter controls.
    -   Gain-reduction meters for dynamics modules.
    -   Master output/monitor level, mute, and global bypass.
    -   Preset selection and save/load.
    -   Device/sample-rate/block-size status and error messages.
-   Poll telemetry at approximately 20--30 Hz.
-   Ensure controls have units, sensible ranges, and useful defaults.
-   Make output monitoring opt-in and clearly indicate the selected
    output device.
-   Add keyboard-accessible controls where practical.

### Acceptance criteria

-   A user can configure a microphone, enable/disable each stage, adjust
    parameters, save/load a preset, and monitor safely.
-   UI interaction does not block or perform DSP on the audio thread.
-   All six requested modules are visible and functional.
-   Device loss/reconfiguration is communicated clearly.

## 14. Phase 11 --- Verification, performance, and release readiness

### Tasks

-   Run all unit and integration tests.
-   Run randomized parameter tests across supported sample rates.
-   Run a long-duration soak test.
-   Measure callback execution time and investigate underruns.
-   Verify variable block sizes and device reconfiguration.
-   Perform listening tests for speech intelligibility, expander
    behavior, de-essing artifacts, compressor pumping, and limiter
    distortion.
-   Review thread safety and callback code for allocation, locks,
    blocking calls, and unsafe shared state.
-   Update README and architecture docs to match actual implementation.
-   Produce reproducible build instructions and a release checklist.

### Acceptance criteria

-   All automated tests pass.
-   No known callback allocations or blocking operations remain.
-   No reproducible crash, NaN/Inf output, or unsafe device-switch
    behavior remains.
-   All limitations are documented.
-   A clean build can be reproduced from the documented instructions.

## 15. Cross-cutting test matrix

Run the relevant DSP and integration tests at each supported sample
rate: 44.1, 48, 88.2, and 96 kHz.

Test with: - Silence and very low-level input. - Speech-like signals
with quiet consonants. - Low-frequency rumble. - Broadband noise. -
Sibilance-band noise and high-frequency bursts. - Steady tones
below/above dynamics thresholds. - Impulses and short transients. -
Full-scale and near-full-scale input. - Rapid parameter changes. -
Minimum, default, and maximum valid parameter values. - Variable
callback block sizes and device reconfiguration.

For every processor, test enabled, bypassed, reset, and re-prepared
states.

## 16. Suggested default parameter starting points

These are conservative starting points for a voice preset, not universal
settings. Make them editable and avoid treating them as a substitute for
listening.

  Stage        Parameter             Initial starting point
  ------------ ------------------- ------------------------
  HPF          Cutoff                                 80 Hz
  HPF          Slope                              12 dB/oct
  Expander     Threshold                           -45 dBFS
  Expander     Ratio                                    2:1
  Expander     Range                      12 dB attenuation
  De-esser     Center frequency                     6.5 kHz
  De-esser     Maximum reduction                       4 dB
  EQ           Bell bands                       0 dB (flat)
  Compressor   Threshold                           -18 dBFS
  Compressor   Ratio                                    3:1
  Compressor   Attack                                 10 ms
  Compressor   Release                               100 ms
  Compressor   Knee                                    Soft
  Limiter      Ceiling                              -1 dBFS

The agent should choose and document sensible attack/release values for
the expander and de-esser, then validate them through tests and
listening. The defaults must not cause audible artifacts on ordinary
speech.

## 17. Final handoff checklist

-   [ ] `architecture.md` matches the delivered design.
-   [ ] `plan.md` phases are completed or explicitly marked deferred
    with reasons.
-   [ ] Build and run instructions are reproducible.
-   [ ] All six DSP stages are implemented and independently testable.
-   [ ] Full-chain tests pass.
-   [ ] Device selection and safe monitoring work.
-   [ ] Presets persist and validate correctly.
-   [ ] Audio callback has no known allocations, locks, blocking I/O, or
    UI work.
-   [ ] Limitations (including sample-peak vs true-peak limiting and any
    missing virtual-mic/plugin output) are explicit.
-   [ ] Implementation log records tests, build commands, and unresolved
    issues.


## 18. Revised MVP scope: standalone, low-latency processor

This section supersedes any broader future-output assumptions for the first release. The MVP is a standalone application for processing a physical microphone and monitoring the processed signal through a selected output device. Plugin formats and virtual-microphone routing are explicitly deferred.

### Performance-first implementation rules

- Use a causal streaming DSP chain; no lookahead in the MVP limiter.
- Do not implement oversampling, linear-phase EQ, convolution, FFT-based processing, or other latency-heavy features in the MVP.
- Use 32-bit float processing and mono internally when possible.
- Keep the callback allocation-free, lock-free in the practical real-time sense, non-blocking, and free of filesystem/UI work.
- Preallocate and reuse all audio buffers.
- Avoid needless buffer copies and channel conversions.
- Smooth parameter changes without recalculating expensive coefficients per sample.
- Keep meter updates out of the audio callback; publish compact snapshots for UI polling.
- Profile optimized/release builds, not debug builds.
- Do not claim zero latency. Distinguish DSP execution time, configured buffer duration, driver-reported latency, and end-to-end round-trip latency.

### Revised Phase 1 — Audio backend and latency controls

In addition to the original Phase 1 tasks:
- Provide backend/device choices appropriate to each OS (Windows: ASIO where available, WASAPI Exclusive/Shared as supported; macOS: CoreAudio).
- Expose buffer sizes supported by the active backend, including 32, 64, 128, and 256 samples where available.
- Suggest 64 samples as the initial stability/latency compromise; allow 32 samples as an advanced option.
- Report active sample rate, buffer size, backend, and available latency information.
- Do not silently fall back to a different device or routing mode without notifying the user.

**Acceptance:** the user can select an input and output device, choose a supported buffer size, see the active configuration, and recover safely from unsupported settings or device loss.

### Revised Phase 11 — Performance verification

Add the following required benchmarks:
- Release-build benchmark of the full six-stage chain at 48 kHz with 32-, 64-, 128-, and 256-sample blocks where supported.
- Record average and worst-case callback execution time, CPU usage, and underruns/dropouts.
- Run a sustained soak test with all six modules enabled.
- Verify that parameter automation and UI meter refresh do not cause callback deadline misses.
- Inspect the callback and all called functions for allocation, locks, blocking I/O, logging, and unbounded work.
- Record test machine, OS, audio backend/driver, interface, sample rate, block size, and test duration with every performance result.

**Acceptance:** no repeatable dropouts in the documented test conditions; callback execution retains meaningful headroom below the block deadline; no known callback allocations or blocking operations. Do not enforce a universal CPU percentage across different hardware.

### Revised default configuration

- Suggested sample rate: 48 kHz, subject to device-native support.
- Suggested buffer: 64 samples.
- Advanced low-latency buffer: 32 samples when supported and stable.
- Internal sample format: 32-bit float.
- Internal processing: mono for a mono microphone.
- Limiter: sample-peak, no lookahead.
- Oversampling: disabled/not implemented in MVP.
- Monitoring: opt-in, with explicit output selection and master mute.

These are starting defaults. The application must communicate that smaller buffers can cause dropouts on systems that cannot meet the tighter scheduling deadline.
