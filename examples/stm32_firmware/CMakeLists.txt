# LATEST: 2025-10-31 ensure board macros match new schema (V10/V12/V20 -> remora_v10/...)
cmake_minimum_required(VERSION 3.20)

project(infinity_esc_core
        VERSION 1.1.0
        LANGUAGES C CXX
)

# ------------------------------------------------------------
# Toolchain / language
# ------------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Make reproducible builds friendlier to diffs
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Honor user's generator if provided (Ninja recommended)
if(NOT CMAKE_GENERATOR)
  set(CMAKE_GENERATOR "Ninja" CACHE STRING "Default generator" FORCE)
endif()

# ------------------------------------------------------------
# Options and build toggles
# ------------------------------------------------------------
option(INFINITY_BUILD_MCU "Build embedded firmware for MCU targets" OFF)
option(INFINITY_BUILD_HOST_TESTS "Force building host-side unit tests even when cross-compiling" OFF)

message(STATUS "[Infinity-ESC] INFINITY_BUILD_MCU=${INFINITY_BUILD_MCU}")
message(STATUS "[Infinity-ESC] INFINITY_BUILD_HOST_TESTS=${INFINITY_BUILD_HOST_TESTS}")

# ------------------------------------------------------------
# Board selection and aliases
# ------------------------------------------------------------
# External drives usually set this via -DCORE_BUILD_PROFILE=<standard|performance|...>
set(CORE_BUILD_PROFILE "standard" CACHE STRING "Core build profile")

# Accept either canonical board id or a short alias; entrypoint now maps v10 -> remora_v10, but support aliases too.
set(ESC_BOARD "remora_v10" CACHE STRING "Board model (remora_v10|remora_v12|remora_v20)")

# Normalize common short aliases to canonical ids
string(TOLOWER "${ESC_BOARD}" _ESC_LOWER)
if(_ESC_LOWER STREQUAL "v10")
  set(ESC_BOARD "remora_v10")
elseif(_ESC_LOWER STREQUAL "v12")
  set(ESC_BOARD "remora_v12")
elseif(_ESC_LOWER STREQUAL "v20")
  set(ESC_BOARD "remora_v20")
endif()

# MCU family (auto or forced externally); for Remora boards this is AT32F421
set(ESC_MCU "at32f421" CACHE STRING "MCU family id (at32f421, stm32f4xx, ...)")
message(STATUS "[Infinity-ESC] Config: ESC_MCU='${ESC_MCU}', ESC_BOARD='${ESC_BOARD}'")

# ------------------------------------------------------------
# Compiler flags (reproducibility + embedded cross)
# ------------------------------------------------------------
# Honor Source Date Epoch flags if provided by builder
set(REPRO_FLAGS "$ENV{REPRO_FLAGS}")

add_compile_options(
        ${REPRO_FLAGS}
)

add_link_options(
        ${REPRO_FLAGS}
)

# ------------------------------------------------------------
# Include directories
# ------------------------------------------------------------
include_directories(
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/boards
)

# ------------------------------------------------------------
# Sources
# ------------------------------------------------------------
file(GLOB_RECURSE CORE_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/src/**/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_library(infinity_esc_core STATIC ${CORE_SOURCES})
target_compile_definitions(infinity_esc_core PRIVATE
        INFINITY_ESC_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
        INFINITY_ESC_VERSION_MINOR=${PROJECT_VERSION_MINOR}
        INFINITY_ESC_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

# Escape32 log adapter toggling (kept as in your zip)
option(ESC_ENABLE_ESCAPE32_LOG "Enable Escape32 log adapter" ON)
if(ESC_ENABLE_ESCAPE32_LOG)
  message(STATUS "[Infinity-ESC] ESC_ENABLE_ESCAPE32_LOG=ON")
  target_compile_definitions(infinity_esc_core PRIVATE ESC_HAVE_ESCAPE32_LOG=1)
else()
  message(STATUS "[Infinity-ESC] ESC_ENABLE_ESCAPE32_LOG=OFF")
endif()

# ------------------------------------------------------------
# Tests (host-only by default, skipped when cross-compiling)
# ------------------------------------------------------------
# newlib-based cross target cannot link host-side tests due to missing syscalls (_write/_sbrk/_exit etc.)
# Allow forcing with INFINITY_BUILD_HOST_TESTS=ON if toolchain supports them.
if(NOT CMAKE_CROSSCOMPILING OR INFINITY_BUILD_HOST_TESTS)
  enable_testing()

  file(GLOB TEST_SOURCES "tests/*.cpp")
  foreach(TS ${TEST_SOURCES})
    get_filename_component(TNAME "${TS}" NAME_WE)
    add_executable(${TNAME} ${TS})
    target_link_libraries(${TNAME} PRIVATE infinity_esc_core m)
    add_test(NAME ${TNAME} COMMAND ${TNAME})
  endforeach()
else()
  message(STATUS "[Infinity-ESC] Skipping unit tests under cross-compilation (newlib syscalls not available).")
endif()

# ==========================================================
# Example firmware (only when building MCU targets)
# ==========================================================
if(INFINITY_BUILD_MCU)
  add_subdirectory(examples/stm32_firmware)
else()
  message(STATUS "[Infinity-ESC] Embedded firmware is OFF (enable with -DINFINITY_BUILD_MCU=ON).")
endif()

# ------------------------------------------------------------
# Friendly summary
# ------------------------------------------------------------
set(_remora_alias "unknown")
if(ESC_BOARD MATCHES "remora_([a-z0-9]+)")
  set(_remora_alias "${CMAKE_MATCH_1}")
endif()

message(STATUS "------------------------------------------------------------")
message(STATUS "Infinity ESC Example Build Summary")
message(STATUS "  MCU (core)              : ${ESC_MCU}")
message(STATUS "  Board alias (core)      : ${_remora_alias}")
message(STATUS "  Remora variant (alias)  : ${_remora_alias}")
if(INFINITY_BUILD_MCU)
  message(STATUS "  Embedded firmware       : ON")
else()
  message(STATUS "  Embedded firmware       : OFF (enable with -DINFINITY_BUILD_MCU=ON)")
endif()
message(STATUS "  Host example output     : ${CMAKE_BINARY_DIR}/examples/example_${ESC_BOARD}")
message(STATUS "------------------------------------------------------------")
