cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")

project(AutoRoll VERSION 1.5.2)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # 8 Dec 2026: self-contained Windows build, no VC++ redist needed

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(AUTOROLL_COPY_PLUGIN_AFTER_BUILD "Copy built plugins into local plug-in folders" OFF)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.13
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(AutoRoll
    COMPANY_NAME "99Hertz"
    BUNDLE_ID "com.99hertz.autoroll"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${AUTOROLL_COPY_PLUGIN_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE Hz99
    PLUGIN_CODE ARol
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Drum
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "AutoRoll")

file(GLOB AUTOROLL_SOUNDS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Sounds/*.wav")
juce_add_binary_data(AutoRollData SOURCES
    ${AUTOROLL_SOUNDS}
    Resources/Fonts/BarlowCondensed-Bold.ttf
    Resources/Fonts/BarlowCondensed-SemiBold.ttf
    Resources/Fonts/BarlowCondensed-Medium.ttf
    Resources/Fonts/ShareTechMono-Regular.ttf)
set_target_properties(AutoRollData PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(AUTOROLL_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/RollEngine.cpp
    Source/Finder/DrumAnalysis.cpp
    Source/Finder/DrumLibrary.cpp
    Source/Finder/FinderPanel.cpp
    Source/Licence/Licence.cpp
    Source/Licence/tweetnacl.c)

target_sources(AutoRoll PRIVATE ${AUTOROLL_SOURCES})
juce_generate_juce_header(AutoRoll)

target_compile_definitions(AutoRoll PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_compile_features(AutoRoll PUBLIC cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(AutoRoll PRIVATE -Wno-implicit-int-conversion-on-negation -Wno-switch-enum)
endif()

target_link_libraries(AutoRoll
    PRIVATE AutoRollData juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Offline tests: roll timing curves, sample-accurate sync, loops / jumps, clicks, gating, state, licence, UI snapshots, demos.
option(AUTOROLL_BUILD_TEST "Build the offline test app" OFF)
if(AUTOROLL_BUILD_TEST)
    juce_add_console_app(AutoRollTest PRODUCT_NAME "AutoRollTest")
    juce_generate_juce_header(AutoRollTest)
    target_sources(AutoRollTest PRIVATE Test/Main.cpp ${AUTOROLL_SOURCES})
    target_include_directories(AutoRollTest PRIVATE Source)
    target_compile_definitions(AutoRollTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        AUTOROLL_TEST=1 JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_Name="AutoRoll" JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Build_Standalone=0)
    target_compile_features(AutoRollTest PRIVATE cxx_std_17)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(AutoRollTest PRIVATE -Wno-implicit-int-conversion-on-negation -Wno-switch-enum)
    endif()
    target_link_libraries(AutoRollTest PRIVATE AutoRollData juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography juce::juce_recommended_config_flags)
endif()
