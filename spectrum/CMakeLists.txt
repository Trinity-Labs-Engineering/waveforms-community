cmake_minimum_required(VERSION 3.22)

project(artemis_spectrum VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(JUCE_SOURCE_DIR "" CACHE PATH "Path to a JUCE source checkout")

if(NOT JUCE_SOURCE_DIR)
    set(JUCE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../juce")
endif()
if(NOT EXISTS "${JUCE_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE was not found. Set JUCE_SOURCE_DIR (expected ${JUCE_SOURCE_DIR}).")
endif()

add_subdirectory("${JUCE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

add_library(spectrum_core STATIC
    src/SpectrumEngine.cpp
    src/SpectrumEngine.h
)
set_target_properties(spectrum_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(spectrum_core PUBLIC src)
target_link_libraries(spectrum_core PUBLIC juce::juce_dsp)
target_compile_definitions(spectrum_core PUBLIC JUCE_USE_CURL=0)

juce_add_plugin(spectrum
    COMPANY_NAME "Trinity Labs"
    BUNDLE_ID "uk.co.trinity-labs.spectrum"
    PLUGIN_MANUFACTURER_CODE TrLb
    PLUGIN_CODE Sp40
    PRODUCT_NAME "Artemis Spectrum"
    DESCRIPTION "Passive 20 Hz to 20 kHz spectrum analyser"
    LV2URI "https://trinity-labs.co.uk/plugins/spectrum"
    FORMATS Standalone LV2 VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_sources(spectrum PRIVATE
    src/PluginProcessor.cpp
    src/PluginProcessor.h
    src/SpectrumHttpServer.cpp
    src/SpectrumHttpServer.h
)
target_sources(spectrum_Standalone PRIVATE src/StandaloneApp.cpp)
target_link_libraries(spectrum PRIVATE
    spectrum_core
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)
if(CMAKE_CROSSCOMPILING)
    # JUCE enables warnings for system headers; Raspberry Pi's glibc/ALSA
    # headers intentionally use GNU zero-length arrays and compatibility
    # redeclarations. They are not actionable Spectrum warnings.
    target_compile_options(spectrum PRIVATE -Wno-system-headers)
endif()
target_compile_definitions(spectrum PUBLIC
    JUCE_ALSA=1
    JUCE_JACK=1
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

enable_testing()
add_executable(spectrum_tests tests/SpectrumEngineTests.cpp)
target_link_libraries(spectrum_tests PRIVATE spectrum_core juce::juce_audio_basics)
add_test(NAME spectrum_engine COMMAND spectrum_tests)
