# Top-level CMake for Infinity-ESC Core (modular board structure)
# All comments are in English (per project rules).
#
# [placeholder-version: CMakeLists.txt v28]

cmake_minimum_required(VERSION 3.27)

# Pre-flight: if the caller is NOT asking for an actual build
# (neither MCU firmware nor host tests) and there is no C / C++
# compiler on PATH, downgrade the project to LANGUAGES NONE and
# return. This lets schema / lint / docs CI pipelines configure
# without an installed toolchain. Build-asking callers (any of
# INFINITY_BUILD_MCU=ON, INFINITY_BUILD_HOST_TESTS=ON,
# INFINITY_BUILD_EXAMPLES=ON) fall through to the normal LANGUAGES
# C CXX project() call so the original "no compiler" error surfaces
# as expected, and the route-validation guards in the source tree
# still run.
if(NOT INFINITY_BUILD_MCU
   AND NOT INFINITY_BUILD_HOST_TESTS
   AND NOT INFINITY_BUILD_EXAMPLES)
    find_program(_inf_esc_core_probe_cc  NAMES gcc clang cc  arm-none-eabi-gcc)
    find_program(_inf_esc_core_probe_cxx NAMES g++ clang++ c++ arm-none-eabi-g++)
    if(NOT _inf_esc_core_probe_cc OR NOT _inf_esc_core_probe_cxx)
        project(inf_esc_core VERSION 2.1.0 LANGUAGES NONE)
        message(STATUS
                "[inf_esc_core] No build requested and no C/C++ compiler on "
                "PATH — configure only (LANGUAGES NONE). Pass "
                "-DINFINITY_BUILD_MCU=ON / -DINFINITY_BUILD_HOST_TESTS=ON "
                "to force the full build (requires a toolchain).")
        return()
    endif()
    unset(_inf_esc_core_probe_cc CACHE)
    unset(_inf_esc_core_probe_cxx CACHE)
endif()

# 2.1.0 development cycle: introduces board capability-list intake
# (INF_ESC_BOARD_CAPABILITIES) + symmetric capability gate, and removes
# board-family identifier references from Core comments/docs. ABI stays
# binary-compatible with 2.0.0 — additive only.
project(inf_esc_core
        VERSION 2.1.0
        LANGUAGES C CXX
)

# Workspace capability gate (board / Core / Engine atom-list contract).
# Additive in 2.1.0: defines the interface and reads INF_ESC_BOARD_CAPABILITIES
# from cache, but does not yet require any specific atom — individual Core
# lanes opt in by calling inf_esc_core_require_capability() at their own scope.
include(${CMAKE_CURRENT_LIST_DIR}/cmake/capability_gate.cmake)

# Firmware-ELF symbol audit. Provides inf_esc_core_audit_firmware_symbols
# (generic) and inf_esc_core_audit_firmware_with_core_abi (Core ABI
# contract baked in). Every board's firmware-example CMake calls one
# of these as a POST_BUILD step so a regression that silently drops a
# Core HAL ABI symbol, drops the motor-input init chain, or leaks a
# host-stub TU into an ARM firmware ELF fails the build at link time.
include(${CMAKE_CURRENT_LIST_DIR}/cmake/audit_firmware_symbols.cmake)

# -----------------------------
# Language & basic options
# -----------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Fail-fast guard for hook-driven extension points.
function(inf_esc_core_require_extension_selection hook_name selected_var context)
    if (NOT COMMAND ${hook_name})
        return()
    endif()

    if (NOT DEFINED ${selected_var})
        message(FATAL_ERROR
                "Core hook contract for ${context} is invalid: ${hook_name} was called but ${selected_var} was not defined.")
    endif()

    if (NOT ${selected_var})
        message(FATAL_ERROR
                "Core hook contract for ${context} did not select a backend: ${hook_name} was called but ${selected_var}=OFF.")
    endif()
endfunction()

# -----------------------------
# Public options
# -----------------------------
option(INFINITY_BUILD_MCU        "Build embedded firmware for MCU targets" ON)
option(INFINITY_BUILD_HOST_TESTS "Force building host-side unit tests even when cross-compiling" OFF)
option(EMIT_DEBUG_ARTIFACTS      "Keep ELF/MAP/LST next to firmware.bin" OFF)
option(INFINITY_BUILD_EXAMPLES   "Build firmware examples" OFF)
option(INFINITY_EXCLUDE_FIRMWARE "Exclude all MCU firmware targets" OFF)
# DEBUG diagnostics posture: force every diagnostic level to compile in across
# every module and enlarge the boot store so a dead boot/firmware can be
# chased. Off in production; the observability gate reads it to override the
# compile ceiling and the boot store reads INF_ESC_DIAG_DEBUG for its size.
option(INF_ESC_DIAG_DEBUG "Enable full diagnostic capture (debug posture)" OFF)
if (INF_ESC_DIAG_DEBUG)
    add_compile_definitions(INF_ESC_DIAG_DEBUG=1)
    message(STATUS "INF_ESC_DIAG_DEBUG=ON: full diagnostic capture across all modules.")
