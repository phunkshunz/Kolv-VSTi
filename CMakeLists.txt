cmake_minimum_required(VERSION 3.22)

project(KOLV VERSION 1.10.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: bygg in C++-runtime i pluginet, så att köparen inte behöver installera något extra
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE hämtas automatiskt vid bygget (eller från JUCE_DIR om den finns lokalt)
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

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

# Testverktyg: cmake -B build -DKOLV_TESTS=ON (panelbild utan fönster)
option(KOLV_TESTS "Bygg testverktygen" OFF)
if(KOLV_TESTS)
    juce_add_console_app(KolvTest PRODUCT_NAME "KolvTest")
    target_sources(KolvTest PRIVATE tests/plugin_test.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/SampleLib.cpp)
    target_include_directories(KolvTest PRIVATE src)
    target_compile_definitions(KolvTest PRIVATE JUCE_ALSA=0 JUCE_JACK=0 JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="KOLV" JucePlugin_IsSynth=1 KOLV_TEST_UNLOCKED=1
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0)
    target_link_libraries(KolvTest PRIVATE KolvData juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(KolvSnapshot PRODUCT_NAME "KolvSnapshot")
    target_sources(KolvSnapshot PRIVATE tests/gui_snapshot.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/SampleLib.cpp)
    target_include_directories(KolvSnapshot PRIVATE src)
    target_compile_definitions(KolvSnapshot PRIVATE JUCE_ALSA=0 JUCE_JACK=0 JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="KOLV" JucePlugin_IsSynth=1 KOLV_TEST_UNLOCKED=1
        $<$<BOOL:${KOLV_DEMO}>:KOLV_DEMO=1>)
    option(KOLV_MINIMAL_LINUX "Lokalt bygge utan X-tillägg" OFF)
    if(KOLV_MINIMAL_LINUX)
        target_compile_definitions(KolvSnapshot PRIVATE JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0 JUCE_USE_XSHM=0)
    endif()
    target_link_libraries(KolvSnapshot PRIVATE KolvData juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    if(MSVC)
        target_compile_options(KolvSnapshot PRIVATE /utf-8 /bigobj)
    endif()
endif()
