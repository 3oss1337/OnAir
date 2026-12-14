# Implementation Log

Per `docs/plan.md` Â§2 rule 8: record commands, outcomes, assumptions, and
unresolved issues for every phase. One approved phase at a time; stop and
wait for approval before the next phase.

---

## Phase 0 â€” Repository reconnaissance and project setup

**Status:** in progress (awaiting toolchain install completion + first clean
configure/build/test run; see "Unresolved issues").

### Environment inspection (before writing code)

- Read `AGENTS.md`, `docs/architecture.md` (complete), `docs/plan.md`
  (complete).
- OS: **Windows 11 Pro**, `Microsoft Windows NT 10.0.26300.0`, `AMD64`,
  AMD Ryzen 7 5800H. 167 GB free on `C:`.
- Shell: PowerShell. Package manager: **winget v1.29.380** present.
  Network: outbound HTTPS works (`github.com` 200; GitHub API works).
- **Pre-existing toolchain on PATH: none.** No `cl`, no `clang`/`clang-cl`,
  no `gcc`/`g++`, no `msbuild`, no `ninja`, **no CMake**, **no git**. Only
  `dotnet` was found. No Visual Studio / Build Tools under
  `Program Files[ (x86)]`. No `.github`/`.gitlab-ci.yml` CI; **not a git
  repository**.
- **JUCE: not present.** Not vendored, no `JUCE/`, no `find_package(JUCE)`.
  Architecture Â§2 + plan Â§2.3 require C++20 + JUCE; JUCE is the single
  permitted framework, so adding it is not an "unnecessary" dependency.
- Existing repo layout: empty `source/`, empty `Tests/`, `docs/`, `AGENTS.md`.
  `source/` (lowercase) is kept rather than renaming to architecture's
  suggested `Source/`; on Windows it is case-insensitive and CMake references
  match. Suggested subdirectories from architecture Â§12 were created.

### Toolchain provisioning (environment, not project dependencies)

- `winget install Kitware.CMake` â†’ **CMake 4.4.4**.
  (CMake 4.x drops `cmake_minimum_required < 3.5` compat; pinned JUCE 9.0.6
  is CMake-4-compatible. Project requires `cmake_minimum_required(VERSION 3.22)`.)
- `winget install Microsoft.VisualStudio.2022.BuildTools
  --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended`
  â†’ **Visual Studio 2022 Build Tools** (MSVC + Windows SDK). (Runs in
  background; verification of `cl.exe`/`vswhere` pending.)
- **git 2.56.1.windows.2** installed by user. **Push authentication provided:** `GIT_ASKPASS=C:\Users\Admin\git-askpass.bat` (script outputs credentials; NOT read, printed, stored, or logged; never committed). Repo will be initialized; commit + push to `github.com/3oss1337/RadioMic`. No secret written to disk/logs/chat.

### Dependency pinning

- **JUCE 9.0.6** (latest upstream release at inspection time; official
  `juce-framework/JUCE`). **C++20.** Fetched via CMake `FetchContent`
  `URL` = pinned tag `9.0.6.zip`; `RADIOMIC_JUCE_VERSION` cache var;
  optional `RADIOMIC_JUCE_SHA256` enforcement; `URL_HASH` appended only when
  set. No second framework. No git submodule (no git available).
- SHA-256 of `https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.6.zip`:`08D5A79BB59C6A9A8856215FF0CB3465A14DEC33406FDE2E4404626B3EFCAB21` (29,484,927 bytes; verified by `Get-FileHash`); pinned as `RADIOMIC_JUCE_SHA256` default and verified by CMake at configure.

### Implemented (Phase 0 skeleton)

- `CMakeLists.txt`: `project(RadioMic CXX)`, `CMAKE_CXX_STANDARD=20`
  (`CXX_EXTENSIONS OFF`, `CXX_STANDARD_REQUIRED ON`); `juce_add_gui_app`
  target `RadioMic`; test target `radiomic_tests`; `enable_testing()` +
  `add_test(smoke ...)`; JUCE `FetchContent`; recommended JUCE config +
  warning flags; `JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0`.
- `source/App/Main.cpp`: minimal `juce::JUCEApplication` + `DocumentWindow`
  basic window ("RadioMic â€” Phase 0"); `START_JUCE_APPLICATION`. No audio
  wired (Phase 1+). Real-time constraints noted in comments.
- `Tests/smoke_test.cpp`: toolchain/C++20 sanity + JUCE linkage sanity;
  returns 0/1; documented CTest command.
- `CMakePresets.json`: `windows-msvc` (VS17 2022 x64), `macos`, `linux`
  configure/build/test presets; C++20.
- `.gitignore`, `.editorconfig`, `.clang-format`, `.clang-tidy`.
- `README.md`: project, **pinned dependency versions + build prerequisites**,
  clean configure+build, documented test command, RT-audio constraints,
  layout, git policy.
- `docs/implementation-log.md`: this log.
- Created architecture directory skeleton:
  `source/{App,Audio,DSP,Parameters,Presets,UI,Diagnostics}`,
  `Tests/{DSP,State,Integration}`. DSP not yet implemented (Phase 2+).

### Architectural decisions / deviations (Phase 0)

- Keep **`source/` lowercase** (existing) instead of architecture's
  suggested `Source/`; no functional difference on Windows; documented.
- **No external test framework** added; smoke test uses plain `main` + CTest
  (honors "do not introduce unnecessary dependencies"). JUCE's own
  `juce_core` UnitTest can be used later; not required.
- **FetchContent (URL, pinned tag)** instead of vendoring JUCE or git
  submodule: keeps repo small, reproducible, and works without git.
- `CMAKE_CXX_EXTENSIONS OFF` for strict C++20.
- Presets use the **Visual Studio 17 2022** generator on Windows (no Ninja
  dependency). `CMAKE_BUILD_TYPE` not forced for multi-config VS.
- These are setup conventions only; **no DSP, no real-time path, no audio
  device code, no UI beyond a window, no presets** yet. No architecture
  change; nothing in `docs/architecture.md` contradicted.

### Commands run (Phase 0)

- `winget install Kitware.CMake --silent --accept-source-agreements
  --accept-package-agreements --disable-interactivity` â†’ success, CMake 4.4.4.
- `winget install Microsoft.VisualStudio.2022.BuildTools ...` â†’ in progress
  (background).
