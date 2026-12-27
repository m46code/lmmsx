cmake_minimum_required(VERSION 3.16)
project(lmms_midisketch_studio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# === MIDISketch pure C++17 engine ===
add_library(midisketch STATIC
    src/core/MidiSketch.cpp
)
target_include_directories(midisketch PUBLIC include)
target_compile_definitions(midisketch PUBLIC MIDISKETCH_STANDALONE)

# === SpectralQ4 pure 64-bit DSP engine ===
add_library(spectralq4_dsp STATIC
    plugins/SpectralQ4/SpectralQ4Dsp.cpp
)
target_include_directories(spectralq4_dsp PUBLIC plugins/SpectralQ4)
target_compile_definitions(spectralq4_dsp PUBLIC MIDISKETCH_STANDALONE)

# === StudioSampler pure C++17 DSP engine ===
add_library(studiosampler_dsp STATIC
    plugins/StudioSampler/StudioSamplerDsp.cpp
)
target_include_directories(studiosampler_dsp PUBLIC plugins/StudioSampler)

# === PitchCraft pure C++17 pitch/time correction DSP engine ===
add_library(pitchcraft_dsp STATIC
    plugins/PitchCraft/PitchCraftDsp.cpp
)
target_include_directories(pitchcraft_dsp PUBLIC plugins/PitchCraft)

# === Studio DAW pure C++17 core modules ===
add_library(studio_core STATIC
    src/core/PatternManager.cpp
    src/core/ChannelRack.cpp
    src/core/StudioKeymap.cpp
    src/core/NoteTools.cpp
    src/core/FlexibleRouting.cpp
    src/core/MediaBrowserCore.cpp
    src/core/PluginAutoScanner.cpp
    src/core/ThemeTweaker.cpp
    src/core/HybridAutomation.cpp
    src/core/ReaperFxChain.cpp
    src/core/WindowWorkspace.cpp
    src/core/UnifiedPreset.cpp
)
target_include_directories(studio_core PUBLIC include)

foreach(tgt midisketch spectralq4_dsp studiosampler_dsp pitchcraft_dsp studio_core)
    target_compile_definitions(${tgt} PUBLIC NOMINMAX _USE_MATH_DEFINES)
    if(MSVC)
        target_compile_options(${tgt} PRIVATE /W4 /wd4189 /permissive- /EHsc /utf-8)
    else()
        target_compile_options(${tgt} PRIVATE -Wall -Wextra -Werror -pedantic-errors)
    endif()
endforeach()

find_package(Threads REQUIRED)
target_link_libraries(studio_core PUBLIC Threads::Threads)

# === Standalone Unit Tests (9 suites) ===
enable_testing()

function(add_studio_test test_name test_src)
    add_executable(${test_name} ${test_src})
    target_link_libraries(${test_name} PRIVATE ${ARGN})
    if(MSVC)
        target_compile_options(${test_name} PRIVATE /W4 /wd4189 /permissive- /EHsc /utf-8)
    else()
        target_compile_options(${test_name} PRIVATE -Wall -Wextra -Werror -pedantic-errors)
    endif()
    add_test(NAME ${test_name} COMMAND ${test_name})
endfunction()

add_studio_test(midisketch_unit_test tests/midisketch_unit_test.cpp midisketch)
add_studio_test(spectralq4_unit_test tests/spectralq4_unit_test.cpp spectralq4_dsp)
add_studio_test(studio_modules_unit_test tests/studio_modules_unit_test.cpp studio_core studiosampler_dsp)
add_studio_test(pitchcraft_unit_test tests/pitchcraft_unit_test.cpp pitchcraft_dsp)
add_studio_test(theme_tweaker_unit_test tests/theme_tweaker_unit_test.cpp studio_core)
add_studio_test(hybrid_automation_unit_test tests/hybrid_automation_unit_test.cpp studio_core)
add_studio_test(reaper_fx_chain_unit_test tests/reaper_fx_chain_unit_test.cpp studio_core)
add_studio_test(window_workspace_unit_test tests/window_workspace_unit_test.cpp studio_core)
add_studio_test(unified_preset_unit_test tests/unified_preset_unit_test.cpp studio_core)