endif ()
set(CORE_BUILD_COMPONENTS "auto" CACHE STRING "Core build components (auto|bootloader_only|firmware_only|both)")
set_property(CACHE CORE_BUILD_COMPONENTS PROPERTY STRINGS auto bootloader_only firmware_only both)

# -----------------------------
# Core build-time selection (modular firmware composition)
# -----------------------------
set(INF_ESC_CORE_PIPELINE "motor" CACHE STRING "Core pipeline selection (motor)")
set(INF_ESC_CORE_BOARD_ENTRY "" CACHE FILEPATH "Board repo CMake entrypoint (board.cmake)")
option(INF_ESC_CORE_BOOTLOADER "Enable bootloader ABI module (Core)" OFF)
set(INF_ESC_CORE_BOOTLOADER_BACKEND "stub" CACHE STRING "Bootloader backend (stub|board)")
set(INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE "any" CACHE STRING "Required bootloader route (any|release)")
set_property(CACHE INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE PROPERTY STRINGS any release)

#

# Default backend depends on build mode:
# - MCU build: prefer the low-latency PWM HAL backend by default
# - Host build: must not depend on board/MCU ABI (default: host_stub)
if(INFINITY_BUILD_MCU)
    set(_inf_esc_default_input_backend "pwm")
    set(_inf_esc_default_adc_input_backend "platform")
    # Slot-car BLDC motors are sensorless: there are no Hall ICs on
    # the board. The observer backend (Bhaskara-polynomial PLL on BEMF
    # samples) is therefore the correct MCU default; the hall backend
    # remains selectable for any non-slot-car target that does ship
    # Hall sensors.
    set(_inf_esc_default_sensors_backend "observer")
    set(_inf_esc_default_board_backend "platform")
else()
    set(_inf_esc_default_input_backend "host_stub")
    set(_inf_esc_default_adc_input_backend "host_stub")
    set(_inf_esc_default_sensors_backend "observer_stub")
    set(_inf_esc_default_board_backend "host_stub")
endif()

# ADR 0008: two-axis input selection. PROFILE = decoder family.
# SOURCE = physical signal origin (recorded for build identity).
set(INF_ESC_CORE_INPUT_PROFILE "${_inf_esc_default_input_backend}"
    CACHE STRING "Motor input profile (dshot|pwm|analog|can|host_stub)")
set(INF_ESC_CORE_INPUT_SOURCE "host_stub"
    CACHE STRING "Motor input source (radio|track|can_bus|host_stub)")
set(INF_ESC_CORE_INPUT_DSHOT_RATE "600" CACHE STRING "DShot rate for dshot backend (150|300|600)")
set(INF_ESC_CORE_ADC_INPUT_BACKEND "${_inf_esc_default_adc_input_backend}" CACHE STRING "ADC input backend (platform|host_stub)")
set(INF_ESC_CORE_SENSORS_BACKEND "${_inf_esc_default_sensors_backend}" CACHE STRING "Motor sensors backend (hall|observer|observer_stub)")
set(INF_ESC_CORE_BOARD_BACKEND "${_inf_esc_default_board_backend}" CACHE STRING "Board backend (platform|host_stub)")
set(INF_ESC_CORE_SAFETY_BACKEND "enabled" CACHE STRING "Safety backend (enabled|noop)")

# --- Safety wiring profile (master flag for inner-loop safety + detectors) ---
#
# The inner orchestrator's safety wiring is governed by two compile-time
# flags: INF_ESC_CORE_ENABLE_SAFETY (event ring + state) and
# INF_ESC_CORE_ENABLE_SAFETY_DETECTORS (vbus / hardware-trip publishers).
# Mismatched combinations are easy to create by accident — for example
# detectors ON without the event ring would publish into thin air.
#
# INF_ESC_CORE_SAFETY_PROFILE selects a coherent combination in one place
# and is enforced here at the project root so any sub-target sees the
# resolved values. Profile values:
#   "core_baseline" (default): SAFETY=ON, DETECTORS=ON. Core operates
#       alone with the selected platform HAL and provides a baseline
#       brownout / hardware-trip cutoff path. Recommended for any build
#       that does not bring an external control extension.
#   "extension_driven": SAFETY=ON, DETECTORS=OFF. The event ring stays so
#       an external control extension can publish events into it, but
#       Core does not run its own detectors — the extension owns
#       brownout / brake policy with its own thresholds and ramp
#       behaviour.
#   "disabled": SAFETY=OFF, DETECTORS=OFF. No safety wiring at all
#       (host-only test builds, smoke compile checks).
#   "custom": leave INF_ESC_CORE_ENABLE_SAFETY and
#       INF_ESC_CORE_ENABLE_SAFETY_DETECTORS untouched so the caller can
#       tune them independently. Choose this only if you know exactly
#       what combination you want.
set(INF_ESC_CORE_SAFETY_PROFILE "core_baseline" CACHE STRING
        "Safety wiring profile (core_baseline | extension_driven | disabled | custom).")
set_property(CACHE INF_ESC_CORE_SAFETY_PROFILE PROPERTY STRINGS
        core_baseline extension_driven disabled custom)

if (INF_ESC_CORE_SAFETY_PROFILE STREQUAL "core_baseline")
    set(INF_ESC_CORE_ENABLE_SAFETY ON CACHE BOOL "Safety event ring + state" FORCE)
    set(INF_ESC_CORE_ENABLE_SAFETY_DETECTORS ON CACHE BOOL "Safety detectors in inner loop" FORCE)
