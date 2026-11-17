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

option(HP5400_WITH_LCMS2 "Build with Little CMS ICC support" ON)
set(LCMS2_ROOT "${CMAKE_SOURCE_DIR}/third_party/lcms2")
set(LCMS2_INCLUDE "${LCMS2_ROOT}/include")
set(LCMS2_LIB "${LCMS2_ROOT}/lib/liblcms2.a")

if(HP5400_WITH_LCMS2 AND EXISTS "${LCMS2_LIB}")
  message(STATUS "lcms2: ${LCMS2_LIB}")
elseif(HP5400_WITH_LCMS2)
  message(WARNING
    "lcms2 static library not found: ${LCMS2_LIB}\n"
    "ICC support disabled; run tools/build_lcms2.ps1 to enable it.")
  set(HP5400_WITH_LCMS2 OFF)
endif()

add_executable(hp5400scan
  src/main.c
  src/log.c
  src/cancel.c
  src/image.c
  src/color.c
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

if(HP5400_WITH_LCMS2)
  target_include_directories(hp5400scan PRIVATE "${LCMS2_INCLUDE}")
  target_compile_definitions(hp5400scan PRIVATE HP5400_HAVE_LCMS2=1)
  target_link_libraries(hp5400scan PRIVATE "${LCMS2_LIB}")
endif()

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

if(HP5400_WITH_LCMS2)
  add_executable(hp5400profile
    src/profile/profile_main.c
    src/profile/profile_csv.c
    src/profile/profile_image.c
    src/profile/profile_fit.c
  )
  target_include_directories(hp5400profile PRIVATE
    src/profile
    third_party/stb
    "${LCMS2_INCLUDE}"
  )
  target_compile_definitions(hp5400profile PRIVATE
    HP5400SCAN_VERSION="${PROJECT_VERSION}"
  )
  target_compile_options(hp5400profile PRIVATE
    -Wall
    -Wextra
  )
  target_link_libraries(hp5400profile PRIVATE
    "${LCMS2_LIB}"
    m
  )
endif()

add_executable(hp5400gui WIN32
  src/gui_win32.c
)

target_compile_definitions(hp5400gui PRIVATE
  HP5400SCAN_VERSION="${PROJECT_VERSION}"
)

if(HP5400_WITH_LCMS2)
  target_compile_definitions(hp5400gui PRIVATE HP5400_HAVE_LCMS2=1)
endif()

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
