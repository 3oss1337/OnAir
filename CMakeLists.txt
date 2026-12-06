cmake_minimum_required(VERSION 3.22)

# -----------------------------------------------------------------------------
# RadioMic — standalone low-latency microphone processor
# C++20 + JUCE. Phase 0: project skeleton (minimal window + smoke test).
# See docs/architecture.md (technical source of truth) and docs/plan.md.
# -----------------------------------------------------------------------------

# NOTE: JUCE requires a C compiler as well as C++ (JUCE 9 enforces this).
project(RadioMic
    VERSION 0.1.0
    DESCRIPTION "Standalone low-latency microphone processor"
    LANGUAGES C CXX)

# C++20 across all targets (AGENTS.md performance priorities; architecture §2).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------------------
# JUCE — pinned, reproducible. No second framework is introduced.
# JUCE version is pinned explicitly; see README.md "Dependencies".
# ---------------------------------------------------------------------------
set(RADIOMIC_JUCE_VERSION "9.0.6" CACHE STRING "Pinned JUCE version")
# Expected SHA-256 of the pinned JUCE source archive. Pinned tag + this hash
# makes the fetch reproducible. Set to empty to skip the hash check.
set(RADIOMIC_JUCE_SHA256
    "08D5A79BB59C6A9A8856215FF0CB3465A14DEC33406FDE2E4404626B3EFCAB21"
    CACHE STRING "SHA-256 of pinned JUCE archive")

include(FetchContent)
set(_juce_fetch_args
    URL "https://github.com/juce-framework/JUCE/archive/refs/tags/${RADIOMIC_JUCE_VERSION}.zip"
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
if(RADIOMIC_JUCE_SHA256)
    list(APPEND _juce_fetch_args URL_HASH "SHA256=${RADIOMIC_JUCE_SHA256}")
endif()
FetchContent_Declare(JUCE ${_juce_fetch_args})
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# Application target — standalone desktop app (Phase 0 minimal window).
# DSP engine is kept independent of UI/audio-device code (architecture §4/§13).
# ---------------------------------------------------------------------------
juce_add_gui_app(RadioMic
    PRODUCT_NAME "RadioMic"
    COMPANY_NAME "RadioMic"
    BUNDLE_ID "com.radiomic.app"
    VERSION "${PROJECT_VERSION}")

target_sources(RadioMic PRIVATE
    source/App/Main.cpp
    # Phase 1: audio engine + device service (real-time safe; no DSP yet)
    source/Audio/AudioEngine.cpp
    source/Audio/AudioDeviceService.cpp
    # Phase 2: DSP framework + parameter infrastructure (no concrete DSP effects yet)
    source/DSP/DspProcessor.cpp
    source/Parameters/ParameterStore.cpp
    # Phase 3: high-pass filter
    source/DSP/HighPassFilter.cpp
    # Phase 1: minimal app wiring + UI (not final UI; that is Phase 10)
    source/UI/Phase1Component.cpp)

target_include_directories(RadioMic PRIVATE source)

target_compile_features(RadioMic PRIVATE cxx_std_20)

target_link_libraries(RadioMic PRIVATE
    juce::juce_core
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

target_compile_definitions(RadioMic PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:RadioMic,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:RadioMic,JUCE_VERSION>")

# ---------------------------------------------------------------------------
# Tests — automated, runnable from a documented command (CTest).
# DSP modules are tested independently (AGENTS.md rule 4; plan Phase 0).
# ---------------------------------------------------------------------------
enable_testing()

add_executable(radiomic_tests
    Tests/smoke_test.cpp)

target_compile_features(radiomic_tests PRIVATE cxx_std_20)
target_link_libraries(radiomic_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(radiomic_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME smoke COMMAND radiomic_tests)

# Phase 1: pure pass-through / input-conditioning / metering + AudioEngine
# unit tests (no physical audio device required; hardware path is manual).
add_executable(passthrough_tests
    Tests/Audio/passthrough_test.cpp
    source/Audio/AudioEngine.cpp)

target_include_directories(passthrough_tests PRIVATE source)
target_compile_features(passthrough_tests PRIVATE cxx_std_20)
target_link_libraries(passthrough_tests PRIVATE
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(passthrough_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME passthrough COMMAND passthrough_tests)


# Phase 2: DSP framework + parameter infrastructure (no concrete DSP effects)
add_executable(dsp_framework_tests
    Tests/DSP/dsp_framework_test.cpp
    source/DSP/DspProcessor.cpp
    source/Parameters/ParameterStore.cpp
)

target_include_directories(dsp_framework_tests PRIVATE source)
target_compile_features(dsp_framework_tests PRIVATE cxx_std_20)
target_link_libraries(dsp_framework_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(dsp_framework_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME dsp_framework COMMAND dsp_framework_tests)

# Phase 3: high-pass filter
add_executable(hpf_tests
    Tests/DSP/hpf_test.cpp
    source/DSP/HighPassFilter.cpp
    source/DSP/DspProcessor.cpp)

target_include_directories(hpf_tests PRIVATE source)
target_compile_features(hpf_tests PRIVATE cxx_std_20)
target_link_libraries(hpf_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(hpf_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME hpf COMMAND hpf_tests)