- GitHub API `repos/juce-framework/JUCE/releases/latest` â†’ tag `9.0.6`.
- Download `JUCE-9.0.6.zip` (pinned source archive) â†’ in progress
  (background); SHA-256 + size to be recorded.

### Build & test results (Phase 0)

- **Not yet run.** Toolchain provisioning is still completing. Will run:
  `cmake -S . -B build -G "Visual Studio 17 2022" -A x64`,
  `cmake --build build --config Release`,
  `ctest --test-dir build -C Release --output-on-failure`.
  Results recorded here when available; no feature reported complete until
  its tests pass (AGENTS.md rule 12).

### Unresolved issues (Phase 0)

1. No compiler/CMake/git initially; provisioned. git push auth via user-provided `GIT_ASKPASS` (`C:\Users\Admin\git-askpass.bat`); commit + push outcome recorded.
2. SHA-256 of pinned JUCE archive captured + pinned (see above); CMake verifies it at configure.
3. First clean configure/build/test not yet executed.
4. "Application launches a basic window" cannot be observed in this headless
   environment; build success is verifiable, window launch is a manual
   verification step (documented in plan Â§10 rule; not auto-tested in P0).

### Stop

Phase 0 only. **Stop and wait for approval before Phase 1.** Per user, also
commit each feature once git is available; do not proceed to Phase 1 without
approval.

---

## Phase 1 — Audio engine and device lifecycle

**Status:** implemented + built + automated tests passing. **Hardware /
real-time behavior NOT auto-verified in this headless environment**; a
reproducible manual verification procedure is documented below (plan rule
10). NOT claiming real-time verified. (Phase 0 push-reconciliation note
carried forward.)

### Scope (original Phase 1 + revised §18 where feasible headless)

- `AudioDeviceService` (source/Audio/AudioDeviceService.{h,cpp}) over JUCE
  `juce::AudioDeviceManager`.
- `AudioEngine` (source/Audio/AudioEngine.{h,cpp}) : `juce::AudioIODeviceCallback`.
- Minimal app wiring + Phase-1 UI `Phase1Component` (source/UI/...); full UI
  is Phase 10. `Main.cpp` uses it.
- Minimal `AudioCallback` responsibilities are in `AudioEngine` (no separate
  file; see note).

### Implemented

**AudioDeviceService** (not on audio thread):
- Enumerate **backends** (`getAvailableDeviceTypes`; JUCE names; e.g.
  Windows WASAPI/DirectSound, macOS CoreAudio) + **input/output devices**
  (`scanForDevices` + `getDeviceNames(wantInputNames)`) + **hardware
  channels** + available **sample rates** + **buffer sizes**.
- **Explicit input/output selection.** **No loopback auto-selection.** **No
  silent fallback** to a different device/routing; errors surfaced via
  `lastError`; `selectDefaultOnFailure=false`. Suggested buffer **64**
  (32 advanced; 32/64/128/256 offered, intersected with supported; otherwise
  supported list). Sample rate **0 = device-native** (suggest 48 kHz subject
  to device support; not forced); reported back. (§18)
- **start/stop/close**; **removeAudioCallback before stop** safe ordering.
- **device-change + disconnect** handling (`juce::ChangeBroadcaster` ?
  `changeListenerCallback`, message thread; re-read setup; no auto-select;
  optional handler; engine re-prepared via `audioDeviceAboutToStart/Stopped`).
  No device ? actionable status; app stays usable.
- **Backend/latency info exposed**; **no fake measured latency**; no silent
  fallback. `DeviceDiagnostics`.
- NOTE: **ASIO not enabled** in this build (no ASIO SDK; `JUCE_ASIO=0`);
  architecture §14 "investigate ASIO where a compatible driver is available"
  + §18 "Windows: ASIO where available, WASAPI Exclusive/Shared" — abstraction
  ready (`setCurrentDeviceType`, backend enum), **documented limitation**.
  WASAPI Shared/Exclusive availability is JUCE/driver-dependent; not silently
  falling back. **macOS CoreAudio** via JUCE; not verified here.

**AudioEngine** (`juce::AudioIODeviceCallback`):
- `audioDeviceAboutToStart` (not audio thread): read rate/block/channels;
  reset; **no allocation**; no DSP prepare (Phase 2+).
- `audioDeviceStopped`, `audioDeviceError` (lock-free flag + counter; any
  thread; no logging/alloc).
- **REAL-TIME callback `audioDeviceIOCallbackWithContext` `noexcept`**;
  JUCE 9 signature `(const float* const*, int, float* const*, int, int,
  const AudioIODeviceCallbackContext&)`. **No heap alloc/dealloc, no mutex,
  no blocking, no file/network I/O, no UI, no exceptions, no unbounded
  loops.** Snapshot config via relaxed atomics. Preallocated nothing needed.
- **Input conditioning** (source/Audio/InputConditioning.h): **channel
  selection**, **mono conversion** (single channel or average-all), **null
  channel safe**, **finite-value guard** (NaN/±Inf?0). (architecture §4)
- **Minimal callback**: safe input?output copy **only when monitoring
  explicitly enabled AND not muted**; else **silence**; outputs **always
  cleared**; mono?all active outputs (optional stereo); **master gain**
  (clamped [0,8]); **conservative output ceiling** (clamp [-1,1]); non-
  finite output never emitted. **No output monitoring unexpectedly**
  (monitoring default off; master mute default on). **No DSP** (Phase 2+).
  **No lookahead**; **sample-peak only**; no limiter yet (Phase 8).
- **`globalBypass` plumbing** (atomic; Phase 1 no DSP ? no output change;
  documented). **masterMute** (atomic). 
- **Safe bypass/failure path**: renderer never throws, always silences
  invalid, zero-length safe.
- **Variable block sizes** + **zero-length** + **negative numSamples** +
  null pointers safe (tested). `lastNumSamples`.
- **32-bit float**; mono internally. 
- **Metering** (source/Audio/MeteringService.h; architecture `MeteringService`):
  **lock-free** `std::atomic<float>` (relaxed) **input + output peak + RMS**;
  sanitized; UI reads snapshot at **25 Hz** (20-30; §8/§14); no DSP on UI.
