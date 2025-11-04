# Bare-metal friendly example firmware builder
# Emits firmware.bin + manifest.json; debug artifacts optional.
# All comments are in English.

cmake_minimum_required(VERSION 3.20)

project(inf_esc_examples
        VERSION 1.1.0
        LANGUAGES C CXX
)

# ------------------------------------------------------------------
# Host-only guard: if INFINITY_EXCLUDE_FIRMWARE is ON, skip firmware
# completely (useful for Windows CLion runs without ARM toolchain).
# ------------------------------------------------------------------
if(INFINITY_EXCLUDE_FIRMWARE)
  message(STATUS "[Infinity-ESC] Host-only: skipping examples/stm32_firmware (firmware build disabled)")
  return()
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT TARGET inf_esc_core)
  message(FATAL_ERROR "Target 'inf_esc_core' not found. Add this directory from the root project after creating the core library.")
endif()

# Build toggles (inherit from cache)
option(INFINITY_BUILD_MCU         "Build embedded firmware for MCU targets" ON)
option(INFINITY_BUILD_HOST_TESTS  "Force building host-side unit tests even when cross-compiling" OFF)
option(EMIT_DEBUG_ARTIFACTS       "Keep ELF/MAP/LST next to firmware.bin" OFF)

# Profile/board/mcu from cache (provided by root & entrypoint)
set(CORE_BUILD_PROFILE "standard" CACHE STRING "Core build profile")
set(ESC_BOARD          "${ESC_BOARD}"        CACHE STRING "Canonical board id '<family>_<token>'")
set(ESC_BOARD_FAMILY   "${ESC_BOARD_FAMILY}" CACHE STRING "Board family")
set(ESC_BOARD_TOKEN    "${ESC_BOARD_TOKEN}"  CACHE STRING "Board token (e.g. v10)")
set(ESC_MCU            "${ESC_MCU}"          CACHE STRING "MCU family id")

message(STATUS "[Infinity-ESC] Config: ESC_MCU='${ESC_MCU}', ESC_BOARD='${ESC_BOARD}'")

# Repro flags from environment (split safely)
set(REPRO_FLAGS "$ENV{REPRO_FLAGS}")
if(REPRO_FLAGS)
  separate_arguments(REPRO_FLAGS_LIST NATIVE_COMMAND "${REPRO_FLAGS}")
  add_compile_options(${REPRO_FLAGS_LIST})
  add_link_options(${REPRO_FLAGS_LIST})
endif()

