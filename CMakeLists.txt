# Top-level CMake for Infinity-ESC Core (modular board structure)
# All comments are in English (per project rules).
#
# [placeholder-version: CMakeLists.txt v3]

cmake_minimum_required(VERSION 3.27)

project(inf_esc_core
        VERSION 2.0.0
        LANGUAGES C CXX
)

# -----------------------------
# Language & basic options
# -----------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# -----------------------------
# Public options
# -----------------------------
option(INFINITY_BUILD_MCU        "Build embedded firmware for MCU targets" ON)
option(INFINITY_BUILD_HOST_TESTS "Force building host-side unit tests even when cross-compiling" OFF)
option(EMIT_DEBUG_ARTIFACTS      "Keep ELF/MAP/LST next to firmware.bin" OFF)

# -----------------------------
# Core build-time selection (modular firmware composition)
# -----------------------------
set(INF_ESC_PIPELINE "motor" CACHE STRING "Core pipeline selection (motor)")

# Default backend depends on build mode:
# - MCU build: prefer a real backend (default: dshot)
# - Host build: must not depend on platform ABI (default: host_stub)
if(INFINITY_BUILD_MCU)
    set(_inf_esc_default_input_backend "dshot")
else()
    set(_inf_esc_default_input_backend "host_stub")
endif()

set(INF_ESC_INPUT_BACKEND "${_inf_esc_default_input_backend}" CACHE STRING "Motor input backend (dshot|pwm|can|host_stub)")
set(INF_ESC_DSHOT_RATE "600" CACHE STRING "DShot rate for dshot backend (150|300|600)")

# Force host-safe backend when MCU build is disabled.
# This avoids accidental link failures due to missing platform symbols in host configurations.
if(NOT INFINITY_BUILD_MCU AND INF_ESC_INPUT_BACKEND STREQUAL "dshot")
    message(STATUS "INFINITY_BUILD_MCU=OFF: forcing INF_ESC_INPUT_BACKEND=host_stub to avoid platform ABI dependency.")
    set(INF_ESC_INPUT_BACKEND "host_stub" CACHE STRING "Motor input backend (dshot|pwm|can|host_stub)" FORCE)
endif()

unset(_inf_esc_default_input_backend)

# -----------------------------
# Core library target
# -----------------------------
add_library(inf_esc_core STATIC)

target_include_directories(inf_esc_core
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# -----------------------------
# Common embedded-friendly compile options
# NOTE: These do not affect binary size unless your link step uses --gc-sections, LTO, etc.
# -----------------------------
target_compile_options(inf_esc_core
        PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
        $<$<COMPILE_LANGUAGE:C>:-ffunction-sections>
        $<$<COMPILE_LANGUAGE:C>:-fdata-sections>
        $<$<COMPILE_LANGUAGE:CXX>:-ffunction-sections>
        $<$<COMPILE_LANGUAGE:CXX>:-fdata-sections>
)

# Prefer fast-fail behavior for missing symbols during development.
# For embedded, undefined references must fail anyway; we keep behavior explicit.
set_target_properties(inf_esc_core PROPERTIES
        LINKER_LANGUAGE CXX
)

# -----------------------------
# Pipeline selection
# -----------------------------
if(INF_ESC_PIPELINE STREQUAL "motor")
    # Motor pipeline is composed from OBJECT libraries to keep selection tight.
    add_subdirectory(src/loop/inner/pipeline/motor)

    # Propagate motor pipeline include paths (IDE + compilation database friendliness).
    target_link_libraries(inf_esc_core PRIVATE inf_esc_core_motor_pipeline)

    # The motor pipeline input selection is expected to provide an OBJECT target:
    #   inf_esc_core_motor_input_obj
    #
    # That object target must include exactly one backend TU providing the unified symbols
    # used by motor/api/api_input.hpp.
    target_sources(inf_esc_core PRIVATE
            $<TARGET_OBJECTS:inf_esc_core_motor_input_obj>
    )
else()
    message(FATAL_ERROR "Unsupported INF_ESC_PIPELINE for Core: ${INF_ESC_PIPELINE}")
endif()

# -----------------------------
# Diagnostics
# -----------------------------
message(STATUS "INF_ESC_PIPELINE      = ${INF_ESC_PIPELINE}")
message(STATUS "INF_ESC_INPUT_BACKEND = ${INF_ESC_INPUT_BACKEND}")
message(STATUS "INF_ESC_DSHOT_RATE    = ${INF_ESC_DSHOT_RATE}")
message(STATUS "INFINITY_BUILD_MCU    = ${INFINITY_BUILD_MCU}")
message(STATUS "EMIT_DEBUG_ARTIFACTS  = ${EMIT_DEBUG_ARTIFACTS}")

# -----------------------------
# Optional: Host tests
# -----------------------------
if(INFINITY_BUILD_HOST_TESTS)
    # Keep this hook for later; tests should be in a dedicated subtree.
    # add_subdirectory(tests)
endif()