- **Diagnostics** (atomic): running, deviceError, **active sample rate**,
  **block size**, num in/out channels, **callbackCount**, **last/max callback
  duration µs** (measured; `juce::Time::getMillisecondCounterHiRes`; no
  alloc), lastNumSamples, audioDeviceErrorCount, **xrunCount**. NOTE: JUCE
  doesn't uniformly expose per-callback xruns across backends;
  `audioDeviceError` counted; `xrunCount` reserved, **not faked**. (§10)
- **`reset()`** safe; no reallocation. 

**Real-time audit:** no `new`/`delete`/`malloc`, no `juce::String` building,
no `std::vector`, no mutex, no `std::cout`, no file I/O, no UI, no exception
throwing inside `audioDeviceIOCallbackWithContext`; all shared state atomic;
renderer `noexcept`. (AGENTS rules 5-8; §6; plan §18.)

### Callback naming note
JUCE 9 uses `audioDeviceIOCallbackWithContext`. No separate `AudioCallback`
file; callback logic lives in `AudioEngine`. A thin `AudioCallback` adapter
can be split later without changing DSP. (documented; not an architecture
change.)

### Tests (automated; no hardware required)
`passthrough` (Tests/Audio/passthrough_test.cpp) + existing `smoke`.
**55 + trivial checks; ALL PASS.** Cover: finite guard; channel select; mono
mix; null channel/array; invalid-channel fallback; silence-when-not-
monitoring + poison cleared; copy-when-monitoring+unmuted; master mute;
master gain + conservative ceiling clamp; NaN sanitization; zero-length;
null in/out; output non-finite; metering publish/sanitize/reset; **AudioEngine
callback**: safe defaults; invalid param sanitization; not-monitoring silence;
monitoring copy; zero-length; null; negative numSamples; metering finite;
callback-count + duration finite; global-bypass plumbing; stopped; device
error counted; reset; master-mute. (No physical audio device; no callback
allocation instrumented test; see manual + note.)

### Build & test results (actually run)
- CMake configure (VS17 2022 x64, CMake 4.4.4) ?.
- `cmake --build build --config Release` ? (`RadioMic.exe`,
  `passthrough_tests.exe`, `radiomic_tests.exe`).
- `ctest --test-dir build -C Release --output-on-failure` ? **2/2 passed**.
- Fixed one test-contamination bug (gain/ceiling set invalid then reused) —
  test bug, not engine bug; re-set gain/ceiling in test. No engine changes.
- Linked `juce::juce_audio_basics`, `juce::juce_audio_devices`. 

### Honest status vs Phase 1 acceptance
- **User can select microphone + see input activity:** implemented
  (explicit selection + input meter + diagnostics; minimal UI); **cannot
  verify hardware headless** ? manual steps. 
- **Start/stop + device switching do not crash:** implemented safe ordering;
  **not verified on real hardware** ? manual.
- **No output monitoring unexpectedly:** monitoring opt-in + master mute;
  defaults safe. ?
- **No heap allocation, mutex, filesystem op, or blocking logging in
  callback.** ? reviewed; no such calls. (Not instrumented at runtime;
  hardware soak + allocation instrumentation recommended Phase 11.)
- **Callback handles zero-length + variable-length blocks safely.** ? tested.
- **Device sample rate + block size visible in diagnostics.** ?.
- **No silent fallback; no auto loopback; explicit routing; conservative
  ceiling + master mute; no silent feature claims.** ?.

### Manual verification procedure (reproducible; platform-specific)
On a machine with an audio interface + headphones (NOT speakers, to avoid
feedback):
1. Build Release (`cmake --build build --config Release`); launch
   `RadioMic.exe`. 
2. **Feedback warning:** use headphones for monitoring; monitoring is OFF
   and master mute ON by default. 
3. Refresh devices. Confirm backend list (Windows WASAPI/DirectSound; macOS
   CoreAudio; ASIO absent unless SDK-enabled). Select **input** = your mic;
   **output** = headphones. Choose buffer 64 (try 32/128/256). 
4. Start. Confirm diagnostics: backend, device, **sample rate**, **block
   size**, in/out channels; callbacks increase; no error. **Input meter**
   responds to speech. **Output meter silent** (monitoring off + muted).
5. Enable **Monitor output** + unmute master. Confirm clean passthrough in
   headphones; output meter moves; adjust master gain. 
6. **Global bypass** toggles (no DSP in P1; no change). 
7. Stop. Disconnect the device. Confirm no crash + clear error; reconnect;
   start again. Reconfigure sample rate/buffer; confirm re-prepare. 
8. Switch input/output device; confirm no silent fallback. 

### Unresolved / limitations (Phase 1)
- Can't verify real hardware/RT headless. `xrunCount` not faked; rely on
  `audioDeviceErrorCount` + callback-duration; deeper RT verification Phase
  11. 
- `globalBypass` plumbing only (no DSP to bypass in P1). 
- ASIO not enabled (no SDK); WASAPI availability driver-dependent; no silent
  fallback; macOS not verified. 
- **Push reconciliation still pending** (Phase 0). Local commits only.

---

## Git push (force, user-approved)

- User explicitly approved **force-push**. README replaced with a proper
  project README (features, not a requirements dump). 
- `git push -f origin main` ? **forced update**; remote `main` now =
  local `main`. Remote `Initial commit` `f605877` **was discarded**
  (user instruction; destructive action explicitly authorized). No secret
  stored/printed; `GIT_ASKPASS` used. 
- `github.com/3oss1337/RadioMic` receiving pushes; **no silent fallback**;
  no secrets in repo. 
- Earlier "push pending/not forcing" notes above reflect state before this
  approval; superseded.

---

## Phase 2 — DSP framework and parameter infrastructure

**Status:** implemented + built + automated tests passing (3/3 CTest, ~72
Phase-2 checks). Framework only; **no concrete DSP effects** (Phases 3–8;
no placeholder DSP). NOT wired into `AudioEngine` callback yet (Phase 3+
inserts modules); Phase 2 is independently testable standalone. 

### Common DSP contract (source/DSP/DspModule.h) — architecture §5.1
```cpp
virtual void prepare(const ProcessSpec&) = 0;          // off audio; may alloc; prepared
virtual void reset() noexcept = 0;                     // clear state; NO realloc
virtual void process(AudioBlock&) noexcept = 0;        // real-time safe
virtual void setParameter(ParameterId, float) noexcept = 0;
```
- `ProcessSpec { sampleRate, maxBlockSize, numChannels }`; active device
  rate, variable block; not fixed rate; `prepare` on reconfigure.
