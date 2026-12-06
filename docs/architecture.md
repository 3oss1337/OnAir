# Architecture --- Real-Time Microphone Processor

## 1. Purpose

Build a low-latency microphone processor that accepts a live microphone
input, processes it through a configurable vocal chain, and exposes the
processed signal to the operating system and/or a supported audio host.

The initial release is a **standalone desktop application**. The design
should keep the DSP engine independent of the UI and audio-device layer
so that a VST3/AU plugin or virtual-microphone integration can be added
later without rewriting the processing algorithms.

## 2. Initial assumptions and product boundaries

-   Target implementation: C++20 with JUCE.
-   Initial platforms: Windows and macOS. Keep platform-specific code
    behind interfaces; Linux can be added later.
-   Audio I/O: JUCE audio device abstraction, selectable input/output
    devices and channels.
-   Initial delivery: standalone application with live input monitoring,
    presets, bypass, meters, and parameter controls.
-   Processing: mono microphone input internally; optional stereo
    output/monitor path.
-   Sample rates: support common device rates (at minimum 44.1, 48,
    88.2, and 96 kHz), using the active device rate rather than assuming
    a fixed rate.
-   Block sizes: support variable callback block sizes; do not assume a
    fixed number of samples per callback.
-   No cloud dependency. All audio processing is local.
-   No automatic gain control or noise suppression in the first release;
    these are distinct features and should not be silently mixed into
    the requested chain.

If the product owner later chooses a different platform, plugin format,
or virtual-microphone mechanism, preserve the DSP and parameter
interfaces and replace only the relevant adapters.

## 3. Functional requirements

The processing chain must provide the following modules:

1.  **High-pass filter (HPF):** remove low-frequency rumble and handling
    noise. Adjustable cutoff and slope/order.
2.  **Downward expander:** attenuate signals below a threshold without
    abruptly gating the microphone. Adjustable threshold, ratio, attack,
    release, and range/floor.
3.  **De-esser:** reduce excessive sibilance. Prefer a split-band design
    initially: detect energy in an adjustable sibilance band and apply
    controlled attenuation to that band. Expose frequency, bandwidth,
    threshold, amount/range, attack, and release.
4.  **Equalizer:** parametric EQ with at least
    high-pass/low-pass-capable filter types where appropriate, low
    shelf, high shelf, and multiple bell bands. HPF remains a distinct
    module in the main chain.
5.  **Compressor:** downward compression with threshold, ratio, attack,
    release, knee, and makeup gain. Include a detector mode selector if
    practical (peak/RMS).
6.  **Limiter:** final peak-control stage with ceiling, release, and
    optional lookahead. It must prevent output overs from the processed
    signal within the defined digital ceiling.

Every module must have enable/bypass, sensible defaults, parameter
validation, and automation-ready parameter identifiers.

## 4. High-level architecture

``` text
Microphone / Audio Device
        |
        v
Audio Input Adapter
        |
        v
Input Conditioning (channel selection, mono conversion, finite-value guard)
        |
        v
DSP Processing Graph
  1. High-pass filter
  2. Downward expander
  3. De-esser
  4. Parametric EQ
  5. Compressor
  6. Limiter
        |
        +------> Output Metering / Clip & Reduction Telemetry
        |
        v
Output Routing / Monitor Gain
        |
        +------> Audio Device Output (optional monitoring)
        +------> Future Virtual Microphone / Plugin Output Adapter

UI Thread <---- parameter/state messages ----> Audio Engine
```

### 4.1 Main modules

  -----------------------------------------------------------------------
  Module                              Responsibility
  ----------------------------------- -----------------------------------
  `App`                               Application lifecycle, window,
                                      dependency wiring

  `AudioDeviceService`                Device enumeration, selection,
                                      start/stop, sample-rate and
                                      block-size reporting

  `AudioEngine`                       Owns the callback and coordinates
                                      input, DSP graph, meters, and
                                      output

  `DspProcessor`                      Processes a block through the
                                      configured ordered chain

  `DspModule`                         Common module contract: prepare,
                                      reset, process, parameters/state

  `ParameterStore`                    Validated parameter definitions,
                                      stable IDs, defaults, serialization

  `PresetService`                     Save/load user presets and factory
                                      presets

  `MeteringService`                   Lock-free publication of peak/RMS,
                                      gain reduction, and clip state

  `Ui`                                Controls and meters; never performs
                                      DSP in the UI thread

  `Diagnostics`                       Audio device errors, underruns,
                                      invalid parameter/state diagnostics
  -----------------------------------------------------------------------

## 5. DSP design

### 5.1 Common DSP contract

