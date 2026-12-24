cmake_minimum_required (VERSION 3.22)
project (SevenPhasesRemote VERSION 0.1.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>") # sin VC++ Redistributable
option (BUILD_DEV_HOST "Programa de consola que simula un DAW para probar" OFF)

include (FetchContent)
FetchContent_Declare (JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW ON)
FetchContent_MakeAvailable (JUCE)

juce_add_plugin (SevenPhasesRemote
    COMPANY_NAME "Estudio"
    PRODUCT_NAME "Seven Phases Remote"
    BUNDLE_ID "com.estudio.sevenphasesremote"
    PLUGIN_MANUFACTURER_CODE Estu
    PLUGIN_CODE SPhR
    FORMATS VST3
    VST3_CATEGORIES Fx Analyzer
    COPY_PLUGIN_AFTER_BUILD OFF)

set (SOURCES plugin/src/Processor.cpp plugin/src/Link.cpp plugin/src/Editor.cpp)
set (DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
set (LIBS juce::juce_audio_utils)

target_sources (SevenPhasesRemote PRIVATE ${SOURCES} plugin/src/Entry.cpp)
target_compile_definitions (SevenPhasesRemote PUBLIC ${DEFS})
target_link_libraries (SevenPhasesRemote PRIVATE ${LIBS}
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if (BUILD_DEV_HOST)
    juce_add_console_app (DevHost PRODUCT_NAME "DevHost")
    target_sources (DevHost PRIVATE ${SOURCES} tests/DevHost.cpp)
    target_compile_definitions (DevHost PRIVATE ${DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (DevHost PRIVATE ${LIBS} juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
