cmake_minimum_required(VERSION 3.22)

project(artemis_compressor VERSION 1.0.0 LANGUAGES C CXX)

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

add_library(compressor_meter_core STATIC
    src/CompressorMeterEngine.cpp
    src/CompressorMeterEngine.h
)
set_target_properties(compressor_meter_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(compressor_meter_core PUBLIC src)
target_link_libraries(compressor_meter_core PUBLIC juce::juce_audio_basics)
target_compile_definitions(compressor_meter_core PUBLIC JUCE_USE_CURL=0)

juce_add_plugin(compressor_meter
    COMPANY_NAME "Trinity Labs"
    BUNDLE_ID "uk.co.trinity-labs.compressor-meter"
    PLUGIN_MANUFACTURER_CODE TrLb
    PLUGIN_CODE Cmtr
    PRODUCT_NAME "Artemis Compressor"
    DESCRIPTION "Passive compressor transfer and gain-reduction monitor"
    LV2URI "https://trinity-labs.co.uk/plugins/compressor-meter"
    FORMATS Standalone LV2 VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

target_sources(compressor_meter PRIVATE
    src/PluginProcessor.cpp
    src/PluginProcessor.h
    src/CompressorHttpServer.cpp
    src/CompressorHttpServer.h
)
target_sources(compressor_meter_Standalone PRIVATE src/StandaloneApp.cpp)
target_link_libraries(compressor_meter PRIVATE
    compressor_meter_core
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)
if(CMAKE_CROSSCOMPILING)
    target_compile_options(compressor_meter PRIVATE -Wno-system-headers)
endif()
target_compile_definitions(compressor_meter PUBLIC
    JUCE_ALSA=1
    JUCE_JACK=1
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

enable_testing()
add_executable(compressor_meter_tests tests/CompressorMeterEngineTests.cpp)
target_link_libraries(compressor_meter_tests PRIVATE compressor_meter_core juce::juce_audio_basics)
add_test(NAME compressor_meter_engine COMMAND compressor_meter_tests)