Each processor should implement a small, testable interface conceptually
equivalent to:

``` cpp
class DspModule {
public:
    virtual ~DspModule() = default;
    virtual void prepare(const ProcessSpec& spec) = 0;
    virtual void reset() = 0;
    virtual void process(AudioBlock& block) noexcept = 0;
    virtual void setParameter(ParameterId id, float value) noexcept = 0;
};
```

The concrete API may use JUCE types, but keep UI and device-specific
types out of individual DSP algorithms. `prepare` is called when sample
rate, maximum block size, or channel configuration changes. `reset`
clears filter/detector state without reallocating.

### 5.2 Processing order

Use this default order:

`HPF → Expander → De-esser → EQ → Compressor → Limiter`

Rationale: - HPF removes subsonic/handling energy before level
detection. - Expander reduces low-level room noise before compression. -
De-esser controls sibilance before broadband compression can exaggerate
it. - EQ shapes tone before compression. - Compressor controls vocal
dynamics. - Limiter is last and protects the output ceiling.

The order must be represented centrally and documented. Do not allow
arbitrary reordering in the first release. A later advanced mode may
support reorderable nodes after stability and latency are established.

### 5.3 HPF

-   Implement a stable second-order high-pass biquad initially, with
    selectable cascaded stages for steeper slopes (e.g. 12/24 dB per
    octave).
-   Use a well-tested coefficient design (RBJ cookbook or JUCE DSP
    utilities).
-   Smooth coefficient/parameter changes to avoid zipper noise and
    clicks.
-   Validate cutoff below Nyquist with a safe upper bound.

### 5.4 Downward expander

-   Use an envelope detector (peak or RMS; choose and document one for
    MVP).
-   For input level below threshold, apply a downward expansion curve
    rather than a hard gate.
-   Expose threshold, ratio, attack, release, and maximum
    attenuation/range.
-   Use a gain smoother to prevent chatter and abrupt transitions.
-   The range parameter must cap attenuation so quiet syllables are not
    completely removed.
-   Include detector/gain-reduction telemetry for tuning.

### 5.5 De-esser

-   MVP: split-band de-esser. Filter a configurable sibilance band into
    a detector path, estimate its envelope, and apply gain reduction to
    the corresponding audio band.
-   Provide adjustable center frequency and bandwidth; a practical
    starting search range is approximately 4--10 kHz, but do not
    hard-code this as the only usable range.
-   Expose threshold, maximum reduction, attack, and release.
-   Ensure detector filtering does not itself alter the audible signal;
    only the gain-control path is used for detection.
-   Avoid excessive reduction and provide a useful default that is
    subtle.
-   Keep the detector and audio-path design encapsulated so a wideband
    mode can be added later.

### 5.6 Parametric EQ

-   MVP: 4-band parametric EQ: low shelf, two bell bands, high shelf.
-   Per band: enable, frequency, gain, Q; validate frequency and Q.
-   Use stable biquad filters and smooth parameter changes.
-   Provide a frequency-response display if feasible, but correctness
    and audio stability take priority.

### 5.7 Compressor

-   Downward compressor with threshold, ratio, attack, release, knee,
    and makeup gain.
-   Use a documented detector (RMS recommended for smoother vocal
    leveling; peak mode may be added).
-   Implement gain computer in dB and convert to linear gain safely.
-   Smooth gain changes; avoid denormal and non-finite values.
-   Meter gain reduction independently from output level.

### 5.8 Limiter

-   True-peak limiting is not required for MVP; implement a robust
    sample-peak limiter first and state this limitation in the UI/docs.
-   Expose ceiling and release; optional lookahead can be implemented if
    it can be done without unstable latency or excessive complexity.
-   If lookahead is used, report latency accurately and compensate
    monitor/output paths where applicable.
-   The limiter must be the final dynamics stage and must not allow
    sample values beyond the configured ceiling in normal operation.
-   Add tests for impulses, full-scale tones, transients, and rapid
    level changes.

## 6. Real-time audio constraints

The audio callback is a real-time critical path.

**Must not occur in the callback:** - Heap allocation/deallocation or
container resizing. - Mutex locking, blocking waits, filesystem access,
logging that may block, or UI calls. - Device enumeration or
configuration changes. - Unbounded loops or expensive graph
construction. - Throwing exceptions.

**Required practices:** - Allocate buffers and prepare processors before
starting/reconfiguring the stream. - Use atomics or a bounded lock-free
mechanism for parameter and meter communication. - Smooth parameters
that can change during playback. - Publish meter snapshots without
blocking the audio thread. - Handle variable block sizes and device
reconfiguration safely. - Guard against NaN/Inf and denormal performance
issues. - Provide a safe bypass/failure path if a module encounters
invalid state. - Measure callback execution time and underruns under
load.

