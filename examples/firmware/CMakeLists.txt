# Bare-metal firmware example for Core.
# All comments are in English.
#
# [placeholder-version: CMakeLists.txt v6]

cmake_minimum_required(VERSION 3.27)

project(inf_esc_firmware_example
        LANGUAGES C CXX
)

if(DEFINED INFINITY_EXCLUDE_FIRMWARE AND INFINITY_EXCLUDE_FIRMWARE)
  message(STATUS "[Infinity-ESC] Firmware example skipped: INFINITY_EXCLUDE_FIRMWARE=ON")
  return()
endif()

if(NOT INFINITY_BUILD_MCU)
  message(STATUS "[Infinity-ESC] Firmware example skipped: INFINITY_BUILD_MCU=OFF")
  return()
endif()

if(NOT TARGET inf_esc_core)
  message(FATAL_ERROR "Target 'inf_esc_core' not found. Add this directory after creating the core library.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(EMIT_DEBUG_ARTIFACTS "Keep ELF/MAP/LST next to firmware.bin" OFF)

set(INF_ESC_CORE_INPUT_BACKEND "pwm" CACHE STRING "Motor input backend (dshot|pwm|can|host_stub)")
set(INF_ESC_CORE_ADC_INPUT_BACKEND "platform" CACHE STRING "ADC input backend (platform|host_stub)")
set(INF_ESC_CORE_SENSORS_BACKEND "observer" CACHE STRING "Motor sensors backend (hall|observer|observer_fast|observer_libm|observer_stub)")
set(INF_ESC_CORE_BOARD_BACKEND "platform" CACHE STRING "Board backend (platform|host_stub)")
set(INF_ESC_CORE_STARTUP_SENSORLESS ON CACHE BOOL "Enable sensorless startup module (Core)")

set(INF_ESC_FIRMWARE_STARTUP_SOURCES "" CACHE STRING "Firmware startup sources list")
set(INF_ESC_FIRMWARE_LINKER_SCRIPT "" CACHE FILEPATH "Firmware linker script path")

set(_startup_sources "")
if(INF_ESC_FIRMWARE_STARTUP_SOURCES)
  list(APPEND _startup_sources ${INF_ESC_FIRMWARE_STARTUP_SOURCES})
elseif(DEFINED REMORA_STARTUP_SOURCES AND NOT "${REMORA_STARTUP_SOURCES}" STREQUAL "")
  list(APPEND _startup_sources ${REMORA_STARTUP_SOURCES})
endif()

if(NOT _startup_sources)
  message(FATAL_ERROR "No startup sources. Set INF_ESC_FIRMWARE_STARTUP_SOURCES or provide board repo variables.")
endif()

set(_linker_script "")
if(INF_ESC_FIRMWARE_LINKER_SCRIPT AND EXISTS "${INF_ESC_FIRMWARE_LINKER_SCRIPT}")
  set(_linker_script "${INF_ESC_FIRMWARE_LINKER_SCRIPT}")
elseif(DEFINED REMORA_LINKER_FLASH AND EXISTS "${REMORA_LINKER_FLASH}")
  set(_linker_script "${REMORA_LINKER_FLASH}")
elseif(DEFINED REMORA_MCU_LINKER_FLASH AND EXISTS "${REMORA_MCU_LINKER_FLASH}")
  set(_linker_script "${REMORA_MCU_LINKER_FLASH}")
endif()

if(NOT _linker_script)
  message(FATAL_ERROR "No linker script. Set INF_ESC_FIRMWARE_LINKER_SCRIPT or provide board repo variables.")
endif()

set(FW_SOURCES
  ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/syscalls_stubs.c
)
list(APPEND FW_SOURCES ${_startup_sources})

add_executable(firmware_elf ${FW_SOURCES})
target_link_libraries(firmware_elf PRIVATE inf_esc_core)
if(NOT MSVC)
  target_link_libraries(firmware_elf PRIVATE m)
endif()

target_compile_options(firmware_elf PRIVATE -Os -ffunction-sections -fdata-sections)
target_compile_definitions(firmware_elf PRIVATE INF_ESC_CORE_ENABLE_ADC_OUTPUT_PIPELINE=0)
target_compile_definitions(firmware_elf PRIVATE INF_ESC_CORE_ENABLE_SAFETY=1)

target_link_options(firmware_elf PRIVATE
  -Wl,--gc-sections
  -Wl,--as-needed
  -nostartfiles
  -specs=nosys.specs
  -specs=sync-none.specs
  "-Wl,-Map,${CMAKE_BINARY_DIR}/examples/firmware/firmware.map"
  "-T${_linker_script}"
)

set(FW_DIR "${CMAKE_BINARY_DIR}/examples/firmware")
file(MAKE_DIRECTORY "${FW_DIR}")
set(FW_BIN_PATH "${FW_DIR}/firmware.bin")
set(FW_ELF_PATH "${FW_DIR}/firmware.elf")
set(FW_MAP_PATH "${FW_DIR}/firmware.map")
set(FW_LST_PATH "${FW_DIR}/firmware.lst")
set(FW_LAYOUT_PATH "${FW_DIR}/firmware_layout.txt")

if(DEFINED INF_ESC_FIRMWARE_IMAGE_LAYOUT AND NOT "${INF_ESC_FIRMWARE_IMAGE_LAYOUT}" STREQUAL "")
  set(_fw_image_layout "${INF_ESC_FIRMWARE_IMAGE_LAYOUT}")
else()
  set(_fw_image_layout "unknown")
endif()
if(DEFINED INF_ESC_FIRMWARE_FLASH_BASE_ADDR AND NOT "${INF_ESC_FIRMWARE_FLASH_BASE_ADDR}" STREQUAL "")
  set(_fw_flash_base "${INF_ESC_FIRMWARE_FLASH_BASE_ADDR}")
else()
  set(_fw_flash_base "unknown")
endif()
if(DEFINED INF_ESC_FIRMWARE_ARTIFACT_ROLE AND NOT "${INF_ESC_FIRMWARE_ARTIFACT_ROLE}" STREQUAL "")
  set(_fw_artifact_role "${INF_ESC_FIRMWARE_ARTIFACT_ROLE}")
else()
  set(_fw_artifact_role "release")
endif()
if(DEFINED INF_ESC_FIRMWARE_RELEASE_FILENAME_TEMPLATE
    AND NOT "${INF_ESC_FIRMWARE_RELEASE_FILENAME_TEMPLATE}" STREQUAL "")
  set(_fw_release_filename_template "${INF_ESC_FIRMWARE_RELEASE_FILENAME_TEMPLATE}")
else()
  set(_fw_release_filename_template "")
endif()
if(DEFINED INF_ESC_FIRMWARE_RELEASE_FILENAME AND NOT "${INF_ESC_FIRMWARE_RELEASE_FILENAME}" STREQUAL "")
  set(_fw_release_filename "${INF_ESC_FIRMWARE_RELEASE_FILENAME}")
else()
  set(_fw_release_filename "")
endif()

file(WRITE "${FW_LAYOUT_PATH}"
  "linker_script=${_linker_script}\n"
  "image_layout=${_fw_image_layout}\n"
  "artifact_role=${_fw_artifact_role}\n"
  "flash_base=${_fw_flash_base}\n"
  "official_release_filename_template=${_fw_release_filename_template}\n"
  "official_release_filename=${_fw_release_filename}\n")

set(_objcopy "${CMAKE_OBJCOPY}")
if(NOT _objcopy)
  find_program(_objcopy arm-none-eabi-objcopy)
endif()
if(NOT _objcopy)
  message(FATAL_ERROR "arm-none-eabi-objcopy not found in PATH")
endif()

add_custom_command(TARGET firmware_elf POST_BUILD
  COMMAND ${_objcopy} -O binary $<TARGET_FILE:firmware_elf> ${FW_BIN_PATH}
  COMMENT "Objcopy -> ${FW_BIN_PATH}"
)

add_custom_command(TARGET firmware_elf POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:firmware_elf> "${FW_ELF_PATH}"
  COMMENT "Copy ELF -> ${FW_ELF_PATH}"
)

if(EMIT_DEBUG_ARTIFACTS)
  set(_objdump "${CMAKE_OBJDUMP}")
  if(NOT _objdump)
    find_program(_objdump arm-none-eabi-objdump)
  endif()
  if(_objdump)
    add_custom_command(TARGET firmware_elf POST_BUILD
      COMMAND ${_objdump} -d $<TARGET_FILE:firmware_elf> > "${FW_LST_PATH}"
      COMMENT "Objdump -> ${FW_LST_PATH}"
    )
  endif()
endif()

message(STATUS "[Infinity-ESC] Firmware output: ${FW_BIN_PATH}")
message(STATUS "[Infinity-ESC] Firmware ELF: ${FW_ELF_PATH}")
message(STATUS "[Infinity-ESC] Firmware layout file: ${FW_LAYOUT_PATH}")

unset(_fw_image_layout)
unset(_fw_artifact_role)
unset(_fw_flash_base)
unset(_fw_release_filename_template)
unset(_fw_release_filename)
