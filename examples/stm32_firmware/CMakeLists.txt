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
set(CORE_BUILD_PROFILE "standard" CACHE STRING "Core build profile (standard|performance|extreme)")
set_property(CACHE CORE_BUILD_PROFILE PROPERTY STRINGS standard performance extreme)
set(ESC_BOARD          "${ESC_BOARD}"        CACHE STRING "Canonical board id '<family>_<token>'")
set(ESC_BOARD_FAMILY   "${ESC_BOARD_FAMILY}" CACHE STRING "Board family")
set(ESC_BOARD_TOKEN    "${ESC_BOARD_TOKEN}"  CACHE STRING "Board token (e.g. v10)")
set(ESC_MCU            "${ESC_MCU}"          CACHE STRING "MCU family id")

# Build metadata (UTC timestamp, host info, generator, build type)
string(TIMESTAMP BUILD_TIME_UTC "%Y-%m-%dT%H:%M:%SZ" UTC)
if(DEFINED CMAKE_BUILD_TYPE AND NOT CMAKE_BUILD_TYPE STREQUAL "")
  set(BUILD_TYPE_STR "${CMAKE_BUILD_TYPE}")
else()
  set(BUILD_TYPE_STR "$<IF:$<CONFIG:> ,unknown,$<CONFIG>>")
endif()
set(BUILD_HOST_OS        "${CMAKE_HOST_SYSTEM_NAME}")
set(BUILD_HOST_OS_VER    "${CMAKE_HOST_SYSTEM_VERSION}")
set(BUILD_HOST_ARCH      "${CMAKE_HOST_SYSTEM_PROCESSOR}")
set(BUILD_GENERATOR      "${CMAKE_GENERATOR}")

message(STATUS "[Infinity-ESC] Config: ESC_MCU='${ESC_MCU}', ESC_BOARD='${ESC_BOARD}', CORE_BUILD_PROFILE='${CORE_BUILD_PROFILE}'")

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
target_link_libraries(firmware_elf PRIVATE inf_esc_core)
if(NOT MSVC)
  target_link_libraries(firmware_elf PRIVATE m)
endif()
target_compile_definitions(firmware_elf PRIVATE CORE_BUILD_PROFILE=${CORE_BUILD_PROFILE})

# Mirror board macro to the firmware target
string(TOUPPER "${ESC_BOARD_FAMILY}" _FAM_UP)
string(TOUPPER "${ESC_BOARD_TOKEN}"  _TOK_UP)
target_compile_definitions(firmware_elf PRIVATE "ESC_BOARD_${_FAM_UP}_${_TOK_UP}")

# Size-oriented defaults (REPRO_FLAGS can override)
target_compile_options(firmware_elf PRIVATE -Os -ffunction-sections -fdata-sections)

# ---- Profile mapping to preprocessor (flags via REPRO_FLAGS) ----
if(CORE_BUILD_PROFILE STREQUAL "performance")
  target_compile_definitions(firmware_elf PRIVATE INF_ESC_PROFILE_PERF=1)
elseif(CORE_BUILD_PROFILE STREQUAL "extreme")
  target_compile_definitions(firmware_elf PRIVATE INF_ESC_PROFILE_PERF=1 INF_ESC_FAST_MATH=1)
endif()

# Linker basics (keep specs only here; REPRO_FLAGS may add more)
target_link_options(firmware_elf PRIVATE
        -Wl,--gc-sections
        -Wl,--as-needed
        -specs=nosys.specs
        -specs=sync-none.specs
        "-Wl,-Map,${CMAKE_BINARY_DIR}/examples/stm32_firmware/firmware.map"
)

# Propagate slot-size symbol only if overlay defined the sizes
if(DEFINED ESC_SLOT_A_KB)
  target_link_options(firmware_elf PRIVATE "-Wl,--defsym,ESC_SLOT_A_MAX=${ESC_SLOT_A_KB}*1024")
endif()

# ---- Apply REPRO_FLAGS last to firmware_elf ----
function(inf_apply_repro_flags tgt)
  set(REPRO_FLAGS "$ENV{REPRO_FLAGS}")
  if(REPRO_FLAGS)
    separate_arguments(REPRO_FLAGS_LIST NATIVE_COMMAND "${REPRO_FLAGS}")
    message(STATUS "[Infinity-ESC] REPRO_FLAGS → ${tgt}: ${REPRO_FLAGS}")
    target_compile_options(${tgt} PRIVATE ${REPRO_FLAGS_LIST})
    target_link_options(${tgt} PRIVATE ${REPRO_FLAGS_LIST})
  endif()
endfunction()
inf_apply_repro_flags(firmware_elf)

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
file(APPEND "${MANIFEST_PATH}" "  \"build_time_utc\": \"${BUILD_TIME_UTC}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"build_type\": \"${BUILD_TYPE_STR}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"generator\": \"${BUILD_GENERATOR}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"host\": {\"os\": \"${BUILD_HOST_OS}\", \"version\": \"${BUILD_HOST_OS_VER}\", \"arch\": \"${BUILD_HOST_ARCH}\"},\n")
file(APPEND "${MANIFEST_PATH}" "  \"mcu\": \"${ESC_MCU}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"board\": {\"id\": \"${ESC_BOARD}\", \"family\": \"${ESC_BOARD_FAMILY}\", \"variant\": \"${ESC_BOARD_TOKEN}\"},\n")
file(APPEND "${MANIFEST_PATH}" "  \"profile\": \"${CORE_BUILD_PROFILE}\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"extreme\": \"$<IF:$<STREQUAL:${CORE_BUILD_PROFILE},extreme>,true,false>\",\n")
file(APPEND "${MANIFEST_PATH}" "  \"fast_math\": \"$<IF:$<STREQUAL:${CORE_BUILD_PROFILE},extreme>,true,false>\",\n")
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
    target_link_libraries(${TNAME} PRIVATE inf_esc_core)
    if(NOT MSVC)
      target_link_libraries(${TNAME} PRIVATE m)
    endif()
    add_test(NAME ${TNAME} COMMAND ${TNAME})
  endforeach()
else()
  message(STATUS "[Infinity-ESC] Skipping unit tests under cross-compilation (newlib syscalls not available).")
endif()

# Summary
message(STATUS "------------------------------------------------------------")
message(STATUS "Infinity ESC Build Summary")
message(STATUS "  MCU (core)              : ${ESC_MCU}")
message(STATUS "  Board (canonical)       : ${ESC_BOARD}")
message(STATUS "  Embedded firmware       : ON (firmware.bin)")
message(STATUS "  profile                 : ${CORE_BUILD_PROFILE}")
message(STATUS "  step_mode               : ${STEP_MODE}")
message(STATUS "  FOC                     : ${FOC_ENABLED}")
message(STATUS "  Build type              : ${BUILD_TYPE_STR}")
message(STATUS "  Build time (UTC)        : ${BUILD_TIME_UTC}")
message(STATUS "  Host                    : ${BUILD_HOST_OS} ${BUILD_HOST_OS_VER} (${BUILD_HOST_ARCH})")
message(STATUS "  Generator               : ${BUILD_GENERATOR}")
message(STATUS "  Debug artifacts         : ${EMIT_DEBUG_ARTIFACTS}")
message(STATUS "------------------------------------------------------------")