Parameter updates should be validated off the audio thread and delivered
using atomics or a carefully designed message mechanism. Avoid reading
and writing a multi-field parameter structure concurrently without a
coherent snapshot strategy.

## 7. State, presets, and parameter model

-   Every parameter has a stable string ID, display name, unit, range,
    step/skew where relevant, default, and validation rule.
-   Store parameters in a versioned state document (JSON or JUCE
    ValueTree/XML). Choose one canonical format and document it.
-   Presets include all module parameters and enable states.
-   Loading a preset must validate and clamp values; malformed or
    unknown fields must not crash the app.
-   Include a schema version and migration path.
-   Save/load operations happen outside the audio callback.
-   Include at least one neutral/default preset and one conservative
    voice preset.

Suggested module IDs: `hpf`, `expander`, `deesser`, `eq`, `compressor`,
`limiter`.

## 8. User interface

The UI should prioritize safe operation while speaking:

-   Input device and channel selector.
-   Input level meter and output level meter.
-   Per-module enable/bypass.
-   Clearly grouped controls with units and useful ranges.
-   Gain-reduction meters for expander, de-esser, compressor, and
    limiter.
-   Master output/monitor control and mute.
-   Preset selector with save/load.
-   Audio status: selected device, sample rate, block size, input
    connected, clipping/underrun warning.
-   Global bypass.
-   Reset-to-default per module and global reset.

Do not use the UI thread to process audio. UI polling should read
snapshots at a modest refresh rate (e.g. 20--30 Hz), not on every audio
sample.

## 9. Error handling and safety

-   No input device: show actionable status and keep the application
    usable.
-   Device disconnect/reconfigure: stop safely, re-prepare the chain,
    then restart.
-   Invalid preset: reject or recover with defaults and a clear message.
-   Invalid parameter: clamp/reject before it reaches DSP.
-   Output mute and global bypass must work immediately and predictably.
-   Prevent accidental feedback by making input and output routing
    explicit; do not automatically select a loopback device as
    microphone input.
-   Include a conservative output ceiling and a master mute.
-   Avoid claiming broadcast/true-peak compliance unless separately
    measured and implemented.

## 10. Observability and diagnostics

Expose internal measurements for tests and optional diagnostics: -
Input/output sample peak and RMS. - Per-stage gain reduction. - Limiter
activity and output ceiling violations. - Audio callback duration /
maximum duration. - Underrun/xrun counts where available. - Active
sample rate and block size.

Diagnostics must be rate-limited and must never block the callback.

## 11. Testing strategy

### Unit tests

-   Filter frequency response and stability at supported sample rates.
-   Expander transfer curve and attack/release behavior.
-   De-esser reduction when sibilance-band energy increases.
-   EQ response at representative frequencies and gains.
-   Compressor static curve and time constants.
-   Limiter ceiling behavior and release recovery.
-   Parameter clamping, state serialization, migration, malformed state
    handling.

### Integration tests

-   Full chain with generated speech-like signals, tones, noise, and
    transients.
-   Module bypass preserves signal within numerical tolerance.
-   No NaN/Inf output across randomized valid parameter settings.
-   Device start/stop and reconfiguration.
-   Variable callback block sizes.
-   Preset round-trip.
-   Long-duration soak test.

### Listening tests

-   Speech intelligibility and naturalness.
-   Expander does not truncate word beginnings/endings.
-   De-esser reduces sibilance without lisping.
-   Compressor does not pump excessively.
-   Limiter does not audibly distort under expected use.

## 12. Suggested repository structure

``` text
/
├── CMakeLists.txt
├── README.md
├── docs/
│   ├── architecture.md
│   └── plan.md
├── Source/
│   ├── App/
│   ├── Audio/
│   │   ├── AudioDeviceService.*
│   │   ├── AudioEngine.*
│   │   └── AudioCallback.*
│   ├── DSP/
│   │   ├── DspModule.h
│   │   ├── DspProcessor.*
│   │   ├── HighPassFilter.*
│   │   ├── DownwardExpander.*
│   │   ├── DeEsser.*
│   │   ├── ParametricEQ.*
│   │   ├── Compressor.*
│   │   └── Limiter.*
│   ├── Parameters/
│   ├── Presets/
│   ├── UI/
│   └── Diagnostics/
└── Tests/
    ├── DSP/
    ├── State/
    └── Integration/
```

## 13. Definition of done for the architecture

-   DSP is independent from UI and device management.
-   The six requested stages exist as separate modules in the specified
    order.
