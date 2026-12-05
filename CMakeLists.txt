cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal binary")
    endif()
endif()

project(TonnetzWalker VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE — fetched automatically. Use a local checkout with -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

set(PLUG_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PLUG_FORMATS AU)
endif()

# The plugin shows in Live as "Tonnetz Walker"; the bundle file is TonnetzWalker (no spaces, so CI paths stay simple)
juce_add_plugin(TonnetzWalker
    PRODUCT_NAME                "TonnetzWalker"
    PLUGIN_NAME                 "Tonnetz Walker"
    COMPANY_NAME                "Jon Pape"
    BUNDLE_ID                   "com.jonpape.tonnetzwalker"
    PLUGIN_MANUFACTURER_CODE    Jpap
    PLUGIN_CODE                 Tnzw
    FORMATS                     ${PLUG_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Generator
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED    TRUE
)

# Embedded fonts (SIL Open Font License): Inter and IBM Plex Mono, subset to Latin
juce_add_binary_data(PlugAssets SOURCES
    Resources/fonts/Inter-SemiBold.ttf
    Resources/fonts/Inter-Regular.ttf
    Resources/fonts/IBMPlexMono-Medium.ttf)

set(PLUG_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/ui/Widgets.cpp
    Source/ui/Lattice.cpp
)

target_sources(TonnetzWalker PRIVATE ${PLUG_SOURCES})
target_include_directories(TonnetzWalker PRIVATE Source Source/ui)

target_compile_definitions(TonnetzWalker PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

if(NOT MSVC)
    target_compile_options(TonnetzWalker PRIVATE -Wno-sign-conversion)
endif()

target_link_libraries(TonnetzWalker
    PRIVATE
        PlugAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Offline test (MIDI output, timing, voicings, state, built-in voice) plus an editor screenshot
option(PLUG_BUILD_RENDER_TEST "Build the offline render test tool" OFF)
if(PLUG_BUILD_RENDER_TEST)
    juce_add_console_app(RenderTest PRODUCT_NAME "RenderTest")
    target_sources(RenderTest PRIVATE tests/RenderTest.cpp ${PLUG_SOURCES})
    target_include_directories(RenderTest PRIVATE Source Source/ui)
    target_compile_definitions(RenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(RenderTest PRIVATE
        PlugAssets juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