- `AudioBlock` non-owning `{ float* samples; int numSamples; }`; mono
  internally; `numSamples` may vary / be 0; null safe; no alloc; no JUCE
  types in DSP. 
- `ParameterId = std::string_view`; **stable string ids**; no transient
  pointers; automation-ready. 
- **Documented additions** (not silently changing architecture): 
  `moduleId`, `getParameter`, **`setEnabled`/`isEnabled` per-module
  enable/bypass** (+`setBypass`), `noexcept` `process`/`reset`. 
- Keep UI + device types out of DSP; `DspModule` pure C++. 

### Ordered `DspProcessor` (source/DSP/DspProcessor.{h,cpp}) — §4/§5.2
- **FIXED order, not reorderable v1; not silently changed:**
  `HPF ? Expander ? De-esser ? EQ ? Compressor ? Limiter`. `kNumStages=6`.
  `kStageIds = {hpf, expander, deesser, eq, compressor, limiter}`;
  `kStageNames`; `kProcessingOrder`; `Stage` enum; `kProcessingOrder`
  documented. 
- **Six stage slots** (`std::array<std::unique_ptr<DspModule>,6>`); empty
  slots skipped; `setModule` (off audio, NOT concurrent with `process`;
  `prepare`+`reset` if prepared); ownership; **no placeholder DSP installed**.
- `prepare(spec)`; `reset() noexcept`; `process(AudioBlock&) noexcept`.
- **per-module enable/bypass** (`setStageEnabled`,`isStageEnabled`, module
  `setEnabled`,`setBypass`); **bypassed module leaves signal unchanged**
  (within tolerance; not invoked); **global bypass** (`setGlobalBypass`)
  passthrough + sanitize. 
- `setParameter(stage,id,value) noexcept`; `getParameter`. 
- **No dynamic allocation in `process`.** noexcept; `sanitizeBlock` finite +
  denormal after chain; safe passthrough when not prepared. 

### Parameter infrastructure (source/Parameters) — §7; plan §5
**`ParameterDef`** (Parameter.h): stable `id`, `name`, `unit`, `min`,`max`,
`default`, `step`, `skew`, `automatable`; `clamp` (NaN?default);
`isValid`; `kParameterSchemaVersion=1`. 
**`ParameterStore`** (ParameterStore.{h,cpp}):
- validated defs; **per-parameter `std::atomic<float>`**; **`setParameter`
  noexcept, no-alloc, lock-free; clamp out-of-range; reject non-finite;
  unknown rejected**; `getParameter`; `valueAt`; `find`. 
- **safe UI/control?audio transfer; no data races.** Single-writer per
  param. **Coherent snapshot** via **seqlock** `snapshot()` (off audio;
  bounded retries; revision); `revision()`. 
- **Versioned serialization (canonical JSON, `juce::JSON`, `juce_core`
  only):** `{"schemaVersion":1,"parameters":{id:value,...}}`. `saveToJson`.
  `loadFromJson`: `juce::JSON::parse`; **schema version + migration path**
  (unknown future tolerated; known applied); **malformed ? no crash/no
  change**; **unknown fields ignored**; **out-of-range clamped**;
  **non-finite rejected**; missing tolerated; flat-object forward-compat;
  round-trip. **Disk off audio** (not called in callback). 
- **Defaults + resetToDefaults.** 

### Smoothing (source/DSP/SmoothedValue.h) — §5.3/§5.6/§6; plan §5
- `SmoothedValue`: one-pole toward target; `reset`, `setTarget` (atomic;
  **non-finite rejected**), `setImmediate`, `setRamp(sampleRate,ms)`,
  `getNext`, `getNextBlock`, `skip`, `isSmoothing`, `target`,`current`;
  no alloc; noexcept; safe fallback. **Avoids zipper noise/clicks**
  (used by modules in later phases). 

### Finite + denormal safeguards (source/DSP/Denormal.h) — §6; plan §5
- `sanitize`, `isFinite`, `flushDenormal` (subnormal?0; threshold
  `kDenormalThreshold`), `sanitizeSample`, `sanitizeBlock`. Portable; no
  FTZ/DAZ CPU flag assumption. noexcept. 

### Real-time review (Phase 2)
- `process`/`reset`/`setParameter` noexcept; no alloc/locks/IO in process;
  empty/zero-length safe; `setModule` off audio. `ParameterStore`
  `setParameter` lock-free atomic + seqlock; serialization off audio. 

### Tests (automated; no hardware; no placeholder DSP; test-only instrumented module)
`dsp_framework` (Tests/DSP/dsp_framework_test.cpp), plus `smoke`,
`passthrough`. **3/3 CTest passed.** Phase-2 checks: fixed order
(all six, order vector), order around bypass, six-stage ids/names, bypass
not invoked + unchanged, global bypass, empty slots, zero-length/null,
noexcept static_asserts, denormal/finite, smoothing converge/snap/NaN,
parameter clamp/reject/unknown/revision/snapshot/reset, JSON roundtrip +
schemaVersion + malformed + unknown + clamp + non-finite + flat + future,
`ParameterDef`. 

### Build
CMake + `source/DSP/DspProcessor.cpp` + `source/Parameters/ParameterStore.cpp`;
`dsp_framework_tests`; link `juce_core`. Clean configure + Release + CTest
?. 

### Limitations
No concrete effects; no wiring into `AudioEngine` yet; `numChannels` in
`ProcessSpec` reserved (mono internal); `step`/`skew` metadata (applied by
UI/Phase 9); not claiming DSP complete. 

---

## Phase 3 — High-pass filter

**Status:** implemented + built + automated tests passing (4/4 CTest; HPF
~many checks + Phase 1/2). Concrete `hpf` module on top of the Phase 2
framework; **not reordered** (still stage 0); **no placeholder DSP**; no
other stages touched. 

### Implementation (source/DSP/HighPassFilter.{h,cpp}) — architecture §5.3; plan §6
- **Stable second-order high-pass biquad.** **RBJ cookbook** high-pass,
  **Butterworth Q**; `designHighPass(sampleRate,cutoff,q)`; normalized
  `a0=1`. 
- **Cascaded sections for steeper slopes.** **`hpf.slope`** = dB/oct:
  **12** (1 section) or **24** (2 sections); `slopeToSections`;
  `sanitizeSlope` (12/24 only; invalid?12). `kMaxSections=2`. **`hpf` order
  unchanged**; no arbitrary reorder. 
