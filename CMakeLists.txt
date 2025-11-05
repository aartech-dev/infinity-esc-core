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
set(ESC_BOARD "" CACHE STRING "Canonical board id '<family>_<token>' (e.g. remora_v10)")
option(ESC_ENABLE_ESCAPE32_LOG "Build ESCape32 JSON logging adapter" ON)
option(INFINITY_BUILD_MCU        "Build embedded firmware for MCU targets" ON)
option(INFINITY_BUILD_HOST_TESTS "Force building host-side unit tests even when cross-compiling" OFF)
option(EMIT_DEBUG_ARTIFACTS      "Keep ELF/MAP/LST next to firmware.bin" OFF)
option(INFINITY_EXCLUDE_FIRMWARE "Exclude MCU firmware targets (host-only builds)" OFF)
option(INF_ESC_RUN_TESTS_DURING_BUILD "Run unit tests automatically during build on host" ON)

set(CORE_BUILD_PROFILE "standard" CACHE STRING "Build profile: standard|performance|extreme")
set_property(CACHE CORE_BUILD_PROFILE PROPERTY STRINGS standard performance extreme)
message(STATUS "[Infinity-ESC] CORE_BUILD_PROFILE=${CORE_BUILD_PROFILE}")

# -----------------------------
# Sources
# -----------------------------
file(GLOB_RECURSE INF_ESC_CORE_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

# Exclude GNU inline-asm atomic shim on host (MSVC or non-cross builds)
if(MSVC OR NOT CMAKE_CROSSCOMPILING)
  list(FILTER INF_ESC_CORE_SOURCES EXCLUDE REGEX ".*/src/compat/atomic_shim\\.c$")
endif()

# -----------------------------
# Deterministic HAL selection (phase 1)
# -----------------------------
# Remove all HALs from the globbed list up front to avoid accidental doubles.
list(FILTER INF_ESC_CORE_SOURCES EXCLUDE REGEX ".*/src/hw/hal_compat_shim\\.cpp$")
list(FILTER INF_ESC_CORE_SOURCES EXCLUDE REGEX ".*/src/hw/hal_stm32\\.cpp$")
list(FILTER INF_ESC_CORE_SOURCES EXCLUDE REGEX ".*/src/hw/hal_at32f421\\.cpp$")
list(FILTER INF_ESC_CORE_SOURCES EXCLUDE REGEX ".*/src/hw/hal_host_adc_stub\\.cpp$")
list(FILTER INF_ESC_CORE_SOURCES EXCLUDE REGEX ".*/src/hw/hal_host_time_stub\\.cpp$")

# Host detection heuristic
set(_INF_HOST_BUILD OFF)
if(NOT CMAKE_CROSSCOMPILING OR INFINITY_EXCLUDE_FIRMWARE)
  set(_INF_HOST_BUILD ON)
endif()

# For host/CI builds we add the shims explicitly and ONLY here.
# For MCU builds we add vendor HAL later (after overlay resolves ESC_MCU).
if(_INF_HOST_BUILD)
  set(_HAL_SHIM         "${CMAKE_CURRENT_SOURCE_DIR}/src/hw/hal_compat_shim.cpp")
  set(_HAL_HOST_ADC     "${CMAKE_CURRENT_SOURCE_DIR}/src/hw/hal_host_adc_stub.cpp")
  set(_HAL_HOST_TIME    "${CMAKE_CURRENT_SOURCE_DIR}/src/hw/hal_host_time_stub.cpp")

  foreach(_f IN LISTS _HAL_SHIM _HAL_HOST_ADC _HAL_HOST_TIME)
    if(NOT EXISTS "${_f}")
      message(FATAL_ERROR "Host build requires ${_f} but it was not found.")
    endif()
  endforeach()

  message(STATUS "[Infinity-ESC] HAL (host): ${_HAL_SHIM}, ${_HAL_HOST_ADC}, ${_HAL_HOST_TIME}")
  list(APPEND INF_ESC_CORE_SOURCES "${_HAL_SHIM}" "${_HAL_HOST_ADC}" "${_HAL_HOST_TIME}")
  add_definitions(-DINF_ESC_HOST_BUILD=1)
endif()

# -----------------------------
# Core library
# -----------------------------
add_library(inf_esc_core ${INF_ESC_CORE_SOURCES})

target_include_directories(inf_esc_core
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/boards>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# Silence builtin type-mismatch warnings for our bare-metal shim
get_target_property(_shim_srcs inf_esc_core SOURCES)
foreach(_s ${_shim_srcs})
  if(_s MATCHES ".*/src/compat/atomic_shim\\.c$")
    set_source_files_properties(${_s} PROPERTIES
            COMPILE_OPTIONS
            "$<$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>,$<C_COMPILER_ID:AppleClang>>:-Wno-builtin-declaration-mismatch>"
    )
  endif()
endforeach()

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

# ---- Profile flags ----
if(CORE_BUILD_PROFILE STREQUAL "performance")
  target_compile_definitions(inf_esc_core PUBLIC INF_ESC_PROFILE_PERF=1)
elseif(CORE_BUILD_PROFILE STREQUAL "extreme")
  target_compile_definitions(inf_esc_core PUBLIC INF_ESC_PROFILE_PERF=1 INF_ESC_FAST_MATH=1)
endif()

# -----------------------------
# Board / overlay (MCU only)
# -----------------------------
if(INFINITY_BUILD_MCU AND NOT INFINITY_EXCLUDE_FIRMWARE AND NOT _INF_HOST_BUILD)

  if(ESC_BOARD STREQUAL "")
    message(FATAL_ERROR
            "ESC_BOARD is not set. Pass -DESC_BOARD=<family>_<token>, e.g. -DESC_BOARD=remora_v10.")
  endif()

  if(ESC_BOARD MATCHES "^([A-Za-z0-9]+)_([A-Za-z0-9]+)$")
    string(REGEX REPLACE "^([A-Za-z0-9]+)_([A-Za-z0-9]+)$" "\\1" ESC_BOARD_FAMILY "${ESC_BOARD}")
    string(REGEX REPLACE "^([A-Za-z0-9]+)_([A-Za-z0-9]+)$" "\\2" ESC_BOARD_TOKEN  "${ESC_BOARD}")
  else()
    message(FATAL_ERROR "ESC_BOARD='${ESC_BOARD}' must be canonical '<family>_<token>'")
  endif()

  message(STATUS "[Infinity-ESC] Board resolved: ${ESC_BOARD_FAMILY}/${ESC_BOARD_TOKEN}")

  set(_OVERLAY_PATH "${CMAKE_CURRENT_SOURCE_DIR}/boards/${ESC_BOARD_FAMILY}/${ESC_BOARD_TOKEN}/overlay.cmake")
  if(EXISTS "${_OVERLAY_PATH}")
    include("${_OVERLAY_PATH}")
    message(STATUS "[Infinity-ESC] Overlay included: ${_OVERLAY_PATH}")
  else()
    message(FATAL_ERROR "Overlay missing for board ${ESC_BOARD}")
  endif()

  if(NOT DEFINED ESC_MCU OR ESC_MCU STREQUAL "")
    message(FATAL_ERROR "Overlay did not define ESC_MCU for ${ESC_BOARD}")
  endif()

  # Deterministic HAL selection (phase 2): add exactly one vendor HAL now.
  if(ESC_MCU STREQUAL "at32f421")
    set(_HAL_VENDOR "${CMAKE_CURRENT_SOURCE_DIR}/src/hw/hal_at32f421.cpp")
  else()
    set(_HAL_VENDOR "${CMAKE_CURRENT_SOURCE_DIR}/src/hw/hal_stm32.cpp")
  endif()

  if(EXISTS "${_HAL_VENDOR}")
    message(STATUS "[Infinity-ESC] HAL (MCU): ${_HAL_VENDOR}")
    target_sources(inf_esc_core PRIVATE "${_HAL_VENDOR}")
  else()
    message(FATAL_ERROR "Vendor HAL source not found: ${_HAL_VENDOR}")
  endif()

  # Board macros & version defines (MCU only)
  string(TOUPPER "${ESC_BOARD_FAMILY}" _FAM_UP)
  string(TOUPPER "${ESC_BOARD_TOKEN}"  _TOK_UP)
  target_compile_definitions(inf_esc_core PUBLIC
          "ESC_BOARD_${_FAM_UP}_${_TOK_UP}"
          "inf_esc_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}"
          "inf_esc_VERSION_MINOR=${PROJECT_VERSION_MINOR}"
          "inf_esc_VERSION_PATCH=${PROJECT_VERSION_PATCH}"
  )
else()
  # Host builds: still export version defines
  target_compile_definitions(inf_esc_core PUBLIC
          "inf_esc_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}"
          "inf_esc_VERSION_MINOR=${PROJECT_VERSION_MINOR}"
          "inf_esc_VERSION_PATCH=${PROJECT_VERSION_PATCH}"
  )
  message(STATUS "[Infinity-ESC] Host build: skipping overlay logic.")
endif()

# -----------------------------
# Link & atomic handling
# -----------------------------
if(NOT MSVC)
  target_link_libraries(inf_esc_core PUBLIC m)
endif()

set(_ARM_EABI FALSE)
if(CMAKE_C_COMPILER MATCHES "arm-none-eabi" OR CMAKE_CXX_COMPILER MATCHES "arm-none-eabi")
  set(_ARM_EABI TRUE)
endif()

option(INF_ESC_FORCE_ATOMIC_SHIM "Force using built-in atomic shim instead of libatomic" ${_ARM_EABI})

if(CMAKE_CROSSCOMPILING AND (INF_ESC_FORCE_ATOMIC_SHIM OR _ARM_EABI))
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
# Repro flags
# -----------------------------
function(inf_apply_repro_flags tgt)
  set(REPRO_FLAGS "$ENV{REPRO_FLAGS}")
  if(REPRO_FLAGS)
    separate_arguments(REPRO_FLAGS_LIST NATIVE_COMMAND "${REPRO_FLAGS}")
    message(STATUS "[Infinity-ESC] REPRO_FLAGS → ${tgt}: ${REPRO_FLAGS}")
    target_compile_options(${tgt} PUBLIC ${REPRO_FLAGS_LIST})
    target_link_options(${tgt} PUBLIC ${REPRO_FLAGS_LIST})
  endif()
endfunction()
inf_apply_repro_flags(inf_esc_core)

# -----------------------------
# Tests
# -----------------------------
include(CTest)
if(CMAKE_CROSSCOMPILING)
  set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
endif()

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  file(GLOB TEST_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
  add_custom_target(inf_core_tests ALL DEPENDS)
  set(_TEST_TARGETS)
  foreach(TS ${TEST_SOURCES})
    get_filename_component(TNAME "${TS}" NAME_WE)
    add_executable(${TNAME} ${TS})
    target_link_libraries(${TNAME} PRIVATE inf_esc_core)
    if(NOT MSVC)
      target_link_libraries(${TNAME} PRIVATE m)
    endif()
    add_test(NAME ${TNAME} COMMAND $<TARGET_FILE:${TNAME}>)
    add_dependencies(inf_core_tests ${TNAME})
    list(APPEND _TEST_TARGETS ${TNAME})
  endforeach()
  if(INF_ESC_RUN_TESTS_DURING_BUILD)
    add_custom_target(check ALL
            COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure -C $<CONFIG> --timeout 120
            DEPENDS ${_TEST_TARGETS}
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Running unit tests with ctest (output on failure)"
    )
  endif()
else()
  message(STATUS "[Infinity-ESC] Skipping unit tests (BUILD_TESTING=OFF or cross-compiling).")
endif()

# -----------------------------
# Firmware examples
# -----------------------------
if(NOT INFINITY_EXCLUDE_FIRMWARE)
  add_subdirectory(examples/stm32_firmware)
else()
  message(STATUS "[Infinity-ESC] Host-only: skipping firmware build.")
endif()