elseif (INF_ESC_CORE_SAFETY_PROFILE STREQUAL "extension_driven")
    set(INF_ESC_CORE_ENABLE_SAFETY ON CACHE BOOL "Safety event ring + state" FORCE)
    set(INF_ESC_CORE_ENABLE_SAFETY_DETECTORS OFF CACHE BOOL "Safety detectors in inner loop" FORCE)
elseif (INF_ESC_CORE_SAFETY_PROFILE STREQUAL "disabled")
    set(INF_ESC_CORE_ENABLE_SAFETY OFF CACHE BOOL "Safety event ring + state" FORCE)
    set(INF_ESC_CORE_ENABLE_SAFETY_DETECTORS OFF CACHE BOOL "Safety detectors in inner loop" FORCE)
elseif (INF_ESC_CORE_SAFETY_PROFILE STREQUAL "custom")
    if (NOT DEFINED INF_ESC_CORE_ENABLE_SAFETY)
        set(INF_ESC_CORE_ENABLE_SAFETY ON CACHE BOOL "Safety event ring + state")
    endif ()
    if (NOT DEFINED INF_ESC_CORE_ENABLE_SAFETY_DETECTORS)
        set(INF_ESC_CORE_ENABLE_SAFETY_DETECTORS ON CACHE BOOL "Safety detectors in inner loop")
    endif ()
else ()
    message(FATAL_ERROR
            "Unsupported INF_ESC_CORE_SAFETY_PROFILE: '${INF_ESC_CORE_SAFETY_PROFILE}' "
            "(allowed: core_baseline, extension_driven, disabled, custom).")
endif ()

# Reject the dangerous combination DETECTORS=ON + SAFETY=OFF: detectors
# would publish events into a non-existent ring. Enforced at the root so
# every consumer sees the failure at configure time.
if (INF_ESC_CORE_ENABLE_SAFETY_DETECTORS AND NOT INF_ESC_CORE_ENABLE_SAFETY)
    message(FATAL_ERROR
            "INF_ESC_CORE_ENABLE_SAFETY_DETECTORS=ON requires INF_ESC_CORE_ENABLE_SAFETY=ON. "
            "Detectors publish events into the safety ring; turning the ring off while "
            "leaving detectors on is a build configuration bug. Use "
            "INF_ESC_CORE_SAFETY_PROFILE to set a coherent combination.")
endif ()

option(INF_ESC_CORE_OUTER_WATCHDOG "Enable outer watchdog loop module" ON)
set(INF_ESC_CORE_OUTER_WATCHDOG_MAX_EVENTS "16" CACHE STRING
        "Max safety events drained per tick when outer watchdog is enabled (0 = drain all).")
if (NOT INF_ESC_CORE_OUTER_WATCHDOG_MAX_EVENTS MATCHES "^[0-9]+$")
    message(FATAL_ERROR
            "INF_ESC_CORE_OUTER_WATCHDOG_MAX_EVENTS must be a non-negative integer.")
endif ()
set(INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY "64" CACHE STRING
        "UnifiedState capture ring capacity when INF_ESC_CORE_WATCHDOG_SINK=capture.")
if (NOT INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR
            "INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY must be a positive integer.")
endif ()
if(INFINITY_BUILD_MCU)
    set(_inf_esc_default_watchdog_sink "local")
else()
    set(_inf_esc_default_watchdog_sink "null")
endif()
set(INF_ESC_CORE_WATCHDOG_SINK "${_inf_esc_default_watchdog_sink}" CACHE STRING
        "Watchdog sink backend (local|null|capture)")
set_property(CACHE INF_ESC_CORE_WATCHDOG_SINK PROPERTY STRINGS local null capture)
option(INF_ESC_CORE_MOTOR_TRACE "Enable motor determinism trace module" OFF)
if(INFINITY_BUILD_MCU)
    set(_inf_esc_default_motor_trace_sink "local")
else()
    set(_inf_esc_default_motor_trace_sink "null")
endif()
set(INF_ESC_CORE_MOTOR_TRACE_SINK "${_inf_esc_default_motor_trace_sink}" CACHE STRING
        "Motor trace sink backend (local|null|unified_state)")
set_property(CACHE INF_ESC_CORE_MOTOR_TRACE_SINK PROPERTY STRINGS local null unified_state)
option(INF_ESC_CORE_MOTOR_SENSORS_OVERRIDE "Override Core motor sensors selection" OFF)

# Motor sensors unified API revision gate.
# rev1: sector_0_5 + flags only (legacy override compatibility)
# rev2: adds angle_q16 + angle_valid
if (NOT DEFINED INF_ESC_CORE_MOTOR_SENSORS_API_REV)
    if (DEFINED INF_ESC_CORE_MOTOR_SENSORS_OVERRIDE AND INF_ESC_CORE_MOTOR_SENSORS_OVERRIDE)
        set(_inf_esc_default_motor_sensors_api_rev "1")
    else ()
        set(_inf_esc_default_motor_sensors_api_rev "2")
    endif ()
    set(INF_ESC_CORE_MOTOR_SENSORS_API_REV "${_inf_esc_default_motor_sensors_api_rev}" CACHE STRING
            "Motor sensors unified API revision (1|2)")
    unset(_inf_esc_default_motor_sensors_api_rev)
