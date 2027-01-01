cmake_minimum_required(VERSION 3.22)

# Apple Silicon native build, macOS 11+ (first macOS with arm64 support)
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target architecture")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(BeatIt VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # for clangd / VS Code
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Used from another project (FetchContent / add_subdirectory), only the analysis
# core is wanted: the app and the test are off unless asked for.
option(BEATIT_BUILD_APP   "Build the GUI app" ${PROJECT_IS_TOP_LEVEL})
option(BEATIT_BUILD_TESTS "Build the headless analyzer test" ${PROJECT_IS_TOP_LEVEL})

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# ---------------------------------------------------------------- JUCE
# A parent project that already has JUCE keeps its own.
if(NOT TARGET juce::juce_core)
    FetchContent_Declare(JUCE
        URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.15.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ------------------------------------------------------ libsamplerate
set(LIBSAMPLERATE_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LIBSAMPLERATE_INSTALL  OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING          OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS      OFF CACHE BOOL "" FORCE)
FetchContent_Declare(libsamplerate
    GIT_REPOSITORY https://github.com/libsndfile/libsamplerate.git
    GIT_TAG        0.2.2
    GIT_SHALLOW    TRUE)
# libsamplerate 0.2.2 declares cmake_minimum_required < 3.5, which CMake 4 rejects
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_MakeAvailable(libsamplerate)
unset(CMAKE_POLICY_VERSION_MINIMUM)

# -------------------------------------------------------------- BTrack
# BTrack's own CMake hard-codes a Homebrew libsamplerate, so we only fetch
# the sources and compile them ourselves (Kiss FFT backend, bundled).
FetchContent_Declare(btrack
    GIT_REPOSITORY https://github.com/adamstark/BTrack.git
    GIT_TAG        9d6127618a5679e9caa74c594b88f1d74f0e035f
    SOURCE_SUBDIR  _no_cmake_)   # populate only, don't run its CMakeLists
FetchContent_MakeAvailable(btrack)

add_library(btrack STATIC
    ${btrack_SOURCE_DIR}/src/BTrack.cpp
    ${btrack_SOURCE_DIR}/src/OnsetDetectionFunction.cpp
    ${btrack_SOURCE_DIR}/libs/kiss_fft130/kiss_fft.c)
target_include_directories(btrack SYSTEM PUBLIC
    ${btrack_SOURCE_DIR}/src
    ${btrack_SOURCE_DIR}/libs/kiss_fft130)
target_compile_definitions(btrack PUBLIC USE_KISS_FFT)
target_link_libraries(btrack PUBLIC samplerate)
target_compile_options(btrack PRIVATE -w)
# Linkable into plug-ins and other shared libraries too.
set_target_properties(btrack samplerate PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ------------------------------------------- analysis core (no GUI deps)
# An INTERFACE library: its sources are compiled into each target that links
# it, with that target's JUCE (JUCE modules are INTERFACE libraries, so wrapping
# them in a static lib would duplicate module code). Other projects use it as
# beatit::core; the target must also link juce_audio_basics and juce_audio_formats.
add_library(beatit_core INTERFACE)
add_library(beatit::core ALIAS beatit_core)
target_sources(beatit_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/BeatAnalyzer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/TempoMap.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/MidiExporter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/ReaperExporter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/AudioPadder.cpp)
target_include_directories(beatit_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src/core)
target_link_libraries(beatit_core INTERFACE btrack)

set(BEATIT_COMMON_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

# ----------------------------------------------------------------- App
if(BEATIT_BUILD_APP)
juce_add_gui_app(BeatIt
    PRODUCT_NAME "Beat It"
    BUNDLE_ID "com.beatit.tempomapper"
    COMPANY_NAME "Beat It"
    VERSION ${PROJECT_VERSION}
    ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/resources/icon_1024.png
    ICON_SMALL ${CMAKE_CURRENT_SOURCE_DIR}/resources/icon_1024.png
    DOCUMENT_EXTENSIONS wav mp3 aif aiff flac m4a
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE)

target_sources(BeatIt PRIVATE
    src/app/Main.cpp
    src/app/MainComponent.cpp
    src/app/AudioEngine.cpp
    src/app/WaveformView.cpp
    src/app/TempoCurveView.cpp)

# JUCE's generated .icns only contains the large sizes; replace it with the
# complete set (16..1024 px) made by tools/make_icon.py
add_custom_command(TARGET BeatIt POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_CURRENT_SOURCE_DIR}/resources/AppIcon.icns
            "$<TARGET_BUNDLE_CONTENT_DIR:BeatIt>/Resources/AppIcon.icns"
    COMMENT "Installing full-size app icon")

target_include_directories(BeatIt PRIVATE src/app)
target_compile_definitions(BeatIt PRIVATE ${BEATIT_COMMON_DEFS}
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:BeatIt,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:BeatIt,JUCE_VERSION>")

target_link_libraries(BeatIt PRIVATE
    beatit::core
    juce::juce_gui_extra
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------- Test
if(BEATIT_BUILD_TESTS)
    juce_add_console_app(BeatItTest PRODUCT_NAME "BeatItTest")
    target_sources(BeatItTest PRIVATE src/app/AudioEngine.cpp tests/AnalyzerTest.cpp)
    target_include_directories(BeatItTest PRIVATE src/app)
    target_compile_definitions(BeatItTest PRIVATE ${BEATIT_COMMON_DEFS})
    target_link_libraries(BeatItTest PRIVATE
        beatit::core
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_recommended_config_flags)
endif()
