cmake_minimum_required(VERSION 3.12)

# Pull in SDK (must be before project)
include(pico_sdk_import.cmake)

project(pico_nGL C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_compile_options(-Wall -Wextra -O3)

add_executable(pico_nGL)

# From vga-pio

# must match with pio filename and executable name from above
pico_generate_pio_header(pico_nGL ${CMAKE_CURRENT_SOURCE_DIR}/vga-pio/hsync.pio)
pico_generate_pio_header(pico_nGL ${CMAKE_CURRENT_SOURCE_DIR}/vga-pio/vsync.pio)
pico_generate_pio_header(pico_nGL ${CMAKE_CURRENT_SOURCE_DIR}/vga-pio/rgb.pio)

target_sources(pico_nGL PRIVATE vga-pio/vga.c)

target_link_libraries(pico_nGL PRIVATE pico_stdlib hardware_pio hardware_dma)

# must match with executable name
pico_add_extra_outputs(pico_nGL)
