# Implementation Log

Per `docs/plan.md` §2 rule 8: record commands, outcomes, assumptions, and
unresolved issues for every phase. One approved phase at a time; stop and
wait for approval before the next phase.

---

## Phase 0 — Repository reconnaissance and project setup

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
  Architecture §2 + plan §2.3 require C++20 + JUCE; JUCE is the single
  permitted framework, so adding it is not an "unnecessary" dependency.
- Existing repo layout: empty `source/`, empty `Tests/`, `docs/`, `AGENTS.md`.
  `source/` (lowercase) is kept rather than renaming to architecture's
  suggested `Source/`; on Windows it is case-insensitive and CMake references
  match. Suggested subdirectories from architecture §12 were created.

### Toolchain provisioning (environment, not project dependencies)

- `winget install Kitware.CMake` → **CMake 4.4.4**.
  (CMake 4.x drops `cmake_minimum_required < 3.5` compat; pinned JUCE 9.0.6
  is CMake-4-compatible. Project requires `cmake_minimum_required(VERSION 3.22)`.)
- `winget install Microsoft.VisualStudio.2022.BuildTools
  --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended`
  → **Visual Studio 2022 Build Tools** (MSVC + Windows SDK). (Runs in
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
  basic window ("RadioMic — Phase 0"); `START_JUCE_APPLICATION`. No audio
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
  --accept-package-agreements --disable-interactivity` → success, CMake 4.4.4.
- `winget install Microsoft.VisualStudio.2022.BuildTools ...` → in progress
  (background).
- GitHub API `repos/juce-framework/JUCE/releases/latest` → tag `9.0.6`.
- Download `JUCE-9.0.6.zip` (pinned source archive) → in progress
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
   verification step (documented in plan §10 rule; not auto-tested in P0).

### Stop

Phase 0 only. **Stop and wait for approval before Phase 1.** Per user, also
commit each feature once git is available; do not proceed to Phase 1 without
approval.