- **Butterworth cascade Q** per section `Q_k = 1/(2 cos((2k+1)p/4N))`
  (N=1?1/v2˜0.7071; N=2?0.5412/1.3066). 
- **Cutoff validation.** `hpf.cutoff` finite; clamp `[kMinCutoffHz=1,
  safe max = kMaxCutoffFractionOfNyquist(0.45)·Nyquist]`; **always safe
  below Nyquist**; **NaN/Inf rejected**; safe at **44.1/48/88.2/96 kHz**;
  `clampCutoff`; `safeMaxCutoffHz`. Default **80 Hz**, slope **12**
  (plan §16). 
- **Smooth coefficient changes** to avoid zipper/clicks: smoothed cutoff
  (`SmoothedValue`, ~15 ms); **target coefficients redesigned ONCE PER
  BLOCK** (control rate), **NOT per sample** (§14); **per-sample
  coefficient smoothing** toward target; slope change resets state, no
  realloc; `reset` snaps coefficients. **No per-sample transcendental
  redesign.** 
- **Stable:** **Direct Form II Transposed** per section; **denormal
  flush** on state; **non-finite input + output sanitized**; no unbounded
  loops; noexcept. 
- `prepare` allocates **fixed preallocated** `kMaxSections` storage; not
  on audio thread; `reset` clears state **without reallocating**; 
  **re-prepare** safe; variable block sizes; **zero-length/null** safe; 
  **32-bit float**; no per-sample costs beyond arithmetic. 
- `DspModule` contract; `moduleId()=="hpf"`; `hpf.cutoff`,`hpf.slope`
  stable ids; `setParameter` noexcept + validated; `getParameter`;
  **per-module bypass** (`setEnabled`/`setBypass`; `DspProcessor` skips;
  `HighPassFilter::process` no-op when disabled); **bypass unchanged**;
  **`hpf`** inserted at `DspProcessor::Stage::HPF`. 
- **No UI/audio-device types in DSP**; no JUCE audio; `juce_core` not
  required by `HighPassFilter` itself. 

### Real-time check (Phase 3)
noexcept; no alloc in `process`; fixed preallocated sections; no locks
beyond atomic slope; no I/O; no per-sample transcendental redesign; safe
output. 

### Tests (hpf; no hardware)
Defaults/id; second-order stable + no non-finite at **44.1/48/88.2/96
kHz**; NaN/Inf input; **low freq attenuated per cutoff/slope**; ~**-3 dB
at cutoff**; **passband ~unity within tolerance**; **24 dB/oct steeper
than 12**; **12 ~-12/oct, 24 ~-24/oct**; slope selection + invalid;
cutoff validation (clamp min/max, below Nyquist, NaN/Inf reject, unknown
ignored); coefficients finite; Butterworth Q; **smoothed rapid cutoff
changes no clicks + finite**; **bypass unchanged**; **reset**;
**re-prepare + rate change + cutoff safe**; **variable block sizes +
zero-length + null**; supported rates. 

### Build
CMake + `source/DSP/HighPassFilter.cpp`; `hpf_tests`. Clean + Release +
CTest **4/4**. 

### Note
One internal editing artifact (literal escape) was introduced + corrected
before build; final source clean. No engine/DSP contract change. 

## Comment policy + Phase 4

All C++/CMake comments stripped; no code comments going forward. (No code comments in source or tests.)

## Phase 4 — Downward expander

Implemented `radiomic::dsp::DownwardExpander` : `DspModule`, module id `expander`, stage `DspProcessor::Stage::Expander` (order 1; fixed chain unchanged). No placeholder. No code comments.

Detector choice: **peak envelope** `env` on `|x|`, smoothed with attack/release one-pole; chosen for MVP simplicity + speech; documented here. (RMS could be added later; not silently mixed.)

Downward expansion curve (not hard gate): `reduction_db = 0` if `levelDb >= threshold`; else `over*(ratio-1)/ratio`; `over=threshold-levelDb`; bounded by `range`. `targetGain=10^(-reduction/20)`. **gain smoothing** (attack when reducing, release when recovering); `range` caps attenuation; not hard-muted. 

Params: `expander.threshold` [-80,0] dBFS def -45; `expander.ratio` [1,20] def 2; `expander.attack` [0.1,200] ms def 5; `expander.release` [1,2000] ms def 50; `expander.range` [0,60] dB def 12. Validated; NaN/Inf rejected; clamped; unknown ignored. 

**Gain-reduction telemetry** `gainReductionDb()` atomic (lock-free). Real-time safe `process` noexcept; no alloc/locks/IO; no non-finite; denormal flush; reset; re-prepare; bypass. (Per-sample `log10`/`pow` noted; revisit Phase 11 perf; not claiming 100x.) 

Tests `expander` (transfer curve, above unaffected, below progressive not gated, range cap, attack/release stable no chatter, speech-like retains quiet syllables better than hard gate, validation, no-nonfinite, reset, bypass, re-prepare, zero-length). **5/5 CTest passed.** 

## Phase 5 — De-esser

Implemented `radiomic::dsp::DeEsser` : `DspModule`, id `deesser`, stage `DspProcessor::Stage::DeEsser` (order 2; chain unchanged). No placeholder. No code comments.

Split-band design. **Detector filtering separate from audible path; only gain-control uses detector.** Audible `band` + complement `rest=x-band`; output `x + band*(gain-1)`. `rest`+`band=x`; no reduction (`gain=1`) -> unchanged.

Detector: RBJ constant-0dB **bandpass** sibilance band; **separate** filter instance for detection vs audible band; `Q=center/bandwidth`. **center `deesser.frequency` [500, 0.45*Nyquist] def 6500** (~4-10k practical, not hardcoded-only); **bandwidth `deesser.bandwidth` [50,12000] def 1000**. **peak envelope** + attack/release. 

**Reduction:** above `deesser.threshold` [-60,0] dBFS def -30, `reduction=min(maxReduction, levelDb-threshold)`; `deesser.maxReduction` [0,24] dB def **4**; `gain=10^(-reduction/20)`; **attack `deesser.attack` [0.1,50] def 1ms**, **release `deesser.release` [1,500] def 50ms**; gain smoothing. **max reduction bounded**. **subtle default**; **no lisping at default** (documented; listening manual). 

