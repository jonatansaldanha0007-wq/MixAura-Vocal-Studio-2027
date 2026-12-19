cmake_minimum_required(VERSION 3.22)
project(MixAuraVocalMixPremium VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# JUCE: use a local copy (-DJUCE_PATH=C:/JUCE) or download JUCE 7.0.12 automatically.
set(JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (optional)")
option(MIXAURA_VST3_MANIFEST "Generate VST3 moduleinfo.json (requires running the plugin on the build machine)" ON)

if(JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 7.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Ed25519 response verification for the universal SONIVEX licensing API.
set(SODIUM_DISABLE_TESTS ON CACHE BOOL "" FORCE)
FetchContent_Declare(libsodium GIT_REPOSITORY https://github.com/jedisct1/libsodium.git GIT_TAG 1.0.20-RELEASE GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(libsodium)


juce_add_plugin(MixAura
    COMPANY_NAME "MixAura"
    COMPANY_WEBSITE "https://mixaura.app"
    PLUGIN_MANUFACTURER_CODE Mxau
    PLUGIN_CODE MxVp
    PRODUCT_NAME "MixAura Vocal Premium"
    BUNDLE_ID com.mixaura.vocalmixpremium
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Dynamics EQ
    VST3_AUTO_MANIFEST ${MIXAURA_VST3_MANIFEST}
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(MixAura)
juce_add_binary_data(MixAuraAssets SOURCES Resources/dragon.jpg Resources/roars/roar_a.wav Resources/roars/roar_b.wav)

target_sources(MixAura PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UniversalLicense.cpp)

target_include_directories(MixAura PRIVATE Source)

target_compile_definitions(MixAura PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MixAura
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        MixAuraAssets
        sodium
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(MixAura PRIVATE /utf-8)
endif()

if(MINGW)
    # MinGW 13 headers no longer pull in <cstring> transitively (only affects MinGW builds)
    target_compile_options(MixAura PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-include$<SEMICOLON>cstring>)
    target_link_options(MixAura PUBLIC -static -static-libgcc -static-libstdc++)
endif()

# ---- Optional headless DSP test suite (cmake -DMIXAURA_BUILD_TESTS=ON) ----
option(MIXAURA_BUILD_TESTS "Build the MixAura DSP test executable" OFF)
if(MIXAURA_BUILD_TESTS)
    juce_add_console_app(MixAuraTests PRODUCT_NAME "MixAuraTests")
    juce_add_binary_data(MixAuraTestAssets SOURCES Resources/dragon.jpg Resources/roars/roar_a.wav Resources/roars/roar_b.wav)
    juce_generate_juce_header(MixAuraTests)
    target_sources(MixAuraTests PRIVATE Tests/ProcessorTests.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/UniversalLicense.cpp)
    target_include_directories(MixAuraTests PRIVATE Source)
    target_compile_definitions(MixAuraTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(MixAuraTests PRIVATE juce::juce_audio_utils juce::juce_dsp MixAuraTestAssets sodium juce::juce_recommended_config_flags)
endif()
