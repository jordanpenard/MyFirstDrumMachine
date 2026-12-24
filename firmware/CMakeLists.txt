
# Target Raspberry Pi Pico 2 (RP2350)
set(PICO_BOARD pico2)
set(PICO_PLATFORM rp2350)
cmake_minimum_required(VERSION 3.13)

if(NOT EXISTS "${PICO_SDK_PATH}/pico_sdk_init.cmake")
    message(FATAL_ERROR "Pico SDK not found at ${PICO_SDK_PATH}")
endif()

include(${PICO_SDK_PATH}/pico_sdk_init.cmake)

project(drum_machine C CXX ASM)

# Initialize the SDK
pico_sdk_init()

# pico-extras provides pico_audio_i2s. It has no pico_extras_init.cmake
# (the old code checked for one and silently skipped it); the needed
# subdirectories are added explicitly below. Fail early with a clear
# message if the path is wrong.
set(PICO_EXTRAS_PATH "${PICO_EXTRAS_PATH}" CACHE PATH "Path to pico-extras")
if(NOT EXISTS "${PICO_EXTRAS_PATH}/src/common/pico_audio/CMakeLists.txt")
    message(FATAL_ERROR "pico-extras not found at ${PICO_EXTRAS_PATH}")
endif()

# Automatically download the pico_ssd1306 repository from GitHub
include(FetchContent)
# Pinned to a specific commit (was tracking the moving main branch).
FetchContent_Declare(
    pico_ssd1306
    GIT_REPOSITORY https://github.com/daschr/pico-ssd1306.git
    GIT_TAG        8467f5b06ebd7bfa7b53e4ebc83dfdc6f396e4eb
)
FetchContent_MakeAvailable(pico_ssd1306)

# Set up the executable
add_executable(drum_machine
    src/main.c
    src/config.h
    src/shared.h
    src/shared.c
    src/audio.c
    src/audio.h
    src/sequencer_clock.h
    src/voice_allocator.h
    src/audio_mix.h
    src/inputs.c
    src/inputs.h
    src/leds.c
    src/leds.h
    src/display.c
    src/display.h
)

# Generate samples.h from WAV samples + bitmap icons.
# The header is generated into the build directory (not the source
# tree), and the custom command depends on the generator script, every
# icon, and every downloaded WAV, so editing any of them regenerates
# the header and rebuilds dependents. CONFIGURE_DEPENDS re-globs at
# build time so newly downloaded WAVs are picked up as dependencies.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
# wav2header.py needs Pillow for icon conversion; fail at configure
# time with a clear message instead of mid-build.
execute_process(
    COMMAND ${Python3_EXECUTABLE} -c "import PIL"
    RESULT_VARIABLE PILLOW_CHECK_RESULT
    OUTPUT_QUIET ERROR_QUIET)
if(NOT PILLOW_CHECK_RESULT EQUAL 0)
    message(FATAL_ERROR
        "Python Pillow is required to generate samples.h. "
        "Install it with: pip install Pillow (or apt install python3-pil)")
endif()
option(ALLOW_MISSING_SAMPLES
    "Build with silent fallback if a sample cannot be downloaded/read" OFF)
if(ALLOW_MISSING_SAMPLES)
    set(WAV2HEADER_EXTRA_ARGS --allow-missing-samples)
endif()
file(GLOB SAMPLE_ICONS CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/icons/*.bmp)
file(GLOB_RECURSE SAMPLE_WAVS CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/wavs/*.wav)
set(GENERATED_SAMPLES_H ${CMAKE_CURRENT_BINARY_DIR}/generated/samples.h)
add_custom_command(
    OUTPUT ${GENERATED_SAMPLES_H}
    COMMAND ${CMAKE_COMMAND} -E make_directory
            ${CMAKE_CURRENT_BINARY_DIR}/generated
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/wav2header.py
            ${CMAKE_CURRENT_SOURCE_DIR}/wavs
            ${CMAKE_CURRENT_SOURCE_DIR}/icons
            ${GENERATED_SAMPLES_H}
            ${WAV2HEADER_EXTRA_ARGS}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/wav2header.py
            ${SAMPLE_ICONS}
            ${SAMPLE_WAVS}
    COMMENT "Generating samples.h from WAV files and icons"
    VERBATIM
)
target_sources(drum_machine PRIVATE ${GENERATED_SAMPLES_H})
target_include_directories(drum_machine PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}/generated)

# Wrap the downloaded pico_ssd1306 C/H files into a linkable CMake library target
add_library(pico_ssd1306 INTERFACE)
target_sources(pico_ssd1306 INTERFACE
    ${pico_ssd1306_SOURCE_DIR}/ssd1306.c
)
target_include_directories(pico_ssd1306 INTERFACE
    ${pico_ssd1306_SOURCE_DIR}
)
target_link_libraries(pico_ssd1306 INTERFACE
    pico_stdlib
    hardware_i2c
)

# Link Pico SDK libraries
target_link_libraries(drum_machine
    pico_stdlib
    hardware_dma
    hardware_pio
    hardware_clocks
    hardware_resets
    hardware_irq
    pico_multicore
    pico_ssd1306
)

# Add pico_util_buffer (needed by pico_audio)
add_subdirectory(${PICO_EXTRAS_PATH}/src/common/pico_util_buffer
                 ${CMAKE_BINARY_DIR}/pico_util_buffer)

# Add pico_audio (needed by pico_audio_i2s)
add_subdirectory(${PICO_EXTRAS_PATH}/src/common/pico_audio
                 ${CMAKE_BINARY_DIR}/pico_audio)

# Add pico_audio_i2s
add_subdirectory(${PICO_EXTRAS_PATH}/src/rp2_common/pico_audio_i2s
                 ${CMAKE_BINARY_DIR}/pico_audio_i2s)

target_include_directories(drum_machine PRIVATE
    ${PICO_EXTRAS_PATH}/src/common/pico_audio/include
    ${PICO_EXTRAS_PATH}/src/rp2_common/pico_audio_i2s/include
    ${PICO_EXTRAS_PATH}/src/common/pico_util_buffer/include
)

target_link_libraries(drum_machine
    pico_stdlib
    hardware_dma
    hardware_pio
    hardware_irq
    pico_audio_i2s
)

target_compile_definitions(drum_machine PRIVATE
    # compile time configuration of I2S
    PICO_AUDIO_I2S_MONO_INPUT=1
    AUDIO_ON_CORE1=1
)

# Enable output of binary, hex, uf2, etc.
pico_enable_stdio_usb(drum_machine 1)
pico_enable_stdio_uart(drum_machine 0)
pico_set_program_name(drum_machine "Pico Drum Machine")
pico_add_extra_outputs(drum_machine)

# Set compiler options for RP2350
target_compile_options(drum_machine PRIVATE
    -Wall
    -Wextra
    -O2
    -ffunction-sections
    -fdata-sections
)
