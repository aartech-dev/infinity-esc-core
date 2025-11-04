# Top-level CMake for Infinity-ESC Core (modular board structure)
# All comments are in English (per project rules).
# Placeholder: CMK-v110-core

cmake_minimum_required(VERSION 3.20)

project(inf_esc_core
        VERSION 1.1.0
        LANGUAGES C CXX
)

# -----------------------------
# Language & basic options
# -----------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# -----------------------------
# Public options
# -----------------------------
# MCU family is free-form; overlays or code may decide what to do with it.
set(ESC_MCU "at32f421" CACHE STRING "MCU family id (e.g. at32f421, stm32g4, stm32f4, stm32h7)")

# Canonical board id: <family>_<token>, e.g. remora_v10, acme_v2, etc.
# The entrypoint passes canonical ids: boards/<family>/<token> → <family>_<token>.
set(ESC_BOARD "remora_v10" CACHE STRING "Canonical board id '<family>_<token>' (e.g. remora_v10)")

# Optional ESCape32 JSON log adapter
option(ESC_ENABLE_ESCAPE32_LOG "Build ESCape32 JSON logging adapter" ON)

# Expose build toggles also used by subdirs
option(INFINITY_BUILD_MCU        "Build embedded firmware for MCU targets" ON)
option(INFINITY_BUILD_HOST_TESTS "Force building host-side unit tests even when cross-compiling" OFF)
option(EMIT_DEBUG_ARTIFACTS      "Keep ELF/MAP/LST next to firmware.bin" OFF)

# Host-only master switch to exclude firmware subdirs in this configure
option(INFINITY_EXCLUDE_FIRMWARE "Exclude MCU firmware targets (host-only builds)" OFF)

# -----------------------------
# Test execution quality-of-life
# -----------------------------
# Run ctest automatically during build on host (prints results). Disable if undesirable.
option(INF_ESC_RUN_TESTS_DURING_BUILD "Run unit tests automatically during build on host" ON)

# -----------------------------
# Extract board family/token
# -----------------------------
# Expect ESC_BOARD as "<family>_<token>".
if(ESC_BOARD MATCHES "^([A-Za-z0-9]+)_([A-Za-z0-9]+)$")
  string(REGEX REPLACE "^([A-Za-z0-9]+)_([A-Za-z0-9]+)$" "\\1" ESC_BOARD_FAMILY "${ESC_BOARD}")
  string(REGEX REPLACE "^([A-Za-z0-9]+)_([A-Za-z0-9]+)$" "\\2" ESC_BOARD_TOKEN  "${ESC_BOARD}")
else()
  message(FATAL_ERROR "ESC_BOARD='${ESC_BOARD}' must be canonical '<family>_<token>' (e.g. remora_v10)")
endif()

message(STATUS "[Infinity-ESC] Board: family='${ESC_BOARD_FAMILY}' token='${ESC_BOARD_TOKEN}' id='${ESC_BOARD}'")
message(STATUS "[Infinity-ESC] MCU   : ${ESC_MCU}")
message(STATUS "[Infinity-ESC] ESC_ENABLE_ESCAPE32_LOG=${ESC_ENABLE_ESCAPE32_LOG}")
message(STATUS "[Infinity-ESC] INFINITY_BUILD_MCU=${INFINITY_BUILD_MCU}")
message(STATUS "[Infinity-ESC] INFINITY_BUILD_HOST_TESTS=${INFINITY_BUILD_HOST_TESTS}")
message(STATUS "[Infinity-ESC] EMIT_DEBUG_ARTIFACTS=${EMIT_DEBUG_ARTIFACTS}")
message(STATUS "[Infinity-ESC] INF_ESC_RUN_TESTS_DURING_BUILD=${INF_ESC_RUN_TESTS_DURING_BUILD}")

