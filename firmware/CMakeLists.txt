
# Target Raspberry Pi Pico 2 (RP2350)
set(PICO_BOARD pico2)
set(PICO_PLATFORM rp2350)
cmake_minimum_required(VERSION 3.13)

# Initialize Pico SDK
set(PICO_SDK_PATH "/home/jordan/Documents/pico-sdk")
set(PICO_EXTRAS_PATH "/home/jordan/Documents/pico-extras")

if(NOT EXISTS "${PICO_SDK_PATH}/pico_sdk_init.cmake")
    message(FATAL_ERROR "Pico SDK not found at ${PICO_SDK_PATH}")
endif()

include(${PICO_SDK_PATH}/pico_sdk_init.cmake)

project(drum_machine C CXX ASM)

# Initialize the SDK
pico_sdk_init()

# Initialize pico-extras (provides pico_audio_i2s)
set(PICO_EXTRAS_PATH "${PICO_EXTRAS_PATH}" CACHE PATH "Path to pico-extras")
if(EXISTS "${PICO_EXTRAS_PATH}/pico_extras_init.cmake")
    include(${PICO_EXTRAS_PATH}/pico_extras_init.cmake)
    pico_extras_init()
endif()

# RP2350 spinlock workaround for pico_audio
add_compile_definitions(PICO_AUDIO_RP2350_OVERLAY_SDK_SPINLOCKS=1)

# I2S pin overrides
add_compile_definitions(PICO_AUDIO_I2S_DATA_PIN=18)
add_compile_definitions(PICO_AUDIO_I2S_CLOCK_PIN_BASE=16)

# Set up the executable



add_executable(drum_machine
    src/main.c
    src/config.h
    src/shared.h
    src/shared.c
    src/audio.c
    src/audio.h
    src/inputs.c
    src/inputs.h
    src/sequencer.c
    src/sequencer.h
    src/display.c
    src/display.h
)

# Generate samples.h from wavs folder
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/src/samples.h
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/tools/wav2header.py ${CMAKE_CURRENT_SOURCE_DIR}/wavs ${CMAKE_CURRENT_SOURCE_DIR}/src/samples.h
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/wav2header.py
    COMMENT "Generating samples.h from WAV files"
)
target_sources(drum_machine PRIVATE src/samples.h)


# Link Pico SDK libraries
target_link_libraries(drum_machine
    pico_stdlib
    hardware_dma
    hardware_i2c
    hardware_pio
    hardware_clocks
    hardware_resets
    hardware_irq
    pico_multicore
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

# Enable output of binary, hex, uf2, etc.
pico_enable_stdio_usb(drum_machine 0)
pico_enable_stdio_uart(drum_machine 1)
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
