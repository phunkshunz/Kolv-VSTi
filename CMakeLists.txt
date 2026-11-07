cmake_minimum_required(VERSION 3.22)

project(KOLV VERSION 1.4.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: bygg in C++-runtime i pluginet, så att köparen inte behöver installera något extra
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE hämtas automatiskt vid bygget
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

# Format kan begränsas vid testbyggen, t.ex. -DKOLV_FORMATS=VST3
set(KOLV_FORMATS "VST3;AU;Standalone" CACHE STRING "Pluginformat att bygga")

# Linux: bygg även LV2
set(PHZ_EXTRA_FORMATS "")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(PHZ_EXTRA_FORMATS LV2)
endif()
# DEMO: cmake -DKOLV_DEMO=ON ger KOLV-DEMO, ett eget plugin som kan ligga bredvid fullversionen
option(KOLV_DEMO "Bygg demoversionen" OFF)
if(KOLV_DEMO)
    set(KOLV_PRODUCT "KOLV-DEMO")
    set(KOLV_BUNDLE "com.phunkshunz.kolvdemo")
    set(KOLV_CODE Kdem)
    set(KOLV_LV2 "https://phunkshunz.github.io/lv2/KolvDemo")
else()
    set(KOLV_PRODUCT "KOLV")
    set(KOLV_BUNDLE "com.phunkshunz.kolv")
    set(KOLV_CODE Kolv)
    set(KOLV_LV2 "https://phunkshunz.github.io/lv2/Kolv")
endif()

juce_add_plugin(Kolv
    COMPANY_NAME "phunkshunz"
    PRODUCT_NAME "${KOLV_PRODUCT}"
    BUNDLE_ID "${KOLV_BUNDLE}"
    PLUGIN_MANUFACTURER_CODE Phnk
    PLUGIN_CODE ${KOLV_CODE}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    LV2URI "${KOLV_LV2}"
    FORMATS ${KOLV_FORMATS} ${PHZ_EXTRA_FORMATS})

target_sources(Kolv
    PRIVATE
        src/PluginProcessor.cpp
        src/PluginEditor.cpp
        src/SampleLib.cpp)

# BETONGS ljudbibliotek (235 FLAC-filer) byggs in i pluginet
file(GLOB KOLV_LIBRARY CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/library/*.flac)
juce_add_binary_data(KolvData SOURCES ${KOLV_LIBRARY})

target_include_directories(Kolv PRIVATE src)

if(KOLV_DEMO)
    target_compile_definitions(Kolv PUBLIC KOLV_DEMO=1)
endif()

target_compile_definitions(Kolv
    PUBLIC
        JUCE_ALSA=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_AU=1
        JUCE_JACK=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Kolv
    PRIVATE
        KolvData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# MSVC: läs källkoden som UTF-8, så att å, ä och ö blir rätt
if(MSVC)
    if(TARGET Kolv)
        target_compile_options(Kolv PRIVATE /utf-8 /bigobj)
    endif()
endif()