# -----------------------------
# Sources (modular, no hardcoding)
# -----------------------------
# Collect all .c/.cpp under src/ (examples are in a separate tree).
file(GLOB_RECURSE INF_ESC_CORE_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

# === HAL selection: pick exactly one HAL per MCU to avoid multiple definitions ===
# Remove STM32 HAL when building for AT32F421:
if(ESC_MCU STREQUAL "at32f421")
  list(FILTER INF_ESC_CORE_SOURCES EXCLUDE REGEX ".*/src/hw/hal_stm32\\.cpp$")
else()
  # Otherwise remove the AT32 HAL
  list(FILTER INF_ESC_CORE_SOURCES EXCLUDE REGEX ".*/src/hw/hal_at32f421\\.cpp$")
endif()

# === Exclude GNU inline-asm atomic shim on host (MSVC or non-cross builds) ===
if(MSVC OR NOT CMAKE_CROSSCOMPILING)
  list(FILTER INF_ESC_CORE_SOURCES EXCLUDE REGEX ".*/src/compat/atomic_shim\\.c$")
endif()

add_library(inf_esc_core ${INF_ESC_CORE_SOURCES})

# Silence builtin type-mismatch warnings for our bare-metal shim only.
get_target_property(_shim_srcs inf_esc_core SOURCES)
foreach(_s ${_shim_srcs})
  if(_s MATCHES ".*/src/compat/atomic_shim\\.c$")
    # Apply GCC/Clang-only flag; avoid MSVC interpreting it as /W...
    set_source_files_properties(${_s} PROPERTIES
            COMPILE_OPTIONS
            "$<$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>,$<C_COMPILER_ID:AppleClang>>:-Wno-builtin-declaration-mismatch>"
    )
  endif()
endforeach()

target_include_directories(inf_esc_core
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/boards>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# Header indexing helpers (no build effect)
set(_IDE_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/boards/board_common.hpp
)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/${ESC_BOARD_FAMILY}/${ESC_BOARD_TOKEN}/board_${ESC_BOARD}.hpp")
  list(APPEND _IDE_HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/boards/${ESC_BOARD_FAMILY}/${ESC_BOARD_TOKEN}/board_${ESC_BOARD}.hpp")
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/${ESC_BOARD_FAMILY}/common/board_current_sense_defaults.hpp")
  list(APPEND _IDE_HEADERS "${CMAKE_CURRENT_SOURCE_DIR}/boards/${ESC_BOARD_FAMILY}/common/board_current_sense_defaults.hpp")
endif()

if(_IDE_HEADERS)
  target_sources(inf_esc_core PRIVATE ${_IDE_HEADERS})
  set_source_files_properties(${_IDE_HEADERS} PROPERTIES HEADER_FILE_ONLY TRUE)
endif()

# -----------------------------
# Optional log adapter
# -----------------------------
if(ESC_ENABLE_ESCAPE32_LOG)
  set(_LOG_ADAPTER_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/telemetry/log_adapter.cpp")
  if(EXISTS "${_LOG_ADAPTER_SRC}")
    target_sources(inf_esc_core PRIVATE "${_LOG_ADAPTER_SRC}")
    target_compile_definitions(inf_esc_core PUBLIC ESC_HAVE_ESCAPE32_LOG=1)
    message(STATUS "[Infinity-ESC] log_adapter.cpp added")
  else()
    message(WARNING "ESC_ENABLE_ESCAPE32_LOG=ON but ${_LOG_ADAPTER_SRC} not found; disabling")
    target_compile_definitions(inf_esc_core PUBLIC ESC_HAVE_ESCAPE32_LOG=0)
  endif()
else()
  target_compile_definitions(inf_esc_core PUBLIC ESC_HAVE_ESCAPE32_LOG=0)
endif()

# -----------------------------
# Board macro for code paths
# -----------------------------
string(TOUPPER "${ESC_BOARD_FAMILY}" _FAM_UP)
string(TOUPPER "${ESC_BOARD_TOKEN}"  _TOK_UP)
target_compile_definitions(inf_esc_core PUBLIC
        "ESC_BOARD_${_FAM_UP}_${_TOK_UP}"
        "inf_esc_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}"
        "inf_esc_VERSION_MINOR=${PROJECT_VERSION_MINOR}"
        "inf_esc_VERSION_PATCH=${PROJECT_VERSION_PATCH}"
)

# -----------------------------
# Link basics
# -----------------------------
target_link_libraries(inf_esc_core PUBLIC m)

# Atomics: prefer built-in shim for arm-none-eabi cross builds.
set(_ARM_EABI FALSE)
if(CMAKE_C_COMPILER MATCHES "arm-none-eabi" OR CMAKE_CXX_COMPILER MATCHES "arm-none-eabi")
  set(_ARM_EABI TRUE)
endif()

option(INF_ESC_FORCE_ATOMIC_SHIM "Force using built-in atomic shim instead of libatomic" ${_ARM_EABI})

if(CMAKE_CROSSCOMPILING AND (INF_ESC_FORCE_ATOMIC_SHIM OR _ARM_EABI))
  # Bare-metal: add minimal shim; do not link libatomic.
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/compat/atomic_shim.c")
    target_sources(inf_esc_core PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/compat/atomic_shim.c")
  endif()
  target_compile_definitions(inf_esc_core PUBLIC INF_ESC_ATOMIC_SHIM=1)
  message(STATUS "[Infinity-ESC] Atomic: using built-in shim")
else()
  include(CheckLibraryExists)
  check_library_exists(atomic __atomic_store "" HAVE_LIBATOMIC)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND HAVE_LIBATOMIC)
    target_link_libraries(inf_esc_core PUBLIC atomic)
    message(STATUS "[Infinity-ESC] Atomic: linking libatomic")
  else()
    message(STATUS "[Infinity-ESC] Atomic: not linking libatomic (not needed or unavailable)")
  endif()
endif()

# -----------------------------
# Overlay include (modular)
# -----------------------------
set(_OVERLAY_PATH "${CMAKE_CURRENT_SOURCE_DIR}/boards/${ESC_BOARD_FAMILY}/${ESC_BOARD_TOKEN}/overlay.cmake")
if(EXISTS "${_OVERLAY_PATH}")
  include("${_OVERLAY_PATH}")
  message(STATUS "[Infinity-ESC] Overlay included: boards/${ESC_BOARD_FAMILY}/${ESC_BOARD_TOKEN}/overlay.cmake")
else()
  message(STATUS "[Infinity-ESC] No overlay for boards/${ESC_BOARD_FAMILY}/${ESC_BOARD_TOKEN}")
endif()

# -----------------------------
# Tests (host-only)
# -----------------------------
include(CTest)
if(CMAKE_CROSSCOMPILING)
  set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
endif()

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  file(GLOB TEST_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
  list(LENGTH TEST_SOURCES _NUM_TESTS)
  message(STATUS "[Infinity-ESC] Host tests discovered: ${_NUM_TESTS}")

  # Build a tiny target to collect all test executables.
  add_custom_target(inf_core_tests ALL DEPENDS)

  set(_TEST_TARGETS)

  foreach(TS ${TEST_SOURCES})
    get_filename_component(TNAME "${TS}" NAME_WE)
    add_executable(${TNAME} ${TS})
    target_link_libraries(${TNAME} PRIVATE inf_esc_core m)

    add_test(NAME ${TNAME} COMMAND $<TARGET_FILE:${TNAME}>)
    add_dependencies(inf_core_tests ${TNAME})
    list(APPEND _TEST_TARGETS ${TNAME})
  endforeach()

  # Auto-run tests during build (host only), print results.
  if(INF_ESC_RUN_TESTS_DURING_BUILD)
    add_custom_target(check ALL
            COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure -C $<CONFIG> --timeout 120
            DEPENDS ${_TEST_TARGETS}
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Running unit tests with ctest (output on failure)"
    )
    message(STATUS "[Infinity-ESC] Host tests will run automatically during build (check target).")
  else()
    message(STATUS "[Infinity-ESC] Host tests configured; auto-run disabled. Invoke: ctest --output-on-failure")
  endif()
else()
  message(STATUS "[Infinity-ESC] Skipping unit tests (BUILD_TESTING=OFF or cross-compiling).")
endif()

# -----------------------------
# Examples / firmware
# -----------------------------
# Guard firmware subtree so Windows host builds never require ARM tools.
if(NOT INFINITY_EXCLUDE_FIRMWARE)
  add_subdirectory(examples/stm32_firmware)
else()
  message(STATUS "[Infinity-ESC] Host-only: skipping examples/stm32_firmware")
endif()
