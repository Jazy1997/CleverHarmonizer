cmake_minimum_required(VERSION 3.24)
project(CleverVoicing VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ─── JUCE path ───────────────────────────────────────────────────────────────
# Pass -DJUCE_PATH=<path> to cmake, or edit the default below.
if(NOT DEFINED JUCE_PATH)
    set(JUCE_PATH "C:/JUCE" CACHE PATH "Path to JUCE framework root")
endif()

if(NOT EXISTS "${JUCE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR
        "JUCE not found at '${JUCE_PATH}'.\n"
        "Clone JUCE with:\n"
        "  git clone https://github.com/juce-framework/JUCE.git C:/JUCE\n"
        "Then re-run cmake with -DJUCE_PATH=C:/JUCE")
endif()

add_subdirectory(${JUCE_PATH} "${CMAKE_BINARY_DIR}/JUCE")

# ─── Plugin target ───────────────────────────────────────────────────────────
juce_add_plugin(CleverVoicing
    VERSION                         "1.0.0"
    COMPANY_NAME                    "GiacomoStudio"
    PLUGIN_MANUFACTURER_CODE        "GcSt"
    PLUGIN_CODE                     "ClVo"
    FORMATS                         VST3 Standalone
    PRODUCT_NAME                    "CleverVoicing"

    IS_SYNTH                        FALSE
    NEEDS_MIDI_INPUT                FALSE
    NEEDS_MIDI_OUTPUT               FALSE
    IS_MIDI_EFFECT                  FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS     FALSE
    COPY_PLUGIN_AFTER_BUILD         FALSE

    VST3_CATEGORIES                 "Fx|PitchShift"
)

# ─── Sources ─────────────────────────────────────────────────────────────────
target_sources(CleverVoicing PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PitchDetector.cpp
    Source/PhaseVocoder.cpp
    Source/VoicingMatrix.cpp
    Source/GlideProcessor.cpp
    Source/VoicingTableEditor.cpp
)

# Generate JuceHeader.h (makes #include <JuceHeader.h> work in source files)
juce_generate_juce_header(CleverVoicing)

target_include_directories(CleverVoicing PRIVATE Source)

# ─── Compile definitions ─────────────────────────────────────────────────────
target_compile_definitions(CleverVoicing
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_MODAL_LOOPS_PERMITTED=1
)

# ─── Link libraries ──────────────────────────────────────────────────────────
target_link_libraries(CleverVoicing
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