include_directories(
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/boards
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Firmware sources
set(FW_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/uart_adapter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/syscalls_stubs.c
)

# Defaults per board token (can be refined by overlays if needed)
set(STEP_MODE "6step")
set(FOC_ENABLED "OFF")
if(ESC_BOARD_TOKEN STREQUAL "v20")
  set(STEP_MODE "12step")
  set(FOC_ENABLED "OFF")
endif()

# Build embedded elf
add_executable(firmware_elf ${FW_SOURCES})
target_link_libraries(firmware_elf PRIVATE inf_esc_core m)
target_compile_definitions(firmware_elf PRIVATE CORE_BUILD_PROFILE=${CORE_BUILD_PROFILE})

# Mirror board macro to the firmware target
string(TOUPPER "${ESC_BOARD_FAMILY}" _FAM_UP)
string(TOUPPER "${ESC_BOARD_TOKEN}"  _TOK_UP)
target_compile_definitions(firmware_elf PRIVATE "ESC_BOARD_${_FAM_UP}_${_TOK_UP}")

# Size-oriented flags
target_compile_options(firmware_elf PRIVATE -Os -ffunction-sections -fdata-sections)

# Keep specs only here (avoid duplicates)
target_link_options(firmware_elf PRIVATE
        -Wl,--gc-sections
        -Wl,--as-needed
        -specs=nosys.specs
        -specs=sync-none.specs
        "-Wl,-Map,${CMAKE_BINARY_DIR}/examples/stm32_firmware/firmware.map"
)

# Objcopy to produce firmware.bin
find_program(CMAKE_OBJCOPY arm-none-eabi-objcopy)
if(NOT CMAKE_OBJCOPY)
  message(FATAL_ERROR "arm-none-eabi-objcopy not found in PATH")
endif()

set(FW_DIR "${CMAKE_BINARY_DIR}/examples/stm32_firmware")
file(MAKE_DIRECTORY "${FW_DIR}")
set(FW_BIN_PATH "${FW_DIR}/firmware.bin")
set(FW_MAP_PATH "${FW_DIR}/firmware.map")
set(FW_LST_PATH "${FW_DIR}/firmware.lst")

add_custom_command(TARGET firmware_elf POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:firmware_elf> ${FW_BIN_PATH}
        COMMENT "Objcopy → ${FW_BIN_PATH}"
)

# Optional debug artifacts
if(EMIT_DEBUG_ARTIFACTS)
  add_custom_command(TARGET firmware_elf POST_BUILD
          COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:firmware_elf> "${FW_DIR}/firmware.elf"
          COMMENT "Debug artifacts kept next to firmware.bin"
  )
  find_program(CMAKE_OBJDUMP arm-none-eabi-objdump)
  if(CMAKE_OBJDUMP)
    add_custom_command(TARGET firmware_elf POST_BUILD
            COMMAND ${CMAKE_OBJDUMP} -d $<TARGET_FILE:firmware_elf> > "${FW_LST_PATH}"
            COMMENT "Objdump → ${FW_LST_PATH}"
    )
  endif()
endif()

# Manifest (collect link options at configure time)
get_property(_LINK_OPTS TARGET firmware_elf PROPERTY LINK_OPTIONS)
if(_LINK_OPTS)
  string (JOIN " " LINK_OPTS_JOINED ${_LINK_OPTS})
else()
  set(LINK_OPTS_JOINED "")
endif()

# Git describe (best-effort)
find_program(GIT_BIN git)
if(GIT_BIN)
  execute_process(
          COMMAND "${GIT_BIN}" describe --always --dirty --tags
          WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
          RESULT_VARIABLE GIT_OK
          OUTPUT_VARIABLE GIT_DESC
          OUTPUT_STRIP_TRAILING_WHITESPACE
  )
  if(NOT GIT_OK EQUAL 0)
    set(GIT_DESC "unknown")
  endif()
else()
  set(GIT_DESC "unknown")
endif()

# Emit manifest.json
set(MANIFEST_PATH "${FW_DIR}/manifest.json")
file(WRITE  "${MANIFEST_PATH}" "{\n")
file(APPEND "${MANIFEST_PATH}" "  \"product\": \"Infinity-ESC Core firmware\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"git\": \"${GIT_DESC}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"mcu\": \"${ESC_MCU}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"board\": {\"id\": \"${ESC_BOARD}\", \"family\": \"${ESC_BOARD_FAMILY}\", \"variant\": \"${ESC_BOARD_TOKEN}\"},\n")
file(APPEND "${MANIFEST_PATH}" "  \"profile\": \"${CORE_BUILD_PROFILE}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"step_mode\": \"${STEP_MODE}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"foc\": \"${FOC_ENABLED}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"toolchain\": {\"cxx_id\": \"${CMAKE_CXX_COMPILER_ID}\", \"cxx_ver\": \"${CMAKE_CXX_COMPILER_VERSION}\"},\n")
file(APPEND "${MANIFEST_PATH}" "  \"compile_options\": \"\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"link_options\": \"${LINK_OPTS_JOINED}\"\n")
file(APPEND "${MANIFEST_PATH}" "}\n")

message(STATUS "[Infinity-ESC] Firmware output     : ${FW_BIN_PATH}")
message(STATUS "[Infinity-ESC] Debug artifacts    : ${EMIT_DEBUG_ARTIFACTS}")

# Tests are host-only; skip in cross builds
if(NOT CMAKE_CROSSCOMPILING OR INFINITY_BUILD_HOST_TESTS)
  enable_testing()
  file(GLOB TEST_SOURCES "${CMAKE_SOURCE_DIR}/tests/*.cpp")
  foreach(TS ${TEST_SOURCES})
    get_filename_component(TNAME "${TS}" NAME_WE)
    add_executable(${TNAME} EXCLUDE_FROM_ALL ${TS})
    target_link_libraries(${TNAME} PRIVATE inf_esc_core m)
    add_test(NAME ${TNAME} COMMAND ${TNAME})
  endforeach()
else()
  message(STATUS "[Infinity-ESC] Skipping unit tests under cross-compilation (newlib syscalls not available).")
endif()

# Summary
message(STATUS "------------------------------------------------------------")
message(STATUS "Infinity ESC Example Build Summary")
message(STATUS "  MCU (core)              : ${ESC_MCU}")
message(STATUS "  Board (canonical)       : ${ESC_BOARD}")
message(STATUS "  Embedded firmware       : ON (firmware.bin)")
message(STATUS "  step_mode               : ${STEP_MODE}")
message(STATUS "  FOC                     : ${FOC_ENABLED}")
message(STATUS "  Debug artifacts         : ${EMIT_DEBUG_ARTIFACTS}")
message(STATUS "------------------------------------------------------------")
