# Release checklist — RadioMic (Phase 11)

Honest status; do not claim unverified items. `AGENTS.md` rules; `docs/plan.md`.

## Build & tests
- [ ] Clean configure + Release build from scratch (documented command).
- [ ] All automated tests pass (`ctest --output-on-failure`; 12/12 incl. `full_chain`,`benchmark`).
- [ ] No known callback allocations, locks, blocking I/O, or UI work in audio callback.
- [ ] No reproducible crash, NaN/Inf, or unsafe device-switch. 
- [ ] Randomized valid params across 44.1/48/88.2/96 kHz; variable block; re-prepare; reset; bypass. 
- [ ] Long-duration soak; no growing memory / recurring dropout. 
- [ ] Reproducible build instructions; version pinning (JUCE 9.0.6; CMake; C++20; MSVC 2022 / Xcode).

## Real-time callback audit (reviewed)
- [ ] `process` noexcept; no `new`/`delete`/`malloc`; no `std::vector` growth; fixed preallocated storage; no per-sample redesign. 
- [ ] No mutex / blocking wait / condition_variable; `std::atomic` relaxed; seqlock; safe publication. 
- [ ] No file/network I/O; no logging; no UI; no `juce::String` building; no exceptions. 
- [ ] Bounded loops; no unbounded work; safe bypass/failure; NaN/Inf; denormal. 
- [ ] `setModule` / `prepare` / serialization / `reset` off audio; `setParameter` only atomics on audio. 
- [ ] Variable block + zero-length + `numSamples<0` + nulls; `numSamples <= maxBlock` not assumed. 
- [ ] `setParameter` not recomputing filters inside `setParameter` (no data race). 

## Performance (honest; not universal CPU)
- [ ] Release-build benchmark; NOT debug. 
- [ ] Full six-stage @48k 32/64/128/256. 
- [ ] Report **avg + worst-case callback time**, CPU, **underruns/dropouts**, sustained soak, param automation + meter refresh, no repeatable dropouts, headroom, no known callback alloc. 
- [ ] Record **test machine, OS, backend/driver, interface, sample rate, block size, duration**. 
- [ ] **No universal CPU%; no zero-latency; no true-peak; sample-peak no-lookahead; no oversampling; no measured-latency claims; report driver-reported vs estimated.** 

## Audio
- [ ] Six stages in fixed order; bypass unchanged; `hpf/expander/deesser/eq/compressor/limiter`. 
- [ ] Sample-peak limiter no lookahead; output not exceed ceiling; **not true-peak**. 
- [ ] mono internally; optional stereo; 32-bit float; no oversampling/linear-phase/convolution/FFT. 
- [ ] device selection explicit; no auto loopback; no silent fallback; device loss re-prepare; no unexpected monitoring; master mute; conservative ceiling; feedback warning. 
- [ ] metering non-blocking ~25Hz. 

## Presets / state
- [ ] versioned JSON; schema; migration; malformed/unknown/out-of-range safe; round-trip; neutral + voice; disk off audio. 

## Limitations (documented)
- Headless env: no hardware/audio/RT verification; manual procedure. 
- No true-peak; no lookahead; no virtual-mic/plugin output; ASIO not enabled (no SDK); macOS not verified; xrun not faked. 
- `globalBypass` etc. 

## Listening (manual; not automated)
- speech intelligibility/naturalness; expander doesn't truncate words; de-esser no lisp; compressor no pumping; limiter no audible distortion. 

## References
- `docs/architecture.md`, `docs/plan.md`, `docs/implementation-log.md`, `README.md`.