endif ()
set_property(CACHE INF_ESC_CORE_MOTOR_SENSORS_API_REV PROPERTY STRINGS 1 2)
if (NOT INF_ESC_CORE_MOTOR_SENSORS_API_REV STREQUAL "1"
        AND NOT INF_ESC_CORE_MOTOR_SENSORS_API_REV STREQUAL "2")
    message(FATAL_ERROR "Unsupported INF_ESC_CORE_MOTOR_SENSORS_API_REV: ${INF_ESC_CORE_MOTOR_SENSORS_API_REV} (allowed: 1, 2)")
endif ()
add_compile_definitions(INF_ESC_CORE_MOTOR_SENSORS_API_REV=${INF_ESC_CORE_MOTOR_SENSORS_API_REV})

# Motor commutation / scheme selection.
# Core provides 6-step. External providers may extend via the extension hook.
set(INF_ESC_CORE_MOTOR_SCHEME "6step" CACHE STRING "Motor scheme (6step)")

# Force host-safe backend when MCU build is disabled.
if(NOT INFINITY_BUILD_MCU AND INF_ESC_CORE_INPUT_PROFILE STREQUAL "dshot")
    message(STATUS "INFINITY_BUILD_MCU=OFF: forcing INF_ESC_CORE_INPUT_PROFILE=host_stub to avoid board/MCU ABI dependency.")
    set(INF_ESC_CORE_INPUT_PROFILE "host_stub" CACHE STRING "Motor input backend (dshot|pwm|can|host_stub)" FORCE)
endif()

if(NOT INFINITY_BUILD_MCU AND INF_ESC_CORE_ADC_INPUT_BACKEND STREQUAL "platform")
    message(STATUS "INFINITY_BUILD_MCU=OFF: forcing INF_ESC_CORE_ADC_INPUT_BACKEND=host_stub to avoid board/MCU ABI dependency.")
    set(INF_ESC_CORE_ADC_INPUT_BACKEND "host_stub" CACHE STRING "ADC input backend (platform|host_stub)" FORCE)
endif()

option(INF_ESC_CORE_HOST_PROVIDES_PLATFORM_HAL
        "Host build supplies the platform HAL via test mocks; allows non-stub sensor backends without an MCU board."
        OFF)

if(NOT INFINITY_BUILD_MCU AND NOT INF_ESC_CORE_HOST_PROVIDES_PLATFORM_HAL AND NOT INF_ESC_CORE_SENSORS_BACKEND STREQUAL "observer_stub")
    message(STATUS "INFINITY_BUILD_MCU=OFF: forcing INF_ESC_CORE_SENSORS_BACKEND=observer_stub to avoid board/MCU ABI dependency.")
    set(INF_ESC_CORE_SENSORS_BACKEND "observer_stub" CACHE STRING "Motor sensors backend (hall|observer|observer_stub)" FORCE)
endif()

if(NOT INFINITY_BUILD_MCU AND INF_ESC_CORE_BOARD_BACKEND STREQUAL "platform")
    message(STATUS "INFINITY_BUILD_MCU=OFF: forcing INF_ESC_CORE_BOARD_BACKEND=host_stub to avoid board/MCU ABI dependency.")
    set(INF_ESC_CORE_BOARD_BACKEND "host_stub" CACHE STRING "Board backend (platform|host_stub)" FORCE)
endif()

unset(_inf_esc_default_input_backend)
unset(_inf_esc_default_adc_input_backend)
unset(_inf_esc_default_sensors_backend)
unset(_inf_esc_default_board_backend)
unset(_inf_esc_default_watchdog_sink)
unset(_inf_esc_default_motor_trace_sink)

# Sensorless startup module selection (compile-time, optional).
option(INF_ESC_CORE_STARTUP_SENSORLESS "Enable sensorless startup module (Core)" OFF)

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

set_target_properties(inf_esc_core PROPERTIES
        LINKER_LANGUAGE CXX
)

# -----------------------------
# Board selection (early hook registration)
# -----------------------------
# Board entrypoints may include provider hook files that define
# inf_esc_extend_motor_* CMake functions used by motor sub-modules.
add_subdirectory(src/board)

# Resolve component policy after board selection variables are applied.
set(_core_default_build_components "${CORE_BUILD_COMPONENTS}")
if(_core_default_build_components STREQUAL "" OR _core_default_build_components STREQUAL "auto")
  if(DEFINED INFINITY_EXCLUDE_FIRMWARE AND INFINITY_EXCLUDE_FIRMWARE)
    set(_core_default_build_components "bootloader_only")
  elseif(INF_ESC_CORE_BOOTLOADER)
    set(_core_default_build_components "both")
  else()
    set(_core_default_build_components "firmware_only")
  endif()
endif()

if(NOT _core_default_build_components STREQUAL "bootloader_only"
    AND NOT _core_default_build_components STREQUAL "firmware_only"
    AND NOT _core_default_build_components STREQUAL "both")
  message(FATAL_ERROR
          "CORE_BUILD_COMPONENTS is invalid: ${_core_default_build_components}. "
          "Allowed values: bootloader_only, firmware_only, both.")
