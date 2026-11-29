cmake_minimum_required(VERSION 3.22)
project(SummitTLA100A VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)

# JUCE als Submodul/Ordner ./JUCE oder: cmake -DJUCE_DIR=C:\pfad\zu\JUCE ..
if(NOT DEFINED JUCE_DIR)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
        add_subdirectory(JUCE)
    else()
        message(FATAL_ERROR "JUCE fehlt: git clone --depth 1 https://github.com/juce-framework/JUCE.git JUCE")
    endif()
else()
    add_subdirectory("${JUCE_DIR}" juce)
endif()

juce_add_plugin(SummitTLA100A
    COMPANY_NAME "Gemini100 Audio"
    PLUGIN_MANUFACTURER_CODE GmA1
    PLUGIN_CODE Stla
    FORMATS VST3 Standalone
    PRODUCT_NAME "Summit TLA-100A Style Compressor"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
)

juce_generate_juce_header(SummitTLA100A)
target_sources(SummitTLA100A PRIVATE Plugin.cpp)
target_compile_definitions(SummitTLA100A PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(SummitTLA100A PRIVATE
    juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra
    juce::juce_recommended_config_flags)
