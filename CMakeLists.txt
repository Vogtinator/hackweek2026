cmake_minimum_required(VERSION 3.12)

option(BUILD_NATIVE "Build natively" OFF)

if(NOT BUILD_NATIVE)
	# Pull in SDK (must be before project)
	include(pico_sdk_import.cmake)
endif()

project(pico_nGL C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

if(NOT BUILD_NATIVE)
	pico_sdk_init()
endif()

add_executable(pico_nGL)

if(NOT BUILD_NATIVE)
	# From vga-pio
	pico_generate_pio_header(pico_nGL ${CMAKE_CURRENT_SOURCE_DIR}/vga-pio/hsync.pio)
	pico_generate_pio_header(pico_nGL ${CMAKE_CURRENT_SOURCE_DIR}/vga-pio/vsync.pio)
	pico_generate_pio_header(pico_nGL ${CMAKE_CURRENT_SOURCE_DIR}/vga-pio/rgb.pio)
endif()

target_compile_options(pico_nGL PRIVATE -Wall -Wextra -Ofast)

target_include_directories(pico_nGL PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/nGL)

if(BUILD_NATIVE)
	find_package(SDL3 REQUIRED)
	set(PLATFORM_SOURCES)
	set(PLATFORM_LIBS SDL3::SDL3)
else()
	set(PLATFORM_SOURCES vga-pio.c)
	set(PLATFORM_LIBS pico_stdlib hardware_pio hardware_dma)
endif()

target_sources(pico_nGL PRIVATE main.cpp font.cpp nGL/fastmath.cpp nGL/gl.cpp nGL/gldrawarray.cpp nGL/texturetools.cpp ${PLATFORM_SOURCES})

target_link_libraries(pico_nGL PRIVATE ${PLATFORM_LIBS})

if(NOT BUILD_NATIVE)
	# Allow stdio to USB
	pico_enable_stdio_usb(pico_nGL 1)

	# must match with executable name
	pico_add_extra_outputs(pico_nGL)
endif()