endif()

if(_core_default_build_components STREQUAL "bootloader_only")
  set(CORE_BUILD_BOOTLOADER_ARTIFACTS ON CACHE BOOL "Build bootloader image artifacts in Core." FORCE)
  set(CORE_BUILD_FIRMWARE_ARTIFACTS OFF CACHE BOOL "Build firmware image artifacts in Core." FORCE)
elseif(_core_default_build_components STREQUAL "both")
  set(CORE_BUILD_BOOTLOADER_ARTIFACTS ON CACHE BOOL "Build bootloader image artifacts in Core." FORCE)
  set(CORE_BUILD_FIRMWARE_ARTIFACTS ON CACHE BOOL "Build firmware image artifacts in Core." FORCE)
else()
  set(CORE_BUILD_BOOTLOADER_ARTIFACTS OFF CACHE BOOL "Build bootloader image artifacts in Core." FORCE)
  set(CORE_BUILD_FIRMWARE_ARTIFACTS ON CACHE BOOL "Build firmware image artifacts in Core." FORCE)
endif()

set(CORE_BUILD_COMPONENTS "${_core_default_build_components}"
  CACHE STRING "Core build components (auto|bootloader_only|firmware_only|both)" FORCE)
set(INF_ESC_CORE_BOOTLOADER ${CORE_BUILD_BOOTLOADER_ARTIFACTS}
  CACHE BOOL "Enable bootloader ABI module (Core)" FORCE)
if(CORE_BUILD_FIRMWARE_ARTIFACTS)
  set(INFINITY_EXCLUDE_FIRMWARE OFF CACHE BOOL "Exclude all MCU firmware targets" FORCE)
else()
  set(INFINITY_EXCLUDE_FIRMWARE ON CACHE BOOL "Exclude all MCU firmware targets" FORCE)
endif()
unset(_core_default_build_components)

# -----------------------------
# Pipeline selection
# -----------------------------
if(INF_ESC_CORE_PIPELINE STREQUAL "motor")
    add_subdirectory(src/loop/inner/pipeline/motor)

    target_link_libraries(inf_esc_core PRIVATE inf_esc_core_motor_pipeline)

    # Motor pipeline must provide:
    # - inf_esc_core_motor_input_obj  (one TU selected)
    # - inf_esc_core_motor_scheme_obj (one TU selected)
    target_sources(inf_esc_core PRIVATE
            $<TARGET_OBJECTS:inf_esc_core_motor_pipeline_obj>
            $<TARGET_OBJECTS:inf_esc_core_motor_input_obj>
            $<TARGET_OBJECTS:inf_esc_core_motor_sensors_obj>
            $<TARGET_OBJECTS:inf_esc_core_motor_scheme_obj>
            $<TARGET_OBJECTS:inf_esc_core_motor_control_obj>
            $<TARGET_OBJECTS:inf_esc_core_motor_modulation_obj>
            $<TARGET_OBJECTS:inf_esc_core_motor_apply_actuation_obj>
            $<TARGET_OBJECTS:inf_esc_core_motor_startup_obj>
    )
    if(INF_ESC_CORE_MOTOR_TRACE)
        target_sources(inf_esc_core PRIVATE
                $<TARGET_OBJECTS:inf_esc_core_motor_trace_obj>
        )
    endif()
else()
    message(FATAL_ERROR "Unsupported INF_ESC_CORE_PIPELINE for Core: ${INF_ESC_CORE_PIPELINE}")
endif()

# -----------------------------
# Common infra selection
# -----------------------------
add_subdirectory(src/diag)
add_subdirectory(src/param)
add_subdirectory(src/init_registry)
add_subdirectory(src/bootloader)
add_subdirectory(src/bootstrap)
add_subdirectory(src/observability)
add_subdirectory(src/loop/common/adc/input)
add_subdirectory(src/loop/common/safety)
if(INF_ESC_CORE_OUTER_WATCHDOG)
    add_subdirectory(src/loop/outer/watchdog)
endif()

target_sources(inf_esc_core PRIVATE
        $<TARGET_OBJECTS:inf_esc_core_diag_obj>
        $<TARGET_OBJECTS:inf_esc_core_param_obj>
        $<TARGET_OBJECTS:inf_esc_core_bootstrap_obj>
        $<TARGET_OBJECTS:inf_esc_core_board_obj>
        $<TARGET_OBJECTS:inf_esc_core_adc_input_obj>
        $<TARGET_OBJECTS:inf_esc_core_safety_obj>
        $<TARGET_OBJECTS:inf_esc_core_observability_obj>
)

if(INF_ESC_CORE_OUTER_WATCHDOG)
    target_sources(inf_esc_core PRIVATE
            $<TARGET_OBJECTS:inf_esc_core_watchdog_obj>
    )
endif()

if(INF_ESC_CORE_BOOTLOADER)
    target_sources(inf_esc_core PRIVATE
            $<TARGET_OBJECTS:inf_esc_core_bootloader_obj>
    )
endif()

