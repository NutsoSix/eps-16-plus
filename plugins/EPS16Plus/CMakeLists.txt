# EPS-16 PLUS: builds on its own (cmake -S . -B <dir>) or as part of audio-plugin-coder.
cmake_minimum_required(VERSION 3.22)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    project(EPS16Plus VERSION 1.0.0 LANGUAGES C CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(EPS16_JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../../_tools/JUCE" CACHE PATH "JUCE 9 checkout")
    add_subdirectory("${EPS16_JUCE}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
    if(MSVC)
        add_compile_options(/MP2)
    endif()
endif()

juce_add_binary_data(Eps16Assets HEADER_NAME "Eps16Assets.h" NAMESPACE Eps16Assets SOURCES
    Assets/ui/face.jpg Assets/ui/keys1.jpg Assets/ui/keys2.jpg Assets/ui/keys3.jpg Assets/ui/owner.png Assets/ui/hit.png
    Assets/fonts/ChakraPetch-Bold.ttf Assets/fonts/ChakraPetch-SemiBold.ttf Assets/fonts/VT323-Regular.ttf)

juce_add_plugin(EPS16Plus
    COMPANY_NAME "NutsoSix"  PLUGIN_MANUFACTURER_CODE Noiz  PLUGIN_CODE E16P
    PRODUCT_NAME "EPS-16 PLUS"  VERSION 1.0.0  FORMATS VST3 Standalone
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
    IS_SYNTH TRUE  NEEDS_MIDI_INPUT TRUE  NEEDS_MIDI_OUTPUT FALSE  IS_MIDI_EFFECT FALSE  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    MICROPHONE_PERMISSION_ENABLED TRUE  VST3_CATEGORIES Instrument Sampler  COPY_PLUGIN_AFTER_BUILD FALSE)

set(EPS16_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Engine.cpp Source/Factory.cpp Source/Library.cpp Source/disk/DiskImage.cpp)
set(EPS16_LIBS Eps16Assets juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_gui_extra juce::juce_recommended_config_flags)
set(EPS16_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_USE_MP3AUDIOFORMAT=1 _USE_MATH_DEFINES=1 NOMINMAX=1)
target_sources(EPS16Plus PRIVATE ${EPS16_SOURCES})
target_include_directories(EPS16Plus PRIVATE Source)
target_compile_definitions(EPS16Plus PUBLIC ${EPS16_DEFS} JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>)
target_link_libraries(EPS16Plus PRIVATE ${EPS16_LIBS} PUBLIC juce::juce_recommended_lto_flags)
target_sources(EPS16Plus_Standalone PRIVATE Source/standalone/Eps16StandaloneApp.cpp)
if(MSVC)
    set_source_files_properties(Source/Engine.cpp Source/Factory.cpp PROPERTIES COMPILE_OPTIONS "/fp:fast")
endif()

option(EPS16_TESTS "Build the tests" OFF)
if(EPS16_TESTS)
    juce_add_console_app(EpsPluginTests PRODUCT_NAME "EpsPluginTests")
    target_sources(EpsPluginTests PRIVATE Tests/PluginTests.cpp ${EPS16_SOURCES})
    target_include_directories(EpsPluginTests PRIVATE Source)
    target_compile_definitions(EpsPluginTests PRIVATE ${EPS16_DEFS} JucePlugin_Name="EPS-16 PLUS" JucePlugin_VersionString="1.0.0" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(EpsPluginTests PRIVATE ${EPS16_LIBS})
endif()
