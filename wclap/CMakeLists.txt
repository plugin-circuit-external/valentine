# Valentine as a WCLAP, see circuit-forge/cmake/circuit-forge.cmake for the two configurations. Needs the submodule libs/ff_meters.
cmake_minimum_required(VERSION 3.25)
project(valentine-wclap VERSION 1.0.1 LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CIRCUIT_FORGE "${CMAKE_CURRENT_LIST_DIR}/../../circuit-forge" CACHE PATH "circuit-forge checkout")

set(CIRCUIT_FORGE_JUCE_DEFINITIONS
    JucePlugin_Name="Valentine" JucePlugin_Desc="Valentine" JucePlugin_Manufacturer="Tote Bag Labs"
    JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
    JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0)
include("${CIRCUIT_FORGE}/cmake/circuit-forge-juce.cmake")

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(SRC "${ROOT}/src")
set(TOTE_BAG "${ROOT}/libs/tote_bag")
set(BUNDLE "${CMAKE_BINARY_DIR}/valentine.wclap")

# The original's version.h, with the commit the port is based on
block()
    set(CURRENT_VERSION "${PROJECT_VERSION}")
    set(GIT_COMMIT_HASH "e707669")
    configure_file("${ROOT}/version.h.in" "${CMAKE_CURRENT_BINARY_DIR}/generated/version.h")
endblock()

set(BINARY_DATA)
if(CIRCUIT_FORGE_VARIANT STREQUAL "editor") # only the editor has fonts and pictures
    circuit_forge_binary_data(BINARY_DATA BinaryData "${SRC}/gui/assets/fonts/Roboto-Regular.ttf"
        "${SRC}/gui/assets/fonts/RobotoMono-Regular.ttf" "${SRC}/gui/assets/fonts/RobotoMono-Medium.ttf"
        "${SRC}/gui/assets/logos/val_totebag_logo.svg" "${TOTE_BAG}/assets/arrow_left.svg" "${TOTE_BAG}/assets/arrow_right.svg"
        "${TOTE_BAG}/assets/totie_pink.svg" "${TOTE_BAG}/assets/totie_outline.svg" "${TOTE_BAG}/assets/totie_watermark.svg")
endif()

add_library(valentine_processor OBJECT "${SRC}/PluginProcessor.cpp"
    "${TOTE_BAG}/dsp/Compressor.cpp" "${TOTE_BAG}/dsp/DigiDegraders.cpp" "${TOTE_BAG}/dsp/EnvelopeDetector.cpp"
    "${TOTE_BAG}/dsp/Saturation.cpp" "${TOTE_BAG}/juce_gui/managers/ToteBagPresetManager.cpp" ${BINARY_DATA})
target_include_directories(valentine_processor PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}" "${CMAKE_CURRENT_BINARY_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/generated" "${SRC}" "${ROOT}/libs")
target_compile_definitions(valentine_processor PUBLIC JUCE_ENABLE_LIVE_CONSTANT_EDITOR=0
    $<$<NOT:$<STREQUAL:${CIRCUIT_FORGE_VARIANT},editor>>:VALENTINE_HEADLESS=1>)
target_compile_options(valentine_processor PRIVATE -w)
target_link_libraries(valentine_processor PUBLIC circuit_forge_juce)

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    file(GLOB PANELS "${SRC}/gui/panels/*.cpp" "${TOTE_BAG}/juce_gui/components/panels/*.cpp")
    file(GLOB WIDGETS "${TOTE_BAG}/juce_gui/components/widgets/*.cpp")
    set(FONTS "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans.ttf" "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans-Bold.ttf")
    circuit_forge_binary_data(WEB_FONTS WebFonts ${FONTS})
    add_executable(valentine_editor editor.cpp "${SRC}/PluginEditor.cpp" ${PANELS} ${WIDGETS}
        "${TOTE_BAG}/juce_gui/lookandfeel/LookAndFeel.cpp" "${TOTE_BAG}/juce_gui/managers/RadioButtonGroupManager.cpp"
        "${TOTE_BAG}/juce_gui/utilities/GraphicsUtilities.cpp" "${TOTE_BAG}/juce_gui/utilities/tbl_font.cpp"
        "${ROOT}/libs/ff_meters/ff_meters.cpp" ${WEB_FONTS})
    target_compile_options(valentine_editor PRIVATE -w)
    target_link_libraries(valentine_editor PRIVATE valentine_processor)
    circuit_forge_editor(valentine_editor BUNDLE "${BUNDLE}" PAGE "${CMAKE_CURRENT_LIST_DIR}/index.html")
else()
    add_executable(valentine_module module.cpp "${CIRCUIT_FORGE}/modules/wclap_juce/plugin.cpp")
    target_link_libraries(valentine_module PRIVATE valentine_processor)
    circuit_forge_module(valentine_module BUNDLE "${BUNDLE}")
    add_custom_command(TARGET valentine_module POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy "${ROOT}/LICENSE" "${BUNDLE}/LICENSE" VERBATIM)
endif()