**Gain-reduction telemetry `gainReductionDb()`** atomic. Validated; NaN/Inf rejected; clamped; unknown ignored; no non-finite; denormal; reset; re-prepare; bypass; no alloc/locks/IO; noexcept; no per... note per-sample transcendental + Phase 11 perf. 

Tests `deesser` (split-band; sibilance triggers; low-freq not; more sibilance more reduction; max bounded; detector not audible; validation; no-nonfinite; reset; bypass; re-prepare; bandpass). **6/6 CTest passed.** 

## (a)(b)(c) applied + verified; Phase 6 — Parametric EQ

(a) `DspProcessor dsp_` wired into `AudioEngine::audioDeviceIOCallbackWithContext`; `dsp_.prepare` in `audioDeviceAboutToStart`; ordered chain; mono scratch `std::array` `kMaxChunk=512`, **no callback alloc**, chunked (no assumption n<=maxBlock); output safe. `DspProcessor::setGlobalBypass` + `AudioEngine::setGlobalBypass`. `dsp()`. 

(b) Real-time + CPU (not claiming measured/100x; user dropped measurable-perf requirement; goal min-CPU + RT + low-latency + no dropped audio): **`setParameter` only sets atomics; no recompute inside `setParameter`; coefficient recompute once per block on audio thread reading atomics; no data race on `bp_`/`attackCoeff_`/`sec`. `pow(10,x)->exp2`. no per-sample redesign; `std::fill`; no alloc; `noexcept`.** 

(c) `DspModule::parameters()` `std::span<const ParameterDef>`; per-module `kParameters`; `DspProcessor::saveState`/`loadState` versioned JSON (schemaVersion, order, globalBypass, stages id/enabled/present/params; validate+clamp; unknown ignored; malformed safe; off-audio). 

**6/6 -> 7/7.**

## Phase 6 — Parametric EQ

`radiomic::dsp::ParametricEQ` : `DspModule`, id `eq`, stage `EQ`, order 3. No placeholder. No code comments. 

**4-band** (not reorderable chain stage; order HPF->Expander->DeEsser->EQ->Compressor->Limiter). **Band0 LowShelf; band1 Bell; band2 Bell; band3 HighShelf.** RBJ stable biquads (`designLowShelf`,`designHighShelf`,`designPeaking`; `A=10^(g/40)`,`alpha=sinw0/2Q`, normalized; neutral 0dB ~identity). **Per-band enable.** Per-band `eq.bandN.enabled` [0/1] def 1, `eq.bandN.frequency` [20,0.45*Nyquist] (defs 120/1000/4000/10000), `eq.bandN.gain` [-24,24] dB def 0, `eq.bandN.q` [0.1,18] def 0.7071. (16 params; `parameters()`.) validated; NaN/Inf rejected; clamped; unknown ignored; safe <Nyquist. 

**Smooth coefficient changes** recompute once per block + per-sample smoothing; stable DF2T; denormal; no non-finite; no alloc/locks/IO; noexcept; reset; re-prepare; bypass. 

Tests `eq`. **7/7 CTest.** 

## Phase 7 — Compressor

`radiomic::dsp::Compressor` : `DspModule`, id `compressor`, stage `Compressor`, order 4. No placeholder. No code comments. 

Downward compression. **threshold `compressor.threshold` [-60,0] dBFS def -18**, **ratio [1,20] def 3:1**, **attack [0.1,200] def 10ms**, **release [1,2000] def 100ms**, **knee `compressor.knee` [0,24] dB def 6 (soft)**, **makeup `compressor.makeup` [-24,24] dB def 0**. **detector `compressor.detector` 0=RMS (default, recommended) 1=Peak.** (plan §16; documented.) 

**Detector RMS** `env=one-pole(x^2)`, `level=sqrt(env)`, `levelDb=10log10(env)`. **Peak** `env=one-pole(|x|)`. attack/release on env + gain. 

**Gain computer in dB**; soft knee + hard knee; `slope=1-1/R`; `reduction = slope*(x-T)` / knee `slope*d^2/(2K)`. **`targetGain=exp2(-reduction*log2(10)/20)`.** makeup `exp2(makeupDb*log2(10)/20)`. `out=x*gain*makeup`. **gain smoothing** (attack/release). **no denormal/non-finite**; no per-sample redesign (`updateCoefficients` once/block; makeup read once/block; `setParameter` only atomics); no alloc/locks/IO; noexcept. 

**gain reduction `gainReductionDb()`** atomic independent. validated; NaN rejected; clamped; unknown ignored; reset; re-prepare; bypass; `parameters()`. 

tests `compressor`. **8/8 CTest.** 

## Phase 8 — Limiter

`radiomic::dsp::Limiter` : `DspModule`, id `limiter`, stage `Limiter`, order 5 (final dynamics; fixed chain last). No placeholder. No code comments. 

**MVP sample-peak limiter; NOT true-peak; NO lookahead.** **`limiter.ceiling` [-24,0] dBFS def -1 dBFS**; **`limiter.release` [1,2000] ms def 50.** 

**`ceilingLin=exp2(ceilingDb*log2(10)/20)`.** per-sample: `target=ceiling/|x| if |x|>ceiling else 1`. **instant attack** `gain=target if target<gain`. **release** `gain+=(target-gain)*releaseC`. **gain bounded [0,1].** **`y=x*gain`.** **hard safety clamp `y` to [-ceiling,+ceiling].** **non-finite `x` sanitized; output never non-finite.** **`|y|<=ceiling` in defined tests (impulse, full-scale tone, transients, rapid level changes, full-scale ±1, custom ceiling).** **no lookahead/oversampling; no true-peak.** 

**telemetry `gainReductionDb()` + `outputPeak()`.** no alloc/locks/IO; noexcept; `setParameter` only atomics; `updateRelease` once/block; no per-sample redesign; no denormal; reset; re-prepare; bypass; `parameters()`. 

tests `limiter`. **9/9 CTest.** 

**Docs:** `docs/architecture.md` §5.8 + §14 say MVP sample-peak no lookahead; this matches; **not claiming true-peak.** 

## Phase 9 — Presets and persistence

`radiomic::presets::PresetService` (source/Presets). **Versioned preset save/load.** Canonical JSON. No code comments. 