inf_esc_core_bootstrap_validate()
inf_esc_core_bootloader_validate()

# -----------------------------
# Inner loop composition
# -----------------------------
add_subdirectory(src/loop/inner)

# Inner loop must provide:
# - inf_esc_core_inner_loop_obj
target_sources(inf_esc_core PRIVATE
        $<TARGET_OBJECTS:inf_esc_core_inner_loop_obj>
)

# -----------------------------
# libatomic guard (size and speed)
# -----------------------------
function(inf_esc_core_fail_on_libatomic)
    set(_vars
            CMAKE_C_IMPLICIT_LINK_LIBRARIES
            CMAKE_CXX_IMPLICIT_LINK_LIBRARIES
            CMAKE_C_STANDARD_LIBRARIES
            CMAKE_CXX_STANDARD_LIBRARIES
    )

    foreach(_var IN LISTS _vars)
        if(DEFINED ${_var})
            foreach(_item IN LISTS ${_var})
                if(_item STREQUAL "-latomic"
                        OR _item STREQUAL "atomic"
                        OR _item STREQUAL "libatomic"
                        OR _item MATCHES "libatomic\\.a$"
                        OR _item MATCHES "libatomic\\.so$")
                    message(FATAL_ERROR "libatomic is not allowed in Core. ${_var} includes '${_item}'.")
                endif()
            endforeach()
        endif()
    endforeach()

    get_target_property(_link_libs inf_esc_core LINK_LIBRARIES)
    if(_link_libs AND NOT _link_libs STREQUAL "LINK_LIBRARIES-NOTFOUND")
        foreach(_item IN LISTS _link_libs)
            if(_item STREQUAL "atomic" OR _item STREQUAL "libatomic")
                message(FATAL_ERROR "libatomic is not allowed in Core. inf_esc_core links '${_item}'.")
            endif()
        endforeach()
    endif()

    get_target_property(_link_opts inf_esc_core LINK_OPTIONS)
    if(_link_opts AND NOT _link_opts STREQUAL "LINK_OPTIONS-NOTFOUND")
        foreach(_item IN LISTS _link_opts)
            if(_item STREQUAL "-latomic"
                    OR _item MATCHES "libatomic\\.a$"
                    OR _item MATCHES "libatomic\\.so$")
                message(FATAL_ERROR "libatomic is not allowed in Core. inf_esc_core link option '${_item}'.")
            endif()
        endforeach()
    endif()
endfunction()

inf_esc_core_fail_on_libatomic()

# -----------------------------
# Diagnostics
# -----------------------------
set(_inf_esc_input_summary "${INF_ESC_CORE_INPUT_PROFILE}")
if (INF_ESC_CORE_INPUT_PROFILE STREQUAL "dshot")
    set(_inf_esc_input_summary "${INF_ESC_CORE_INPUT_PROFILE}@${INF_ESC_CORE_INPUT_DSHOT_RATE}")
endif ()

message(STATUS "INF_ESC_CORE_PIPELINE      = ${INF_ESC_CORE_PIPELINE}")
message(STATUS "INF_ESC_CORE_INPUT         = ${_inf_esc_input_summary}")
message(STATUS "INF_ESC_CORE_ADC_INPUT_BACKEND = ${INF_ESC_CORE_ADC_INPUT_BACKEND}")
message(STATUS "INF_ESC_CORE_SAFETY_BACKEND    = ${INF_ESC_CORE_SAFETY_BACKEND}")
message(STATUS "INF_ESC_CORE_SAFETY_PROFILE    = ${INF_ESC_CORE_SAFETY_PROFILE} "
        "(SAFETY=${INF_ESC_CORE_ENABLE_SAFETY}, DETECTORS=${INF_ESC_CORE_ENABLE_SAFETY_DETECTORS})")
message(STATUS "INF_ESC_CORE_OUTER_WATCHDOG    = ${INF_ESC_CORE_OUTER_WATCHDOG}")
message(STATUS "INF_ESC_CORE_WATCHDOG_SINK     = ${INF_ESC_CORE_WATCHDOG_SINK}")
if (INF_ESC_CORE_WATCHDOG_SINK STREQUAL "capture")
    message(STATUS "INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY = ${INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY}")
endif ()
message(STATUS "INF_ESC_CORE_MOTOR_TRACE       = ${INF_ESC_CORE_MOTOR_TRACE}")
message(STATUS "INF_ESC_CORE_MOTOR_TRACE_SINK  = ${INF_ESC_CORE_MOTOR_TRACE_SINK}")
message(STATUS "INF_ESC_CORE_SENSORS_BACKEND   = ${INF_ESC_CORE_SENSORS_BACKEND}")
message(STATUS "INF_ESC_CORE_MOTOR_SENSORS_API_REV = ${INF_ESC_CORE_MOTOR_SENSORS_API_REV}")
message(STATUS "INF_ESC_CORE_BOARD_BACKEND     = ${INF_ESC_CORE_BOARD_BACKEND}")
message(STATUS "INF_ESC_CORE_STARTUP_SENSORLESS = ${INF_ESC_CORE_STARTUP_SENSORLESS}")
message(STATUS "INF_ESC_CORE_BOARD_ENTRY       = ${INF_ESC_CORE_BOARD_ENTRY}")
message(STATUS "INF_ESC_CORE_MOTOR_SCHEME  = ${INF_ESC_CORE_MOTOR_SCHEME}")
message(STATUS "INF_ESC_CORE_BOOTLOADER    = ${INF_ESC_CORE_BOOTLOADER}")
message(STATUS "INF_ESC_CORE_BOOTLOADER_BACKEND = ${INF_ESC_CORE_BOOTLOADER_BACKEND}")
message(STATUS "INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE = ${INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE}")
message(STATUS "INF_ESC_CORE_BOOTSTRAP_BACKEND = ${INF_ESC_CORE_BOOTSTRAP_BACKEND}")
message(STATUS "INFINITY_BUILD_MCU    = ${INFINITY_BUILD_MCU}")
message(STATUS "EMIT_DEBUG_ARTIFACTS  = ${EMIT_DEBUG_ARTIFACTS}")