-   All modules support prepare/reset/process/bypass and validated
    parameters.
-   The audio callback meets real-time constraints.
-   State and presets are versioned and robust to invalid input.
-   Tests cover each DSP module and the complete chain.
-   The standalone application can select a microphone, process it,
    meter it, and optionally monitor the result without feedback by
    default.


## 14. Standalone low-latency performance profile

### Product scope

The first release is a standalone microphone processor with direct microphone input and headphone/speaker monitoring. It is not a plugin host and does not implement a virtual microphone in the initial release. Keep the DSP engine independent so other output adapters can be added later, but do not spend MVP effort on them.

### Platform and audio backend

- Use JUCE for application and device abstraction, but expose backend selection and diagnostics.
- On Windows, investigate ASIO when a compatible driver is available and WASAPI Exclusive where appropriate. Retain WASAPI Shared as a compatibility fallback.
- On macOS, use CoreAudio through JUCE.
- Never promise a particular latency based only on buffer size; report the configured buffer and measured/driver-reported latency where available.
- Let the user select input and output devices explicitly. Avoid silently selecting loopback or unrelated devices.
- Start with 48 kHz as the suggested default, but use the device's supported native rate when appropriate. Do not force sample-rate conversion without a reason.

### Latency policy

The product objective is minimum practical end-to-end monitoring latency, not a misleading claim of zero latency.

- Offer small buffer choices such as 32, 64, 128, and 256 samples when supported by the selected backend/device.
- Default to 64 samples for a balance of stability and responsiveness; allow 32 samples as an advanced low-latency option.
- Explain that smaller buffers reduce buffering delay but increase CPU scheduling pressure and dropout risk.
- Measure and display input/output latency when the backend reports it. Clearly label estimates versus measured values.
- Do not add lookahead to the MVP limiter. Use a non-lookahead sample-peak limiter and document its limitations.
- Do not introduce oversampling, linear-phase filters, convolution, FFT processing, or other latency-heavy techniques in the MVP.
- Keep all processing causal and streaming, with state carried between blocks.

### CPU and callback policy

- Use 32-bit floating-point audio processing unless a measured requirement justifies another format.
- Process a mono microphone signal internally when the selected input is mono. Avoid needless channel duplication and buffer copies.
- Reuse preallocated buffers and processor state. No allocation, deallocation, mutex, blocking wait, filesystem access, UI call, or unbounded logging in the audio callback.
- Avoid per-sample transcendental functions where coefficients or lookup/approximation methods can be computed less frequently without audible penalty.
- Update filter coefficients at parameter-change/control rates, then smooth transitions; do not redesign coefficients on every sample.
- Use efficient envelope followers and gain computers for expander, de-esser, compressor, and limiter.
- Do not add worker threads to the audio path unless profiling proves they are needed; cross-thread synchronization can increase jitter.
- Keep UI meter refresh independent of audio processing (approximately 20–30 Hz) and publish telemetry through atomics or a bounded lock-free snapshot mechanism.
- Profile release builds on representative hardware. Debug-build CPU measurements are not acceptance evidence.

### Performance acceptance tests

- Benchmark the complete chain with all six modules enabled at 48 kHz and 64-sample blocks, then repeat at 32, 128, and 256 samples where supported.
- Record average and worst-case callback execution time, deadline misses/underruns, and CPU use over a sustained test.
- Test all modules enabled with realistic parameter settings and rapid but valid parameter changes.
- Run a long-duration soak test and verify no growing memory use, callback allocation, or recurring dropout.
- Do not define a universal CPU percentage as the sole pass/fail criterion; report test CPU, operating system, backend, sample rate, block size, and hardware.
- A practical initial engineering goal is DSP execution comfortably below the callback deadline, with headroom for operating-system scheduling. Treat any numeric CPU target as hardware-specific, not a guarantee.

### Monitoring and feedback protection

- Make direct monitoring opt-in and show the selected output device.
- Provide a master mute and output level control.
- Warn users about acoustic feedback when microphone and speakers are active; recommend headphones for live microphone monitoring.
- Do not add an intentional delay to prevent feedback. Feedback prevention is a routing and monitoring-level concern.

### Revised definition of done

- Standalone microphone input-to-output monitoring works on the target operating systems.
- The six DSP stages operate in a causal, streaming chain without lookahead or oversampling in the MVP.
- User-selectable low buffer sizes are exposed only when supported by the backend.
- Measured/driver-reported latency and test conditions are reported honestly.
- Release-build profiling demonstrates adequate callback headroom and no repeatable dropouts on the documented test system.
- The application does not claim zero latency or universal CPU usage.