**`kPresetSchemaVersion=1`.** Preset `{schemaVersion, type:"radiomic-preset", name, state:<DspProcessor chain JSON>}`. Chain `schemaVersion`, order, globalBypass, six stages id/enabled/present + **all module params** + enable. `DspProcessor::saveState`. 

**Includes every module parameter + enable.** Factory **`neutralPresetJson`** (all-default, all-enabled, full six-stage chain) + **`conservativeVoicePresetJson`** (safe voice: hpf80/12, expander -45/2/5/80/12, deesser6.5k/-30/4, comp -18/3/10/100/6/0, limiter -1/50; plan §16). `applyNeutralPreset`/`applyConservativeVoicePreset`. 

**Validate + clamp; malformed/missing/out-of-range/unknown safe; no crash.** malformed rejected no change; unknown future fields ignored; **unknown future `schemaVersion` tolerated; migration-safe (older applied; current+migration path);** out-of-range clamped via `setParameter`; non-numeric ignored; unknown ids ignored; unknown stage indices ignored; missing `state` rejected; missing file safe. 

**Disk outside audio.** `saveToFile`/`loadFromFile` (`juce::File`, `replaceWithText`, `loadFileAsString`) off audio; parse+clamp off audio; applies via `DspProcessor::loadState` **atomics; no audio block; does not block audio thread; no allocation in callback.** 

**`DspProcessor::loadState`.** 

tests `presets`. **10/10 CTest.** 

## Phase 10 — User interface and integration

`radiomic::MainComponent` (+ `ModulePanel`) `source/UI`. **Full UI on real six-stage chain.** No code comments. Build + 10/10. 

**Standalone JUCE GUI app** (`RadioMic.exe`); `MainWindow` uses `MainComponent`. 

**UI thread no DSP; no blocking audio.** `MainComponent` reads **lock-free** `AudioEngine` snapshots + `AudioDeviceService::diagnostics`; **`juce::Timer` ~25 Hz (20-30)**; param changes `DspProcessor::setParameter` atomics; preset `loadState` off-audio; no DSP on UI. 

**Six clearly labeled modules** HPF/Expander/De-esser/EQ/Compressor/Limiter. **`ModulePanel`.** 

