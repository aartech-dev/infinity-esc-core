# LATEST: 2025-11-03 — bare-metal friendly example build:
# - Do not (re)create inf_esc_core
# - Link only core + m; rely on core to handle atomics (libatomic or shim)
# - Keep nosys.specs + minimal syscalls stubs
# - Emit firmware.bin + manifest.json in build tree; entrypoint copies only these

cmake_minimum_required(VERSION 3.20)

project(inf_esc_examples
        VERSION 1.1.0
        LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_GENERATOR)
  set(CMAKE_GENERATOR "Ninja" CACHE STRING "Default generator" FORCE)
endif()

option(INFINITY_BUILD_MCU "Build embedded firmware for MCU targets" OFF)
option(INFINITY_BUILD_HOST_TESTS "Force building host-side unit tests even when cross-compiling" OFF)
option(EMIT_DEBUG_ARTIFACTS "Keep ELF/MAP/LST next to firmware.bin" OFF)

message(STATUS "[Infinity-ESC] INFINITY_BUILD_MCU=${INFINITY_BUILD_MCU}")
message(STATUS "[Infinity-ESC] INFINITY_BUILD_HOST_TESTS=${INFINITY_BUILD_HOST_TESTS}")
message(STATUS "[Infinity-ESC] EMIT_DEBUG_ARTIFACTS=${EMIT_DEBUG_ARTIFACTS}")

set(CORE_BUILD_PROFILE "standard" CACHE STRING "Core build profile")
set(ESC_BOARD "remora_v10" CACHE STRING "Board model (remora_v10|remora_v12|remora_v20)")
set(ESC_MCU "at32f421" CACHE STRING "MCU family id (at32f421, stm32f4, stm32g4, stm32h7)")

message(STATUS "[Infinity-ESC] Config: ESC_MCU='${ESC_MCU}', ESC_BOARD='${ESC_BOARD}'")

set(REPRO_FLAGS "$ENV{REPRO_FLAGS}")
if(REPRO_FLAGS)
  add_compile_options(${REPRO_FLAGS})
  add_link_options(${REPRO_FLAGS})
endif()

if(NOT TARGET inf_esc_core)
  message(FATAL_ERROR "Target 'inf_esc_core' not found. This directory must be added by the root CMakeLists.txt.")
endif()

