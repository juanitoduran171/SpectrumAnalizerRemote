cmake_minimum_required (VERSION 3.22)
set (CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "")
set (CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
project (SevenPhasesRemote VERSION 0.3.1 LANGUAGES C CXX)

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
    PRODUCT_NAME "Remote Analyzer"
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

# La misma pieza sin DAW: audio del escritorio (Windows) o de una entrada.
juce_add_gui_app (RemoteAnalyzerApp
    COMPANY_NAME "Estudio"
    PRODUCT_NAME "Remote Analyzer"
    BUNDLE_ID "com.estudio.remoteanalyzer.app"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/ipad/Resources/Icon-76@2x.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Remote Analyzer analyzes the audio input you choose. / Remote Analyzer analiza la entrada de audio que elijas.")
target_sources (RemoteAnalyzerApp PRIVATE ${SOURCES} standalone/Main.cpp standalone/Loopback.cpp standalone/Background.cpp)
if (APPLE)
    target_sources (RemoteAnalyzerApp PRIVATE standalone/Background.mm)
endif()
target_include_directories (RemoteAnalyzerApp PRIVATE plugin/src)
target_compile_definitions (RemoteAnalyzerApp PRIVATE ${DEFS}
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:RemoteAnalyzerApp,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:RemoteAnalyzerApp,JUCE_VERSION>")
target_link_libraries (RemoteAnalyzerApp PRIVATE ${LIBS}
    juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Plugin DSP de Winamp: 32 bits, configurar con -A Win32
if (WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    add_library (dsp_remoteanalyzer MODULE ${SOURCES} winamp/dsp.cpp)
    set_target_properties (dsp_remoteanalyzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/winamp LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/winamp)
    target_include_directories (dsp_remoteanalyzer PRIVATE plugin/src)
    target_compile_definitions (dsp_remoteanalyzer PRIVATE ${DEFS} JUCE_STANDALONE_APPLICATION=0 JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_link_libraries (dsp_remoteanalyzer PRIVATE ${LIBS} juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_executable (winamp_host EXCLUDE_FROM_ALL tests/winamp_host.cpp)
endif()

if (BUILD_DEV_HOST)
    juce_add_console_app (DevHost PRODUCT_NAME "DevHost")
    target_sources (DevHost PRIVATE ${SOURCES} tests/DevHost.cpp)
    target_compile_definitions (DevHost PRIVATE ${DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (DevHost PRIVATE ${LIBS} juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