# -----------------------------
# Linked-in object libraries (compiled into inf_esc_core). Conditional
# modules are flagged so it is obvious from configure output which TUs
# end up in the static archive for this build.
# -----------------------------
message(STATUS "")
message(STATUS "Linked-in object libraries (compiled into inf_esc_core):")
message(STATUS "  Foundation:")
message(STATUS "    inf_esc_core_board_obj             (backend: ${INF_ESC_CORE_BOARD_BACKEND})")
message(STATUS "    inf_esc_core_bootstrap_obj         (backend: ${INF_ESC_CORE_BOOTSTRAP_BACKEND})")
message(STATUS "    inf_esc_core_safety_obj            (backend: ${INF_ESC_CORE_SAFETY_BACKEND}, profile: ${INF_ESC_CORE_SAFETY_PROFILE})")
message(STATUS "    inf_esc_core_adc_input_obj         (backend: ${INF_ESC_CORE_ADC_INPUT_BACKEND})")
message(STATUS "    inf_esc_core_inner_loop_obj")
if (INF_ESC_CORE_BOOTLOADER)
    message(STATUS "    inf_esc_core_bootloader_obj        (backend: ${INF_ESC_CORE_BOOTLOADER_BACKEND}, route: ${INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE})")
else ()
    message(STATUS "    [bootloader module disabled]")
endif ()
if (INF_ESC_CORE_PIPELINE STREQUAL "motor")
    message(STATUS "  Motor pipeline:")
    message(STATUS "    inf_esc_core_motor_pipeline_obj    (orchestrator)")
    message(STATUS "    inf_esc_core_motor_input_obj       (backend: ${_inf_esc_input_summary})")
    message(STATUS "    inf_esc_core_motor_sensors_obj     (backend: ${INF_ESC_CORE_SENSORS_BACKEND}, api rev: ${INF_ESC_CORE_MOTOR_SENSORS_API_REV})")
    message(STATUS "    inf_esc_core_motor_scheme_obj      (scheme: ${INF_ESC_CORE_MOTOR_SCHEME})")
    message(STATUS "    inf_esc_core_motor_control_obj")
    message(STATUS "    inf_esc_core_motor_modulation_obj")
    message(STATUS "    inf_esc_core_motor_apply_actuation_obj")
    message(STATUS "    inf_esc_core_motor_startup_obj     (sensorless: ${INF_ESC_CORE_STARTUP_SENSORLESS})")
    if (INF_ESC_CORE_MOTOR_TRACE)
        message(STATUS "    inf_esc_core_motor_trace_obj       (sink: ${INF_ESC_CORE_MOTOR_TRACE_SINK})")
    else ()
        message(STATUS "    [motor trace disabled]")
    endif ()
endif ()
message(STATUS "  Outer loop:")
if (INF_ESC_CORE_OUTER_WATCHDOG)
    message(STATUS "    inf_esc_core_watchdog_obj          (sink: ${INF_ESC_CORE_WATCHDOG_SINK}, max events/tick: ${INF_ESC_CORE_OUTER_WATCHDOG_MAX_EVENTS})")
else ()
    message(STATUS "    [outer watchdog disabled]")
endif ()
message(STATUS "")

unset(_inf_esc_input_summary)

