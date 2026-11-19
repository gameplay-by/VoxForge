cmake_minimum_required(VERSION 3.22)
project(VoxForge VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Si ya tienes JUCE descargado: cmake -B build -DJUCE_LOCAL_PATH=C:/ruta/JUCE
set(JUCE_LOCAL_PATH "" CACHE PATH "Ruta a una copia local de JUCE (opcional)")
if(JUCE_LOCAL_PATH)
  add_subdirectory(${JUCE_LOCAL_PATH} JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

# Solo Windows: VST3 (+ aplicacion Standalone para probar sin DAW)
set(VF_FORMATS VST3 Standalone)

# Copiar el .vst3 a C:/Program Files/Common Files/VST3 tras compilar (requiere ejecutar como administrador)
option(VOXFORGE_INSTALL_AFTER_BUILD "Copiar el VST3 a la carpeta del sistema al compilar" OFF)

juce_add_plugin(VoxForge
  COMPANY_NAME "VoxForge"
  PLUGIN_MANUFACTURER_CODE Vxfg
  PLUGIN_CODE Vf01
  FORMATS ${VF_FORMATS}
  PRODUCT_NAME "VoxForge"
  VST3_CATEGORIES Fx
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  COPY_PLUGIN_AFTER_BUILD ${VOXFORGE_INSTALL_AFTER_BUILD})

target_sources(VoxForge PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp)

target_compile_options(VoxForge PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

target_compile_definitions(VoxForge PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(VoxForge
  PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)

# Test offline del motor DSP:  cmake -B build -DVOXFORGE_BUILD_TESTS=ON && cmake --build build --target VoxForgeTest
option(VOXFORGE_BUILD_TESTS "Compilar el test del DSP" OFF)
if(VOXFORGE_BUILD_TESTS)
  juce_add_console_app(VoxForgeTest PRODUCT_NAME "VoxForgeTest")
  target_sources(VoxForgeTest PRIVATE tests/DspTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
  target_compile_definitions(VoxForgeTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
  target_include_directories(VoxForgeTest PRIVATE Source)
  target_compile_options(VoxForgeTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
  target_link_libraries(VoxForgeTest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