include_directories(
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/boards
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

set(FW_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/uart_adapter.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/syscalls_stubs.c
)

if(FW_SOURCES)
  add_executable(firmware_elf ${FW_SOURCES})
  target_link_libraries(firmware_elf PRIVATE inf_esc_core m)
  target_compile_definitions(firmware_elf PRIVATE CORE_BUILD_PROFILE=${CORE_BUILD_PROFILE})

  if(ESC_BOARD STREQUAL "remora_v10")
    target_compile_definitions(firmware_elf PRIVATE ESC_BOARD_REMORA_V10)
    set(STEP_MODE "6step")
    set(FOC_ENABLED "OFF")
  elseif(ESC_BOARD STREQUAL "remora_v12")
    target_compile_definitions(firmware_elf PRIVATE ESC_BOARD_REMORA_V12)
    set(STEP_MODE "6step")
    set(FOC_ENABLED "OFF")
  elseif(ESC_BOARD STREQUAL "remora_v20")
    target_compile_definitions(firmware_elf PRIVATE ESC_BOARD_REMORA_V20)
    set(STEP_MODE "12step")
    set(FOC_ENABLED "OFF")
  else()
    set(STEP_MODE "6step")
    set(FOC_ENABLED "OFF")
  endif()

  target_compile_options(firmware_elf PRIVATE -Os -ffunction-sections -fdata-sections)
  target_link_options(firmware_elf PRIVATE
          -Wl,--gc-sections
          -Wl,--as-needed
          -specs=nosys.specs
          -specs=sync-none.specs
          "-Wl,-Map,${CMAKE_BINARY_DIR}/examples/stm32_firmware/firmware.map"
  )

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

  # ---- Manifest (avoid generator expressions inside Ninja rules) ---------------
  # Collect link options at configure time into a plain string.
  get_property(_LINK_OPTS TARGET firmware_elf PROPERTY LINK_OPTIONS)
  if(_LINK_OPTS)
    string (JOIN " " LINK_OPTS_JOINED ${_LINK_OPTS})
  else()
    set(LINK_OPTS_JOINED "")
  endif()

  # Git describe (best effort)
  find_program(GIT_BIN git)
  if(GIT_BIN)
    execute_process(COMMAND "${GIT_BIN}" describe --always --dirty --tags
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            RESULT_VARIABLE GIT_OK
            OUTPUT_VARIABLE GIT_DESC
            OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT GIT_OK EQUAL 0)
      set(GIT_DESC "unknown")
    endif()
  else()
    set(GIT_DESC "unknown")
  endif()

  set(MANIFEST_PATH "${FW_DIR}/manifest.json")
  file(WRITE "${MANIFEST_PATH}" "{\n")
  file(APPEND "${MANIFEST_PATH}" "  \"product\": \"Infinity-ESC Core firmware\",\n")
  file(APPEND "${MANIFEST_PATH}" "  \"git\": \"${GIT_DESC}\",\n")
  file(APPEND "${MANIFEST_PATH}" "  \"mcu\": \"${ESC_MCU}\",\n")
  file(APPEND "${MANIFEST_PATH}" "  \"board\": {\"id\": \"${ESC_BOARD}\", \"family\": \"remora\", \"variant\": \"${ESC_BOARD}\"},\n")
  file(APPEND "${MANIFEST_PATH}" "  \"profile\": \"${CORE_BUILD_PROFILE}\",\n")
  file(APPEND "${MANIFEST_PATH}" "  \"step_mode\": \"${STEP_MODE}\",\n")
  file(APPEND "${MANIFEST_PATH}" "  \"foc\": \"${FOC_ENABLED}\",\n")
  file(APPEND "${MANIFEST_PATH}" "  \"toolchain\": {\"cxx_id\": \"${CMAKE_CXX_COMPILER_ID}\", \"cxx_ver\": \"${CMAKE_CXX_COMPILER_VERSION}\"},\n")
  file(APPEND "${MANIFEST_PATH}" "  \"compile_options\": \"\",\n")
  file(APPEND "${MANIFEST_PATH}" "  \"link_options\": \"${LINK_OPTS_JOINED}\"\n")
  file(APPEND "${MANIFEST_PATH}" "}\n")

  message(STATUS "[Infinity-ESC] Firmware output     : ${FW_BIN_PATH}")
  message(STATUS "[Infinity-ESC] Debug artifacts    : ${EMIT_DEBUG_ARTIFACTS}")
else()
  message(STATUS "[Infinity-ESC] No firmware sources under examples/stm32_firmware/src — only core will be built.")
endif()

if(NOT CMAKE_CROSSCOMPILING OR INFINITY_BUILD_HOST_TESTS)
  enable_testing()
  file(GLOB TEST_SOURCES "${CMAKE_SOURCE_DIR}/tests/*.cpp")
  foreach(TS ${TEST_SOURCES})
    get_filename_component(TNAME "${TS}" NAME_WE)
    add_executable(${TNAME} ${TS})
    target_link_libraries(${TNAME} PRIVATE inf_esc_core m)
    add_test(NAME ${TNAME} COMMAND ${TNAME})
  endforeach()
else()
  message(STATUS "[Infinity-ESC] Skipping unit tests under cross-compilation (newlib syscalls not available).")
endif()

message(STATUS "------------------------------------------------------------")
message(STATUS "Infinity ESC Example Build Summary")
message(STATUS "  MCU (core)              : ${ESC_MCU}")
message(STATUS "  Board (canonical)       : ${ESC_BOARD}")
if(FW_SOURCES)
  message(STATUS "  Embedded firmware       : ON (firmware.bin)")
  message(STATUS "  step_mode               : ${STEP_MODE}")
  message(STATUS "  FOC                     : ${FOC_ENABLED}")
  message(STATUS "  Debug artifacts         : ${EMIT_DEBUG_ARTIFACTS}")
else()
  message(STATUS "  Embedded firmware       : OFF (no example sources)")
endif()
message(STATUS "------------------------------------------------------------")
