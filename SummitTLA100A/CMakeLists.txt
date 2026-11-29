cmake_minimum_required(VERSION 3.22)

project(SummitTLA100A VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE liegt entweder als Submodul unter ./JUCE oder als Pfad:
#   cmake -DJUCE_DIR=C:\path\to\JUCE ..
if(NOT DEFINED JUCE_DIR)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
        add_subdirectory(JUCE)
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE/CMakeLists.txt")
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../JUCE" JUCE)
    else()
        message(FATAL_ERROR
            "JUCE nicht gefunden. Bitte JUCE klonen nach ./JUCE (oder ../JUCE) oder -DJUCE_DIR=<pfad> angeben.")
    endif()
else()
    add_subdirectory("${JUCE_DIR}" juce)
endif()

juce_add_plugin(SummitTLA100A
    COMPANY_NAME "Gemini100 Audio"
    PLUGIN_MANUFACTURER_CODE GmA1
    PLUGIN_CODE Stla
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Summit TLA-100A Style Compressor"
    BUNDLE_ID "com.gemini100.summittla100a"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(SummitTLA100A)

target_sources(SummitTLA100A PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_include_directories(SummitTLA100A PRIVATE Source)

target_compile_definitions(SummitTLA100A PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_HOST_CROSS_PLATFORM_UID=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(SummitTLA100A PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
)
