cmake_minimum_required(VERSION 3.12)

project(pico_i2s_audio)

# Find Pico SDK
if(NOT PICO_SDK_PATH)
    set(PICO_SDK_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../pico-sdk")
endif()

include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

pico_sdk_init()

# Create library
add_library(pico_i2s_audio STATIC)

target_sources(pico_i2s_audio PRIVATE
    src/pico_i2s_audio.c
)

target_include_directories(pico_i2s_audio PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(pico_i2s_audio PRIVATE
    pico_stdlib
    hardware_pio
    hardware_dma
    hardware_clocks
    hardware_gpio
)

# Example executables
add_subdirectory(examples)