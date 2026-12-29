cmake_minimum_required(VERSION 3.25)

# This tells cmake we have goodies in the /cmake folder
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include (PamplejuceVersion)

# Modern concise way to add dependencies to your project
include (CPM)

# Configures universal binaries and decides which version of macOS to support
include(PamplejuceMacOS)

# Couple tweaks that IMO should be JUCE defaults
include(JUCEDefaults)

# This is the internal name of the project and the name of JUCE's shared code target
# Note: This cannot have spaces (it may be 2024, but you can't have it all!)
# Worry not, JUCE's PRODUCT_NAME can have spaces (and is what DAWs display)
set(PROJECT_NAME "Lumiere")

# One codebase builds two plugins that install side by side:
#   Dev:     the workbench and every test control. Keeps the IDs existing sessions use.
#   Product: the customer plugin, with only the finished GUI.
# Each edition has its own build folder: Builds for Dev, Builds/Product for Product.
set(LUMIERE_EDITION "Dev" CACHE STRING "Which plugin to build: Dev or Product")
set_property(CACHE LUMIERE_EDITION PROPERTY STRINGS Dev Product)

# Used for the macOS bundle name and installers
set(COMPANY_NAME "Beyond Analog")

# PLUGIN_MANUFACTURER_CODE and PLUGIN_CODE are what hosts save in sessions.
# Never change Product's once it has shipped: customers' sessions would lose the plugin.
set(PLUGIN_MANUFACTURER_CODE BADA)
if(LUMIERE_EDITION STREQUAL "Product")
    set(PRODUCT_NAME "Lumiere")
    set(BUNDLE_ID "com.beyondanalog.lumiere")
    set(PLUGIN_CODE Lmr1)
    set(LUMIERE_PRODUCT_EDITION 1)
elseif(LUMIERE_EDITION STREQUAL "Dev")
    set(PRODUCT_NAME "Lumiere Dev")
    set(BUNDLE_ID "com.beyondanalog.lumiere.dev")
    set(PLUGIN_CODE NOR1)
    set(LUMIERE_PRODUCT_EDITION 0)
else()
    message(FATAL_ERROR "LUMIERE_EDITION must be Dev or Product, not ${LUMIERE_EDITION}")
endif()

# Change me! Set the plugin formats you want built
# Valid choices: AAX Unity VST VST3 AU AUv3 Standalone
set(FORMATS Standalone AU VST3)

# Force JUCE to work with sccache
# instruct MSVC to embed debug info (/Z7) instead of emitting a .pdb
set(CMAKE_POLICY_DEFAULT_CMP0141        NEW      CACHE STRING "" FORCE)
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded CACHE STRING "" FORCE)

# For simplicity, the name of the CMake project is also the name of the target
project(${PROJECT_NAME} VERSION ${CURRENT_VERSION})

# Log build environment info (after project() so compiler info is available)
include(PamplejuceLog)

# Defines the pamplejuce_* functions we call below (also fetches Catch2 at include time)
include(PamplejuceFunctions)

# JUCE is setup as a submodule in the /JUCE folder
# Locally, you must run `git submodule update --init --recursive` once
# and later `git submodule update --remote --merge` to keep it up to date
# On Github Actions, this is done as a part of actions/checkout
add_subdirectory(JUCE)

# Add CLAP format
add_subdirectory(modules/clap-juce-extensions EXCLUDE_FROM_ALL)

# Add any other modules you want modules here, before the juce_add_plugin call
# juce_add_module(modules/my_module)

# This adds the melatonin inspector module
add_subdirectory (modules/melatonin_inspector)

# See `docs/CMake API.md` in the JUCE repo for all config options
juce_add_plugin("${PROJECT_NAME}"
    # Icons for the standalone app
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icon.png"

    COMPANY_NAME "${COMPANY_NAME}"
    BUNDLE_ID "${BUNDLE_ID}"
    IS_SYNTH FALSE

    # JUCE's unconditional copy step lets Debug overwrite the DAW's Release copy.
    # Deployment is gated to Release below.
    COPY_PLUGIN_AFTER_BUILD FALSE

    # A four-character plugin id
    # First character MUST be uppercase for AU formats
    PLUGIN_MANUFACTURER_CODE "${PLUGIN_MANUFACTURER_CODE}"

    # A unique four-character plugin id
    # Note: this must have at least one upper-case character
    PLUGIN_CODE "${PLUGIN_CODE}"
    FORMATS "${FORMATS}"

    # The name of your final executable
    # This is how it's listed in the DAW
    # This can be different from PROJECT_NAME and can have spaces!
    # You might want to use v${MAJOR_VERSION} here once you go to v2...
    PRODUCT_NAME "${PRODUCT_NAME}")

