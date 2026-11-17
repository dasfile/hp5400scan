# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.20)

project(hp5400scan VERSION 0.1.0 LANGUAGES C)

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
  src/cancel.c
  src/image.c
  src/image_transform.c
  src/usb_win32.c
  src/sane_usb_shim.c
  src/scan_api.c
  src/hp5400/hp5400_internal.c
  src/hp5400/hp5400_sanei.c
  src/hp5400/hp5400_debug.c
)

target_include_directories(hp5400scan PRIVATE
  src
  src/hp5400
  src/include
  third_party/stb
  "${LIBUSB_INCLUDE}"
)

target_compile_definitions(hp5400scan PRIVATE
  STANDALONE
  HP5400_NO_MAIN
  HP5400SCAN_VERSION="${PROJECT_VERSION}"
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
  ws2_32
  m
)

set_target_properties(hp5400scan PROPERTIES
  OUTPUT_NAME "hp5400scan"
)

add_executable(hp5400gui WIN32
  src/gui_win32.c
)

target_compile_definitions(hp5400gui PRIVATE
  HP5400SCAN_VERSION="${PROJECT_VERSION}"
)

target_compile_options(hp5400gui PRIVATE
  -Wall
  -Wextra
  -Wpedantic
)

target_link_libraries(hp5400gui PRIVATE
  comctl32
  comdlg32
  shell32
  user32
  gdi32
)

set_target_properties(hp5400gui PROPERTIES
  OUTPUT_NAME "hp5400gui"
)
