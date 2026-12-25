cmake_minimum_required(VERSION 3.31)

# Windows release builds link everything statically (one .exe, no DLLs):
# vcpkg's x64-windows-static triplet (arm64-windows-static for ARM64: a Visual
# Studio generator's ARM64 platform, or Ninja in an ARM64 developer prompt) and
# the static MSVC runtime. Set before project(), which runs the vcpkg toolchain.
if(WIN32 AND NOT DEFINED VCPKG_TARGET_TRIPLET)
  string(TOLOWER "${CMAKE_GENERATOR_PLATFORM}$ENV{VSCMD_ARG_TGT_ARCH}" lcdn_arch)
  if(lcdn_arch MATCHES "^arm64")
    set(VCPKG_TARGET_TRIPLET "arm64-windows-static" CACHE STRING "")
  else()
    set(VCPKG_TARGET_TRIPLET "x64-windows-static" CACHE STRING "")
  endif()
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The only place to change the version. A release tag must be v<VERSION>
# (.github/workflows/release.yml checks it).
project(LcdNotifications VERSION 0.4.0 LANGUAGES CXX)

# Google C++ style targets C++20 (see CONTRIBUTING.md).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# No C++20 modules (CONTRIBUTING.md). Scanning also adds GCC-only flags to
# compile_commands.json that clang-tidy rejects.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

find_package(nlohmann_json 3.12.0 CONFIG REQUIRED)
find_package(ixwebsocket CONFIG REQUIRED)
find_package(Threads REQUIRED)

include(CTest)

option(LCDN_COVERAGE "Instrument the code and its tests for coverage (GCC/Clang)" OFF)
# CI makes warnings errors; local builds only warn, so a newer compiler with
# new warnings doesn't stop a build.
option(LCDN_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
if(MSVC)
  add_compile_options(/W4 /utf-8)
  if(LCDN_WARNINGS_AS_ERRORS)
    add_compile_options(/WX)
  endif()
  # std::getenv is standard C++; MSVC's "may be unsafe" warning (C4996)
  # suggests a non-portable replacement.
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
  if(LCDN_WARNINGS_AS_ERRORS)
    add_compile_options(-Werror)
  endif()
endif()

function(lcdn_enable_coverage target)
  if(LCDN_COVERAGE)
    target_compile_options(${target} PRIVATE --coverage)
    target_link_options(${target} PRIVATE --coverage)
  endif()
endfunction()

# Portable code shared by the app and its tests: the CFA635 protocol, and
# soon the OBS client. No Windows headers here, so it builds, and is tested
# and measured for coverage, on Linux too.
add_library(lcdn_core STATIC
  src/cfa635/ascii.cc
  src/cfa635/charset.cc
  src/cfa635/cjk-font.cc
  src/cfa635/crc.cc
  src/cfa635/frame.cc
  src/cfa635/graphics.cc
  src/cfa635/identify.cc
  src/cfa635/packet.cc
  src/cfa635/screen.cc
  src/cfa635/session.cc
  src/chinese-forms.cc
  src/display-worker.cc
  src/graphics-test.cc
  src/media/now-playing.cc
  src/media-panel.cc
  src/obs/base64.cc
  src/obs/client.cc
  src/obs/protocol.cc
  src/obs/sha256.cc
  src/obs-panel.cc
  src/options.cc
  src/pager.cc
)
target_include_directories(lcdn_core PUBLIC src)
target_link_libraries(lcdn_core PUBLIC
  nlohmann_json::nlohmann_json
  ixwebsocket::ixwebsocket
  Threads::Threads
)
lcdn_enable_coverage(lcdn_core)

if(WIN32)
  add_executable(lcd-notifications WIN32
    src/windows/main.cc
    src/windows/autostart.cc
    src/windows/chinese-forms-setting.cc
    src/windows/display-finder.cc
    src/windows/media-watcher.cc
    src/windows/obs-settings.cc
    src/windows/serial-port.cc
    src/windows/app.manifest
    src/windows/app.rc
  )
  # comctl32: LoadIconMetric, for icons at the right size for the DPI.
  # windowsapp: the Windows Runtime (C++/WinRT, for Windows.Media.Control).
  target_link_libraries(lcd-notifications PRIVATE lcdn_core shell32 comctl32
    setupapi advapi32 windowsapp)
  # C++ only: rc.exe (app.rc) gets the target's definitions too, and the
  # quoted ones needn't reach it.
  target_compile_definitions(lcd-notifications PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:UNICODE;_UNICODE;WIN32_LEAN_AND_MEAN;NOMINMAX>
    $<$<COMPILE_LANGUAGE:CXX>:LCDN_VERSION="${PROJECT_VERSION}">
    $<$<COMPILE_LANGUAGE:CXX>:LCDN_VERSION_W=L"${PROJECT_VERSION}">
  )
  install(TARGETS lcd-notifications DESTINATION .)

  if(BUILD_TESTING)
    # Starts the tray app and lets it quit on its own after two seconds.
    add_test(NAME lcdn_app COMMAND lcd-notifications)
    set_tests_properties(lcdn_app PROPERTIES
      ENVIRONMENT "LCDN_QUIT_AFTER_MS=2000"
      TIMEOUT 30
    )
  endif()
endif()

if(BUILD_TESTING)
  foreach(test_name IN ITEMS options cfa635-crc cfa635-packet cfa635-session
      cfa635-identify cfa635-screen display-worker obs-crypto obs-protocol
      obs-client obs-panel cfa635-ascii cfa635-charset media pager
      cfa635-graphics cfa635-frame cfa635-cjk-font
      chinese-forms)
    string(REPLACE "-" "_" target_name "lcdn_${test_name}_test")
    add_executable(${target_name} test/${test_name}.cc)
    target_link_libraries(${target_name} PRIVATE lcdn_core)
    # For test/font-file.h.
    target_compile_definitions(${target_name} PRIVATE
      LCDN_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    lcdn_enable_coverage(${target_name})
    add_test(NAME lcdn_${test_name} COMMAND ${target_name})
  endforeach()
endif()