# -----------------------------
# External ABI surface (public headers consumed by CLI, validation
# tools and board adapters). Listed here so that anyone configuring the
# build sees at a glance which contracts the firmware emits and which
# state the CLI can read back.
# -----------------------------
message(STATUS "")
message(STATUS "External ABI surface (read by CLI / validation / board adapters):")
message(STATUS "  Wire-out records (firmware -> consumer):")
message(STATUS "    UnifiedState records       : include/inf_esc_core/loop/outer/watchdog/api_unified_state.hpp")
message(STATUS "    Bootloader header family   : include/inf_esc_core/bootloader/api/api_bootloader_headers.hpp")
message(STATUS "    Bootloader payload builders: include/inf_esc_core/bootloader/api/api_bootloader_payload_builders.hpp")
message(STATUS "    Motor trace samples        : include/inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp")
message(STATUS "    Safety events / state      : include/inf_esc_core/loop/common/safety/api_safety.hpp")
message(STATUS "    Safety events queue meta   : include/inf_esc_core/loop/common/safety/api_safety_events.hpp")
message(STATUS "  State queries (CLI / validation pulls these from firmware):")
message(STATUS "    Bootloader state + layout  : include/inf_esc_core/bootloader/api/api_bootloader.hpp")
message(STATUS "    Bootloader baseline FSM    : include/inf_esc_core/bootloader/api/api_bootloader_baseline_state.hpp")
message(STATUS "    Bootstrap silicon contract : include/inf_esc_core/bootstrap/api/api_bootstrap.hpp")
message(STATUS "    Board static info          : include/inf_esc_core/board/board_api.hpp")
message(STATUS "    Validation snapshot        : include/inf_esc_core/loop/outer/watchdog/api_validation.hpp")
message(STATUS "    Capture ring + stats       : include/inf_esc_core/loop/outer/watchdog/api_capture.hpp")
message(STATUS "    Watchdog loop / publish    : include/inf_esc_core/loop/outer/watchdog/api_watchdog.hpp")
message(STATUS "    ADC input snapshot         : include/inf_esc_core/loop/common/adc/input/api_adc_input.hpp")
message(STATUS "    Pipeline config snapshot   : include/inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp")
message(STATUS "  Foundation:")
message(STATUS "    Fixed-width types          : include/inf_esc_core/base/types.hpp")
message(STATUS "")

# -----------------------------
# Core own capability declaration
# -----------------------------
# Capability atoms describe *what* Core itself offers in the current
# configuration. Boards consume the same atom vocabulary through the
# board.manifest.json contract; Engine consumes it through its own
# compat gate. No brand names, tier names, or license names appear
# here — capability is a pure feature-presence statement.
#
# Vocabulary registry: see docs/board_manifest_contract.md and the
# capability vocabulary maintained alongside it. Adding a new atom
# below requires no consumer changes; gates do flat string-membership
# checks against INF_ESC_CORE_OWN_CAPABILITIES.
inf_esc_core_set_own_capabilities(pipeline_${INF_ESC_CORE_PIPELINE})

if(DEFINED INF_ESC_CORE_MOTOR_SCHEME AND NOT INF_ESC_CORE_MOTOR_SCHEME STREQUAL "")
    inf_esc_core_set_own_capabilities(commutation_${INF_ESC_CORE_MOTOR_SCHEME})
endif()

if(INF_ESC_CORE_INPUT_PROFILE STREQUAL "dshot")
    inf_esc_core_set_own_capabilities(input_dshot_${INF_ESC_CORE_INPUT_DSHOT_RATE})
elseif(NOT INF_ESC_CORE_INPUT_PROFILE STREQUAL "")
    inf_esc_core_set_own_capabilities(input_${INF_ESC_CORE_INPUT_PROFILE})
endif()

if(NOT INF_ESC_CORE_ADC_INPUT_BACKEND STREQUAL "")
    inf_esc_core_set_own_capabilities(adc_input_${INF_ESC_CORE_ADC_INPUT_BACKEND})
endif()

if(NOT INF_ESC_CORE_SENSORS_BACKEND STREQUAL "")
    inf_esc_core_set_own_capabilities(sensors_${INF_ESC_CORE_SENSORS_BACKEND})
endif()

if(NOT INF_ESC_CORE_BOARD_BACKEND STREQUAL "")
    inf_esc_core_set_own_capabilities(board_adapter_${INF_ESC_CORE_BOARD_BACKEND})
endif()

if(NOT INF_ESC_CORE_SAFETY_BACKEND STREQUAL "")
    inf_esc_core_set_own_capabilities(safety_${INF_ESC_CORE_SAFETY_BACKEND})
endif()

if(INF_ESC_CORE_BOOTLOADER)
    inf_esc_core_set_own_capabilities(bootloader_${INF_ESC_CORE_BOOTLOADER_BACKEND})
endif()

message(STATUS "")
message(STATUS "Core own capabilities: ${INF_ESC_CORE_OWN_CAPABILITIES}")
message(STATUS "Board declared capabilities: ${INF_ESC_BOARD_CAPABILITIES}")
message(STATUS "")

# -----------------------------
# Optional: Host tests
# -----------------------------
# enable_testing() must run at the top-level CMakeLists.txt so ctest
# invoked from the build root discovers tests registered under
# tests/. The tests subdirectory also calls enable_testing() in its
# own scope (idempotent), which keeps it valid for dev flows that
# configure the subdir directly.
if(INFINITY_BUILD_HOST_TESTS)
    # Host-test builds run -Wall -Wextra -Werror so every warning the
    # compiler raises must be addressed before CI closes. Firmware /
    # target builds keep their own toolchain-level flags from
    # cmake/toolchains/*.cmake and are NOT promoted to -Werror here —
    # vendor SDK headers and per-MCU startup code occasionally surface
    # warnings that belong in the board-side build gate, not the
    # host-test contract.
    add_compile_options(-Wall -Wextra -Werror)
    enable_testing()
    add_subdirectory(tests)
endif()

# -----------------------------
# Firmware examples
# -----------------------------
# The bare-metal firmware example was board-specific (board startup
# sources, linker scripts, flash addresses) and now lives in the matching
# board repository's examples/firmware/ tree. Core itself does not ship
# a firmware example target.
