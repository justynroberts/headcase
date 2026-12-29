cmake_minimum_required(VERSION 3.22)
project(Headcase VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# JUCE: use a local checkout if HEADCASE_JUCE_PATH points at one, otherwise fetch the pinned tag.
set(HEADCASE_JUCE_PATH "" CACHE PATH "Path to a JUCE checkout (optional)")
if(HEADCASE_JUCE_PATH AND EXISTS "${HEADCASE_JUCE_PATH}/CMakeLists.txt")
    add_subdirectory("${HEADCASE_JUCE_PATH}" juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(HEADCASE_FORMATS VST3 AU Standalone)
    option(HEADCASE_INSTALL "Copy the plugins to ~/Library after a build" ON)
    set(HEADCASE_COPY ${HEADCASE_INSTALL})
else()
    set(HEADCASE_FORMATS VST3 Standalone)
    set(HEADCASE_COPY FALSE)
endif()

juce_add_plugin(Headcase
    COMPANY_NAME "Fintonlabs"
    BUNDLE_ID "com.fintonlabs.headcase"
    PLUGIN_MANUFACTURER_CODE Fntl
    PLUGIN_CODE Fhdc
    FORMATS ${HEADCASE_FORMATS}
    PRODUCT_NAME "Headcase"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.png"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${HEADCASE_COPY}
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Headcase places the sound from your audio input around your head."
    VST3_CATEGORIES Fx Spatial
    AU_MAIN_TYPE kAudioUnitType_Effect)

# CLAP, through clap-juce-extensions: a local checkout with -DHEADCASE_CLAP_PATH, otherwise the pinned commit is fetched.
# CLAP_ID never changes: hosts find the plug-in by it.
set(HEADCASE_CLAP_PATH "" CACHE PATH "Path to a clap-juce-extensions checkout (optional)")
if(HEADCASE_CLAP_PATH)
    add_subdirectory("${HEADCASE_CLAP_PATH}" clap-juce-extensions EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(clap-juce-extensions GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git GIT_TAG 7adee3a1bd4684d4caa5601100e364abccff4b4d)
    FetchContent_MakeAvailable(clap-juce-extensions)
endif()
clap_juce_extensions_plugin(TARGET Headcase CLAP_ID "com.fintonlabs.headcase" CLAP_FEATURES audio-effect stereo)

juce_add_binary_data(HeadcaseAssets SOURCES
    assets/Barlow-Regular.ttf assets/Barlow-Medium.ttf assets/Barlow-SemiBold.ttf
    assets/head-top.png assets/head-side.png
    assets/ear-top-left.png assets/ear-top-right.png assets/ear-side-right.png)
set_target_properties(HeadcaseAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(Headcase PRIVATE plugin/Processor.cpp plugin/Editor.cpp)
if(APPLE)
    target_sources(Headcase PRIVATE plugin/ReduceMotion.mm)
    target_link_libraries(Headcase PRIVATE "-framework AppKit")
endif()
target_include_directories(Headcase PUBLIC core plugin)
target_compile_definitions(Headcase PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
option(HEADCASE_LTO "Link-time optimisation (slower to build)" OFF)
target_link_libraries(Headcase
    PRIVATE HeadcaseAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(HEADCASE_LTO)
    target_link_libraries(Headcase PUBLIC juce::juce_recommended_lto_flags)
endif()

# ---- tests and tools (the engine ones need no JUCE) ----
enable_testing()
add_executable(headcase_engine_tests tests/engine_tests.cpp)
target_include_directories(headcase_engine_tests PRIVATE core)
add_test(NAME engine COMMAND headcase_engine_tests)

# also draws the README pictures: headcase_plugin_tests --snapshots <folder>
juce_add_console_app(headcase_plugin_tests PRODUCT_NAME "headcase_plugin_tests")
target_sources(headcase_plugin_tests PRIVATE tests/plugin_tests.cpp tools/snapshot.cpp)
target_link_libraries(headcase_plugin_tests PRIVATE Headcase juce::juce_audio_utils)
add_test(NAME plugin COMMAND headcase_plugin_tests)