# Keep development builds out of the live plugin folders. Stage and verify
# Release bundles before replacing installed copies, retaining recoverable backups.
if(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    foreach(plugin_target IN ITEMS ${PROJECT_NAME}_VST3 ${PROJECT_NAME}_AU)
        if(TARGET ${plugin_target})
            get_target_property(plugin_source ${plugin_target} JUCE_PLUGIN_ARTEFACT_FILE)
            get_target_property(plugin_destination ${plugin_target} JUCE_PLUGIN_COPY_DIR)
            set(deploy_after ${plugin_target})
            if(CMAKE_GENERATOR STREQUAL "Xcode" AND plugin_target STREQUAL "${PROJECT_NAME}_AU")
                # Xcode signs AU bundles after their POST_BUILD scripts. The
                # normal three-format build finishes with Standalone; make it
                # wait for the signed AU, then copy that completed bundle.
                set(deploy_after ${PROJECT_NAME}_Standalone)
                add_dependencies(${deploy_after} ${plugin_target})
            endif()
            add_custom_command(TARGET ${deploy_after} POST_BUILD
                COMMAND "${CMAKE_COMMAND}"
                    "-Dconfig=$<CONFIG>"
                    "-Dsrc=$<GENEX_EVAL:${plugin_source}>"
                    "-Ddest=$<GENEX_EVAL:${plugin_destination}>"
                    "-Dbackup_root=${CMAKE_BINARY_DIR}/plugin-backups"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/scripts/CopyReleasePlugin.cmake"
                VERBATIM)
        endif()
    endforeach()
endif()

# Keep Xcode's AUv3 framework metadata consistent and copy signed bundles intact.
if(CMAKE_GENERATOR STREQUAL "Xcode" AND TARGET ${PROJECT_NAME}_AUv3_Framework)
    set_target_properties(${PROJECT_NAME}_AUv3_Framework PROPERTIES
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${BUNDLE_ID}.internal")
    set_target_properties(${PROJECT_NAME}_Standalone PROPERTIES
        XCODE_ATTRIBUTE_COPY_PHASE_STRIP NO)
endif()

# This lets us use our code in both the JUCE targets and our Test target
# Without running into ODR violations
add_library(SharedCode INTERFACE)

clap_juce_extensions_plugin(TARGET "${PROJECT_NAME}"
    CLAP_ID "${BUNDLE_ID}"
    CLAP_FEATURES audio-effect)

# Enable fast math, C++23 and a few other target defaults
pamplejuce_shared_code_defaults()


# Keep the plugin, editor, meter, and DSP sources explicit for Xcode.
set(SourceFiles
    source/PeakAccumulator.h
    source/WindowSize.h
    source/MeterBallistics.h
    source/StereoLevelMeter.h
    source/StereoLevelMeter.cpp
    source/BaParameters.h
    source/BaParameters.cpp
    source/GainLink.h
    source/LinkedGesture.h
    source/GainLinkController.h
    source/GainLinkController.cpp
    source/ControlLinkController.h
    source/ControlLinkController.cpp
    source/CompressorParameters.h
    source/SidechainEq.h
    source/LevelHistory.h
    source/Voicing.h
    source/VoicingState.h
    source/VoicingPanel.h
    source/TransformerVoicing.h
    source/TubeVoicing.h
    source/GainTubeVoicing.h
    source/DetectorVoicing.h
    source/UnitVoicing.h
    source/AirVoicing.h
    source/dsp/UnitTolerance.h
    source/dsp/Saturation.h
    source/TransformerMeasurement.h
    source/TransformerMeasurement.cpp
    source/TransformerMeasurementView.h
    source/TransformerMeasurementView.cpp
    source/TransformerVoicingState.h
    source/TransformerVoicingPanel.h
    source/TransformerVoicingPanel.cpp
    source/PanelArt.h
    source/PanelArt.cpp
    source/PanelControls.h
    source/FoldOutPanels.h
    source/FoldOutPanels.cpp
    source/PanelControls.cpp
    source/InsidePanel.h
    source/InsidePanel.cpp
    source/TallMeters.h
    source/TallMeters.cpp
    source/FrontPanel.h
    source/FrontPanel.cpp
    source/GainReductionMeter.h
    source/GainReductionMeter.cpp
    source/PluginEditor.h
    source/PluginEditor.cpp
    source/OversamplingChoice.h
    source/SwitchableSignalPath.h
    source/SwitchableSignalPath.cpp
    source/PluginProcessor.h
    source/PluginProcessor.cpp
    source/dsp/DbGainEnvelope.h
    source/dsp/TransformerSettings.h
    source/dsp/MagneticOversampling.h
    source/dsp/VtbTransformerCore.h
    source/dsp/VtbTransformerCore.cpp
    source/dsp/VtbOutputTransformer.h
    source/dsp/VtbOutputTransformer.cpp
    source/modules/ModuleContract.h
    source/modules/TransformerModule.h
    source/modules/TriodeModel.h
    source/modules/CathodeFollower.h
    source/dsp/Biquad.h
    source/dsp/LowFrequencyMono.h
    source/dsp/LowFrequencyMono.cpp
    source/dsp/GainTube.h
    source/dsp/GainTube.cpp
    source/dsp/AmpTube.h
    source/dsp/AmpTube.cpp
    source/dsp/AnalogDetector.h
    source/dsp/AnalogDetector.cpp
    source/dsp/AirStage.h
    source/dsp/AirStage.cpp
    source/dsp/BaSignalPath.h
    source/dsp/BaSignalPath.cpp
    source/dsp/SidechainFilterSettings.h
    source/dsp/SidechainFilter.h
    source/dsp/SidechainFilter.cpp
    source/dsp/SidechainEqFilter.h
    source/dsp/SidechainEqFilter.cpp
    source/dsp/SoftKneeGainComputer.h
    source/dsp/StereoCompressor.h
    source/dsp/StereoCompressor.cpp)
target_sources(SharedCode INTERFACE ${SourceFiles})

# Adds a BinaryData target for embedding assets into the binary
pamplejuce_add_assets()

# MacOS only: Cleans up folder and target organization on Xcode.
pamplejuce_xcode_prettify()

# This is where you can set preprocessor definitions for JUCE and your plugin
target_compile_definitions(SharedCode
    INTERFACE

    # JUCE_WEB_BROWSER and JUCE_USE_CURL off by default
    JUCE_WEB_BROWSER=0  # If you set this to 1, add `NEEDS_WEB_BROWSER TRUE` to the `juce_add_plugin` call
    JUCE_USE_CURL=0     # If you set this to 1, add `NEEDS_CURL TRUE` to the `juce_add_plugin` call
    JUCE_VST3_CAN_REPLACE_VST2=0

    # Uncomment if you are paying for a an Indie/Pro license or releasing under GPLv3
    # JUCE_DISPLAY_SPLASH_SCREEN=0

    # lets the app known if we're Debug or Release
    CMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
    VERSION="${CURRENT_VERSION}"

    # JucePlugin_Name is for some reason doesn't use the nicer PRODUCT_NAME
    PRODUCT_NAME_WITHOUT_VERSION="${PRODUCT_NAME}"

    # 1 in the customer plugin, which leaves out the workbench and test controls
    LUMIERE_PRODUCT_EDITION=${LUMIERE_PRODUCT_EDITION}
)

# Link to any other modules you added (with juce_add_module) here!
# Usually JUCE modules must have PRIVATE visibility
# See https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md#juce_add_module
# However, with Pamplejuce, you'll link modules to SharedCode with INTERFACE visibility
# This allows the JUCE plugin targets and the Tests target to link against it
target_link_libraries(SharedCode
    INTERFACE
    Assets
    melatonin_inspector
    juce_audio_utils
    juce_audio_processors
    juce_dsp
    juce_gui_basics
    juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Link the JUCE plugin targets our SharedCode target
target_link_libraries("${PROJECT_NAME}" PRIVATE SharedCode)

# JUCE's disabled ARA/LV2 support leaves empty objects in the shared-code archive.
if(APPLE)
    set_property(TARGET "${PROJECT_NAME}" APPEND PROPERTY
        STATIC_LIBRARY_OPTIONS -no_warning_for_no_symbols)
endif()

# Intel IPP is disabled for local development
# include(PamplejuceIPP)

# Everything related to the tests target
pamplejuce_add_tests()

# Module-contract research. TransformerModule.h (and ModuleContract.h) joined
# SharedCode when the owner moved variant C into the live build; the rest of
# the contract research stays Tests-only.


# A separate target for Benchmarks (keeps the Tests target fast)
pamplejuce_add_benchmarks()

# Output some config for CI (like our PRODUCT_NAME)
include(GitHubENV)
