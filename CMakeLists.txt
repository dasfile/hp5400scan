# SPDX-License-Identifier: GPL-2.0-only
cmake_minimum_required(VERSION 3.20)

project(hp5400scan LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(LIBUSB_ROOT "${CMAKE_SOURCE_DIR}/third_party/libusb")
set(LIBUSB_INCLUDE "${LIBUSB_ROOT}/include/libusb-1.0")
set(LIBUSB_LIB "${LIBUSB_ROOT}/lib/libusb-1.0.a")

if(NOT EXISTS "${LIBUSB_LIB}")
  message(FATAL_ERROR
    "libusb static library not found: ${LIBUSB_LIB}\n"
    "Run tools/build_libusb.ps1 first.")
endif()

add_executable(hp5400scan
  src/main.c
  src/log.c
  src/usb_win32.c
)

target_include_directories(hp5400scan PRIVATE
  src
  "${LIBUSB_INCLUDE}"
)

target_compile_options(hp5400scan PRIVATE
  -Wall
  -Wextra
  -Wpedantic
)

target_link_libraries(hp5400scan PRIVATE
  "${LIBUSB_LIB}"
  setupapi
  cfgmgr32
)

set_target_properties(hp5400scan PROPERTIES
  OUTPUT_NAME "hp5400scan"
)