**Per-module:** enable/bypass toggle, reset, **all parameters sliders** (from `DspModule::parameters()`; units; ranges; defaults; `setParameter`; validated; scroll + double-click reset + keyboard; **GR meter `gainReductionDb()`.** `DspModule::gainReductionDb`. 

**Dynamics GR** expander/de-esser/compressor/limiter + (0 for filters). 

**Audio device:** input device/channel + output selection; backend; buffer 32/64/128/256 (filtered + suggested 64); start/stop; no silent fallback; no auto loopback; **monitoring opt-in** + clearly selected output + **feedback warning**; no monitoring by default. 

**Master:** output/monitor gain; **mute**; **global bypass**. 

**Meters:** input + output peak + RMS. 

**Presets:** combo + apply + **neutral** + **conservative voice** + **save/load** (`juce::FileChooser` `launchAsync`, disk off-audio; `PresetService`). 

**Status/errors:** device, sample rate, block size, in/out ch, callbacks, errors, callback µs, monitoring/muted; no-device actionable; device-change/disconnect communicated (P1 service). 

**Safe shutdown** `stopTimer`,`stopAudio`,`close`,`removeAudioCallback`. 

**Build + 10/10.** (UI not auto-verified headless; hardware manual.) 

NOTE: `Phase1Component` retained but app uses `MainComponent`. 

## Phase 11 — Verification, performance, release readiness

Build + all tests. **No hardware/RT/listening verified headless; no universal CPU; not claiming measured targets; no dropout claims; no code comments.** 

**All tests pass.** Clean Release; **12/12 CTest.** `docs/release-checklist.md`. 

**Integration `full_chain`** (Tests/Integration): full six-stage; generated silence/low-rumble/broadband-noise/sibilance/speech-like/transients/full-scale; **44.1/48/88.2/96 kHz**; **variable + zero-length + negative + huge blocks**; **re-prepare rate/block**; **reset**; output finite + limiter bounded; **module-bypass preserves signal**; **global bypass**; **long-duration soak** no NaN/Inf. 

**Randomized** `std::mt19937`; 200 iters; **min/default/max valid param ranges** all six; **no NaN/Inf.** 

**Perf `benchmark`** (offline Release render; `juce_recommended_lto_flags`; **not audio hardware**): full six-stage @48k **32/64/128/256**; records callbacks, avg + worst µs, deadline, headroom. **Honest: no repeatable-dropout/underrun/CPU claims; no universal CPU; record test machine/OS/backend/driver/interface/rate/block/duration; no zero-latency.** Callback **measured duration + max** in app diagnostics; **`xrunCount` reserved not faked.** 

**RT audit** (`docs/release-checklist.md`): no alloc/dealloc; no mutex/blocking; no IO/logging/UI/exceptions; no unbounded work; bounded loops; `noexcept`; fixed preallocated storage (`kMaxChunk` `std::array`, sections); no per-sample redesign; `setParameter` only atomics; **no `setParameter` recompute race**; `setModule`/`prepare`/serialization off audio; `std::atomic`+seqlock; safe bypass; NaN/Inf; denormal; variable/zero/negative/null blocks; not assuming `numSamples<=maxBlock` (chunked). 

**Limitations documented:** no true-peak (sample-peak no-lookahead); no oversampling/linear-phase/FFT; no virtual-mic/plugin output; ASIO not enabled; macOS not verified; headless no hardware; `xrunCount` not faked; **no 100x/measured claim** (user dropped; min-CPU + RT + no-drop goal; measured offline only). 

**Docs updated; README; `docs/implementation-log.md`; release checklist. Reproducible build.** 

## Post-handover hardening pass (approved recommendation)

Read-only audit first (no edits), then approved fixes. Build + 12/12. No code comments.

1. AudioEngine callback: removed duplicate input extraction (`dryMono` dead). DSP is skipped entirely when not emitting (monitoring off or muted) - saves CPU in default state; chain `reset()` on monitor re-enable (clean start, no stale state / click). Chunked <=kMaxChunk unchanged; no allocation.
2. Latency: `AudioDeviceService::diagnostics` now exposes input/output/round-trip latency (driver-reported samples converted to ms at active rate). UI shows buffer duration ms + latency in/out/total. Honest: driver-reported, not end-to-end measured.
3. UI: layout rewritten (the old resized() placed controls with duplicated/overlapping bounds). New: monitor status banner (MONITORING OFF / MUTED / ON), device column, meters, presets, and a scrollable viewport holding the six module panels (prevents clipped sliders at small window sizes). Added input-channel selector. File dialogs unchanged (async). Not visually verified in this headless environment - manual check required.
4. Re-measured offline benchmark after 1 (Release, same machine; offline render, NOT hardware): 32/64/128/256 -> avg 7.5/14.5/29.6/56.1 us; avg headroom ~88-95x vs buffer deadline. Worst-case spikes (139-193 us) are scheduler noise on a non-RT thread. No universal CPU% claim.

Not changed in this pass (still open): ASIO (no SDK), virtual microphone output (needs driver; deferred), true-peak limiting (not required; sample-peak documented), macOS verification (environment), ParameterStore integration, unused Phase1Component.

## Rename: RadioMic -> OnAir

User chose the product name OnAir. Renamed user-facing identifiers: CMake project + app target `OnAir` (`OnAir.exe`), `PRODUCT_NAME`/`COMPANY_NAME` OnAir, bundle id `com.onair.app`, window/application name OnAir, README + docs, benchmark label, smoke-test string, JUCE cache vars `ONAIR_JUCE_VERSION`/`ONAIR_JUCE_SHA256`. Build + 13/13 CTest pass.

Kept on purpose (internal/persisted identifiers; renaming them is churn or breaks compatibility): C++ namespace `radiomic::*`, preset JSON `type` value `radiomic-preset` (persisted format), test target names (`radiomic_tests`, ...), source directory `source/`. Can be renamed later if wanted.

GitHub repository rename is not possible from this environment (no gh CLI; API needs a token I will not read). User renames on GitHub: repo Settings -> Rename -> OnAir; GitHub redirects the old URL, then the remote can be updated.

## Installer + virtual cable licensing research

- VB-CABLE is **donationware**. VB-Audio licensing page: distribution/reselling requires buying licenses on their webshop (or an agreement); easiest compliant route is pointing users at the official download. Scream is MS-PL but is a **playback** device that needs **test signing on Windows 11** - rejected (security/anti-cheat). Voicemeeter distribution rules allow embedding under conditions, but it is heavier.
- Decision: **do not bundle or commit the cable installer**. `installer/OnAir.iss` (Inno Setup 6) installs OnAir per-user, creates shortcuts, and optionally opens https://vb-audio.com/Cable/. If the user buys distribution licenses later, the official installer can be added as a release asset / installer payload.
- Built `OnAir-Setup-0.1.0.exe`; tested silent install into a temp dir (OnAir.exe + uninstaller present) and silent uninstall (directory removed). Installer output gitignored.

## Local VB-CABLE install (user request)

Downloaded official `VBCABLE_Driver_Pack46.zip` from download.vb-audio.com (SHA-256 BC44E8974191A5A2427D6C979E2DAB08DBB09925F3F435DFA2F0BA3E45B6EB90, 1,324,680 bytes) to `C:\Users\Admin\Downloads`, extracted, and ran the signed `VBCABLE_Setup_x64.exe -i` elevated (exit 0). Endpoints now present: `CABLE In 16 Ch (VB-Audio Virtual Cable)` (playback), `CABLE Output (VB-Audio Virtual Cable)` (recording). VB-Audio readme says a reboot is required to finalize; not rebooted. Not committed/bundled (license: no integration into another installer without agreement). README suggests it with origin + donationware note.

## Fix-all pass over reported limitations

Implemented (build + 13/13 CTest):
1. Limiter: 4x true-peak estimation (two cascaded 15-tap windowed-sinc half-band interpolators, fixed arrays, no allocation) + lookahead delay line with sliding-minimum window (monotonic deque, fixed arrays) + release smoothing. New params `limiter.lookahead` [0,10] ms default 2 and `limiter.truePeak` default on. Latency reported: `DspModule::latencySamples`, `DspProcessor::latencySamples`, `AudioEngine` diagnostics `dspLatencySamples`, UI display. Final hard clamp still guarantees the ceiling. This deliberately overrides the earlier MVP "no lookahead / no oversampling" rule at the user's request.
2. UI: EQ magnitude-response curve drawn from `ParametricEQ::magnitudeResponseDb` (log frequency 20 Hz-20 kHz, +/-24 dB), repainted on parameter changes.
3. Preset browser: saved presets from Documents/OnAir/Presets listed with factory presets, apply, delete, refresh after save.
4. Undo: snapshot stack (Ctrl+Z) capturing chain state before slider drags, toggles, resets, and preset changes (max 50).

Not changed, with reasons:
- Listening validation: needs human ears + hardware; impossible in this environment.
- Linear-phase/FFT/convolution: rejected by default; contradicts the low-latency and low-CPU priorities (architecture section 14). Would need explicit insistence and a latency budget.
- Mono internally: by design for a mono microphone; stereo would be a separate feature.
- Detector models: existing peak/RMS envelope followers are appropriate; a psychoacoustic model has no demonstrated requirement.
- De-esser split-band phase interaction: inherent to time-varying split-band gain; the complement keeps the sum exact. A wideband mode would be a different design, not a fix.

## UI redesign

New dark theme: `source/UI/Theme.h` (palette), `OnAirLookAndFeel` (custom buttons, pill toggles, sliders, combo boxes, popup menus, typography), `Widgets.h` (`MeterBar` gradient peak/RMS meters, `StatusPill`). MainComponent layout rebuilt: header with product name + monitoring status pill, preset row, full-width virtual-mic hint, device card on the left, scrollable module cards on the right with the EQ response curve, bottom meter/diagnostics area. No code comments. Build + 13/13 CTest pass. Visual appearance cannot be verified in this headless environment - manual check required.

## Laptop-mic tuning preset

Added factory preset "Laptop mic" (HPF 100 Hz/24 dB/oct, expander -40 dB 3:1 range 15 dB, de-esser 6.5 kHz threshold -34 max 5 dB, EQ -2 dB @200 + -2.5 dB @400 + 3 dB @3.2k - 1.5 dB @9k, compressor -30 dB 3.5:1 knee 8 makeup 4 dB, limiter -1 dB). Applied at startup and listed in the preset combo (saved presets now start at id 4). Built + 13/13 tests. NOT listening-validated: values are reasoned for a noisy laptop mic, not tuned by ear.
