cmake_minimum_required(VERSION 3.22)

# 10.15 is the floor: the NAM engine uses std::filesystem, which macOS does not have before it.
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Oldest macOS supported")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Apple Silicon and Intel")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Windows: no separate Visual C++ runtime to install.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(CabFever VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---- The name of the plugin: change it here. The two codes identify it to the DAWs, so do not
# ---- change them once people have projects that use the plugin.
set(PLUGIN_NAME    "Cab Fever")
set(PLUGIN_COMPANY "Marcello Nolasco")
set(PLUGIN_BUNDLE  "com.marcellonolasco.cabfever")
set(COMPANY_CODE   CbFv)
set(PLUGIN_CODE    Cab1)

option(CABFEVER_TESTS "Build the test program" OFF)
set(CABFEVER_JUCE_DIR "" CACHE PATH "Use this copy of JUCE in place of downloading it")
set(CABFEVER_NAM_DIR  "" CACHE PATH "Use this copy of NeuralAmpModelerCore (with submodules) in place of downloading it")

include(FetchContent)
if(CABFEVER_JUCE_DIR)
    add_subdirectory("${CABFEVER_JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(NOT CABFEVER_NAM_DIR)
    # SOURCE_SUBDIR names a folder without a CMakeLists.txt, so only the sources are downloaded.
    FetchContent_Declare(namcore
        GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
        GIT_TAG 98e6836298529c130241c3a54fc990a2c841f3ec
        GIT_SUBMODULES Dependencies/eigen
        SOURCE_SUBDIR NAM)
    FetchContent_MakeAvailable(namcore)
    set(CABFEVER_NAM_DIR "${namcore_SOURCE_DIR}")
endif()

# ---- NAM engine
file(GLOB_RECURSE NAM_SOURCES CONFIGURE_DEPENDS "${CABFEVER_NAM_DIR}/NAM/*.cpp")
add_library(nam_engine STATIC ${NAM_SOURCES})
target_include_directories(nam_engine SYSTEM PUBLIC
    "${CABFEVER_NAM_DIR}"
    "${CABFEVER_NAM_DIR}/Dependencies/eigen"
    "${CABFEVER_NAM_DIR}/Dependencies/nlohmann")
target_compile_definitions(nam_engine PUBLIC NAM_ENABLE_A2_FAST NAM_SAMPLE_FLOAT)
set_target_properties(nam_engine PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)
if(MSVC)
    target_compile_definitions(nam_engine PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES)
    target_compile_options(nam_engine PUBLIC /bigobj)
    target_compile_options(nam_engine PRIVATE /O2 /W0)
else()
    target_compile_options(nam_engine PRIVATE -O3 -fno-math-errno -w)
endif()

# ---- Plugin
set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(CabFever
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
    PRODUCT_NAME "${PLUGIN_NAME}"
    PLUGIN_NAME "${PLUGIN_NAME}"
    COMPANY_NAME "${PLUGIN_COMPANY}"
    BUNDLE_ID "${PLUGIN_BUNDLE}"
    PLUGIN_MANUFACTURER_CODE ${COMPANY_CODE}
    PLUGIN_CODE ${PLUGIN_CODE}
    COMPANY_WEBSITE "https://github.com/marcellonolasco/cab-fever"
    COMPANY_COPYRIGHT "Copyright (C) 2027 Marcello Nolasco. AGPL-3.0."
    DESCRIPTION "Stereo impulse response and NAM loader"
    FORMATS ${FORMATS}
    VST3_CATEGORIES Fx Simulator
    AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "To hear your guitar in the standalone app."
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(CabFeverAssets SOURCES
    Assets/background.jpg Assets/Inter-Regular.ttf Assets/Inter-Medium.ttf Assets/Inter-SemiBold.ttf)
set_target_properties(CabFeverAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(CabFever PRIVATE
    Source/Params.cpp Source/NamSlot.cpp Source/IrSlot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(CabFever PUBLIC Source)
target_compile_definitions(CabFever PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(CabFever
    PRIVATE CabFeverAssets nam_engine juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if(CABFEVER_TESTS)
    juce_add_console_app(CabFeverTests PRODUCT_NAME CabFeverTests)
    target_sources(CabFeverTests PRIVATE Tests/Tests.cpp)
    target_include_directories(CabFeverTests PRIVATE Source)
    target_compile_definitions(CabFeverTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        CABFEVER_MODELS="${CABFEVER_NAM_DIR}/example_models")
    target_link_libraries(CabFeverTests PRIVATE CabFever CabFeverAssets nam_engine juce::juce_audio_utils juce::juce_dsp)
endif()
