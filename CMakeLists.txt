cmake_minimum_required(VERSION 3.22)








project(OnAir
    VERSION 0.1.0
    DESCRIPTION "Standalone low-latency microphone processor"
    LANGUAGES C CXX)


set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)





set(ONAIR_JUCE_VERSION "9.0.6" CACHE STRING "Pinned JUCE version")


set(ONAIR_JUCE_SHA256
    "08D5A79BB59C6A9A8856215FF0CB3465A14DEC33406FDE2E4404626B3EFCAB21"
    CACHE STRING "SHA-256 of pinned JUCE archive")

include(FetchContent)
set(_juce_fetch_args
    URL "https://github.com/juce-framework/JUCE/archive/refs/tags/${ONAIR_JUCE_VERSION}.zip"
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
if(ONAIR_JUCE_SHA256)
    list(APPEND _juce_fetch_args URL_HASH "SHA256=${ONAIR_JUCE_SHA256}")
endif()
FetchContent_Declare(JUCE ${_juce_fetch_args})
FetchContent_MakeAvailable(JUCE)





juce_add_gui_app(OnAir
    PRODUCT_NAME "OnAir"
    COMPANY_NAME "OnAir"
    BUNDLE_ID "com.onair.app"
    VERSION "${PROJECT_VERSION}")

target_sources(OnAir PRIVATE
    source/App/Main.cpp

    source/Audio/AudioEngine.cpp
    source/Audio/AudioDeviceService.cpp
    source/Audio/VirtualMicRouter.cpp

    source/DSP/DspProcessor.cpp
    source/Parameters/ParameterStore.cpp

    source/DSP/HighPassFilter.cpp
    source/DSP/DownwardExpander.cpp
    source/DSP/DeEsser.cpp
    source/DSP/ParametricEQ.cpp
    source/DSP/Compressor.cpp
    source/DSP/Limiter.cpp
    source/Presets/PresetService.cpp

    source/UI/Phase1Component.cpp
    source/UI/MainComponent.cpp
    source/UI/OnAirLookAndFeel.cpp)

target_include_directories(OnAir PRIVATE source)

target_compile_features(OnAir PRIVATE cxx_std_20)

target_link_libraries(OnAir PRIVATE
    juce::juce_core
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

target_compile_definitions(OnAir PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:OnAir,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:OnAir,JUCE_VERSION>")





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



add_executable(passthrough_tests
    Tests/Audio/passthrough_test.cpp
    source/Audio/AudioEngine.cpp
    source/DSP/DspProcessor.cpp)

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

add_executable(expander_tests
    Tests/DSP/expander_test.cpp
    source/DSP/DownwardExpander.cpp
    source/DSP/DspProcessor.cpp)

target_include_directories(expander_tests PRIVATE source)
target_compile_features(expander_tests PRIVATE cxx_std_20)
target_link_libraries(expander_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(expander_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME expander COMMAND expander_tests)

add_executable(deesser_tests
    Tests/DSP/deesser_test.cpp
    source/DSP/DeEsser.cpp
    source/DSP/DspProcessor.cpp)

target_include_directories(deesser_tests PRIVATE source)
target_compile_features(deesser_tests PRIVATE cxx_std_20)
target_link_libraries(deesser_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(deesser_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME deesser COMMAND deesser_tests)

add_executable(eq_tests
    Tests/DSP/eq_test.cpp
    source/DSP/ParametricEQ.cpp
    source/DSP/DspProcessor.cpp)

target_include_directories(eq_tests PRIVATE source)
target_compile_features(eq_tests PRIVATE cxx_std_20)
target_link_libraries(eq_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(eq_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME eq COMMAND eq_tests)

add_executable(compressor_tests
    Tests/DSP/compressor_test.cpp
    source/DSP/Compressor.cpp
    source/DSP/DspProcessor.cpp)

target_include_directories(compressor_tests PRIVATE source)
target_compile_features(compressor_tests PRIVATE cxx_std_20)
target_link_libraries(compressor_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(compressor_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME compressor COMMAND compressor_tests)

add_executable(limiter_tests
    Tests/DSP/limiter_test.cpp
    source/DSP/Limiter.cpp
    source/DSP/DspProcessor.cpp)

target_include_directories(limiter_tests PRIVATE source)
target_compile_features(limiter_tests PRIVATE cxx_std_20)
target_link_libraries(limiter_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(limiter_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME limiter COMMAND limiter_tests)

add_executable(preset_tests
    Tests/State/preset_test.cpp
    source/Presets/PresetService.cpp
    source/DSP/DspProcessor.cpp
    source/DSP/HighPassFilter.cpp
    source/DSP/DownwardExpander.cpp
    source/DSP/DeEsser.cpp
    source/DSP/ParametricEQ.cpp
    source/DSP/Compressor.cpp
    source/DSP/Limiter.cpp
    source/Parameters/ParameterStore.cpp)

target_include_directories(preset_tests PRIVATE source)
target_compile_features(preset_tests PRIVATE cxx_std_20)
target_link_libraries(preset_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(preset_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME presets COMMAND preset_tests)

add_executable(chain_tests
    Tests/Integration/full_chain_test.cpp
    source/DSP/DspProcessor.cpp
    source/DSP/HighPassFilter.cpp
    source/DSP/DownwardExpander.cpp
    source/DSP/DeEsser.cpp
    source/DSP/ParametricEQ.cpp
    source/DSP/Compressor.cpp
    source/DSP/Limiter.cpp)

target_include_directories(chain_tests PRIVATE source)
target_compile_features(chain_tests PRIVATE cxx_std_20)
target_link_libraries(chain_tests PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
target_compile_definitions(chain_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME full_chain COMMAND chain_tests)

add_executable(benchmark
    Tests/Integration/benchmark.cpp
    source/DSP/DspProcessor.cpp
    source/DSP/HighPassFilter.cpp
    source/DSP/DownwardExpander.cpp
    source/DSP/DeEsser.cpp
    source/DSP/ParametricEQ.cpp
    source/DSP/Compressor.cpp
    source/DSP/Limiter.cpp)

target_include_directories(benchmark PRIVATE source)
target_compile_features(benchmark PRIVATE cxx_std_20)
target_link_libraries(benchmark PRIVATE
    juce::juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)
target_compile_definitions(benchmark PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

add_test(NAME benchmark COMMAND benchmark)

add_executable(virtual_mic_tests
    Tests/Audio/virtual_mic_test.cpp
    source/Audio/VirtualMicRouter.cpp)

target_include_directories(virtual_mic_tests PRIVATE source)
target_compile_features(virtual_mic_tests PRIVATE cxx_std_20)
target_link_libraries(virtual_mic_tests PRIVATE
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

add_test(NAME virtual_mic COMMAND virtual_mic_tests)