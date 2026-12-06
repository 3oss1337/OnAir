# RadioMic

Standalone, low-latency microphone processor. **C++20 + JUCE.**

Fixed processing chain (order is central; not user-reorderable in the first
release — see `docs/architecture.md` §5.2):

```
High-pass filter → Downward expander → De-esser → Parametric EQ → Compressor → Limiter
```

- Architecture (technical source of truth): [`docs/architecture.md`](docs/architecture.md)
- Sequential implementation plan + acceptance criteria: [`docs/plan.md`](docs/plan.md)
- Build/run log, assumptions, unresolved issues: [`docs/implementation-log.md`](docs/implementation-log.md)

> **Phase 0 status.** This repository currently contains only the project
> skeleton: a C++20 CMake project, a minimal JUCE window, and a smoke test.
> No audio engine or DSP is wired up yet (those are Phases 1+ and require
> separate approval per `docs/plan.md`).

## Dependencies

| Dependency | Version | Notes |
|---|---|---|
| C++ compiler | C++20 | MSVC 2022 (Windows) / Clang or GCC (macOS/Linux) |
| CMake | ≥ 3.22 | tested with CMake 4.4.4 |
| JUCE | **9.0.6 (pinned)** | fetched at configure time via `FetchContent`; no second framework |

JUCE is the only third-party framework. It is **reproducibly pinned** to
release tag `9.0.6` (`RADIOMIC_JUCE_VERSION`, default `9.0.6`) and downloaded
as a source archive. The archive's SHA-256 is pinned (`RADIOMIC_JUCE_SHA256`, default `08D5A79BB59C6A9A8856215FF0CB3465A14DEC33406FDE2E4404626B3EFCAB21`); set it empty to skip the check. No package manager, no network service, and
no git submodule are required at build time (a network connection is needed
only for the one-time archive download; once cached, builds are offline).

### Build prerequisites (Phase 0, this environment)

- **Windows:** Visual Studio 2022 Build Tools (or full VS 2022) with the
  "Desktop development with C++" workload + a Windows 10/11 SDK; CMake ≥ 3.22.
- **macOS:** Xcode Command Line Tools; CMake ≥ 3.22. (Architecture targets
  macOS + Windows; macOS build is not verified in this environment.)
- Network access for the first configure to download the pinned JUCE archive.

## Build

### Windows (MSVC 2022)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

or with presets:

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-msvc
```

### macOS / Linux

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The standalone application is produced as `RadioMic` (`build/.../RadioMic`;
on Windows `RadioMic.exe`). Phase 0 opens a basic window titled `RadioMic`.

## Run tests

Automated tests use CTest. From a configured+built tree:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

or with presets: `ctest --preset windows-msvc` (macOS: `ctest --preset macos`).

Tests can also be run directly: `build/.../radiomic_tests` (Windows:
`radiomic_tests.exe`). The test binary returns `0` on success, `1` on failure.

## Real-time audio constraints (non-negotiable — `AGENTS.md`, `docs/architecture.md` §6)

- Audio callback: **no heap allocation/deallocation, no mutex/blocking, no
  file or network I/O, no UI, no exceptions, no unbounded loops.**
- Allocate/prepare all buffers and processors before starting/reconfiguring
  the stream; reuse preallocated storage.
- Parameters and meter snapshots cross threads via atomics or bounded
  lock-free mechanisms; multi-field state uses a coherent snapshot strategy.
- Guard against NaN/Inf and denormals; provide safe bypass/failure paths.
- 32-bit float; mono internally; variable block sizes; supported rates at
  minimum 44.1 / 48 / 88.2 / 96 kHz; **no lookahead** in the MVP limiter;
  no oversampling, linear-phase, convolution, or FFT in the MVP.
- MVP limiting is **sample-peak, not true-peak** (stated in UI/docs).

## Formatting & static analysis

`.clang-format`, `.clang-tidy`, `.editorconfig` are provided; apply with
`clang-format` / `clang-tidy` where available. CMake enables
`juce_recommended_warning_flags`. (Tool availability is environment-specific.)

## Layout

```
CMakeLists.txt
CMakePresets.json
README.md
docs/                 architecture.md, plan.md, implementation-log.md
source/               app + engine sources (DSP independent of UI/audio I/O)
  App/ Audio/ DSP/ Parameters/ Presets/ UI/ Diagnostics/
Tests/                automated tests
  DSP/ State/ Integration/ smoke_test.cpp
```

See `docs/architecture.md` §12 for the target repository structure.

## Git

Commit every feature. Push to `github.com/3oss1337/RadioMic`. (Per the user's
instruction.) Authentication for pushing must be provided by the environment
(e.g. git credential manager / SSH key); no secrets are stored in this repo.
