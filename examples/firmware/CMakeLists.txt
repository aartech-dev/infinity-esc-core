# Bare-metal firmware example for Core.
# All comments are in English.
#
# [placeholder-version: CMakeLists.txt v8]

cmake_minimum_required(VERSION 3.27)

project(inf_esc_firmware_example
        LANGUAGES C CXX
)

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
set(INF_ESC_CORE_SENSORS_BACKEND "observer" CACHE STRING "Motor sensors backend (hall|observer|observer_libm|observer_stub)")
set(INF_ESC_CORE_BOARD_BACKEND "platform" CACHE STRING "Board backend (platform|host_stub)")
set(INF_ESC_CORE_STARTUP_SENSORLESS ON CACHE BOOL "Enable sensorless startup module (Core)")

if(NOT DEFINED CORE_BUILD_BOOTLOADER_ARTIFACTS)
  set(CORE_BUILD_BOOTLOADER_ARTIFACTS OFF)
endif()
if(NOT DEFINED CORE_BUILD_FIRMWARE_ARTIFACTS)
  set(CORE_BUILD_FIRMWARE_ARTIFACTS ON)
endif()
if(NOT CORE_BUILD_BOOTLOADER_ARTIFACTS AND NOT CORE_BUILD_FIRMWARE_ARTIFACTS)
  message(FATAL_ERROR "Core firmware example needs one of CORE_BUILD_BOOTLOADER_ARTIFACTS or CORE_BUILD_FIRMWARE_ARTIFACTS enabled.")
endif()

set(INF_ESC_FIRMWARE_STARTUP_SOURCES "" CACHE STRING "Firmware startup sources list")
set(INF_ESC_FIRMWARE_LINKER_SCRIPT "" CACHE FILEPATH "Firmware linker script path")

set(INF_ESC_FIRMWARE_VARIANTS "" CACHE STRING
  "Firmware image variants to build (for example release,recovery). Defaults to a route-compatible single variant.")
if(NOT DEFINED INF_ESC_FIRMWARE_VARIANTS OR "${INF_ESC_FIRMWARE_VARIANTS}" STREQUAL "")
  set(_inf_esc_default_variants "")
  if(CORE_BUILD_BOOTLOADER_ARTIFACTS AND CORE_BUILD_FIRMWARE_ARTIFACTS)
    if(DEFINED INF_ESC_FIRMWARE_ARTIFACT_ROLE AND NOT "${INF_ESC_FIRMWARE_ARTIFACT_ROLE}" STREQUAL "")
      set(_inf_esc_default_variants "bootloader,${INF_ESC_FIRMWARE_ARTIFACT_ROLE}")
    else()
      set(_inf_esc_default_variants "bootloader,release")
    endif()
  elseif(CORE_BUILD_BOOTLOADER_ARTIFACTS)
    set(_inf_esc_default_variants "bootloader")
  else()
    set(_inf_esc_default_variants "${INF_ESC_FIRMWARE_ARTIFACT_ROLE}")
  endif()
  if(_inf_esc_default_variants STREQUAL "")
    set(_inf_esc_default_variants "release")
  endif()
  set(INF_ESC_FIRMWARE_VARIANTS "${_inf_esc_default_variants}"
    CACHE STRING "Firmware image variants to build (for example release,recovery)." FORCE)
  unset(_inf_esc_default_variants)
endif()
set(_inf_esc_firmware_variants "${INF_ESC_FIRMWARE_VARIANTS}")
if(NOT DEFINED _inf_esc_firmware_variants OR "${_inf_esc_firmware_variants}" STREQUAL "")
  set(_inf_esc_firmware_variants "release")
endif()
string(REPLACE "," ";" _inf_esc_firmware_variants "${_inf_esc_firmware_variants}")
list(REMOVE_DUPLICATES _inf_esc_firmware_variants)
if(NOT _inf_esc_firmware_variants)
  message(FATAL_ERROR "No firmware artifact variants selected.")
endif()

set(_remora_supported_roles "release" "recovery" "factory" "bootloader")
foreach(_inf_esc_firmware_variant IN LISTS _inf_esc_firmware_variants)
  if(NOT _inf_esc_firmware_variant IN_LIST _remora_supported_roles)
    message(FATAL_ERROR "Unsupported firmware artifact variant '${_inf_esc_firmware_variant}'.")
  endif()
  if(_inf_esc_firmware_variant STREQUAL "bootloader" AND NOT CORE_BUILD_BOOTLOADER_ARTIFACTS)
    message(FATAL_ERROR
      "Cannot build firmware variant '${_inf_esc_firmware_variant}' because CORE_BUILD_BOOTLOADER_ARTIFACTS is OFF.")
  endif()
  if(NOT _inf_esc_firmware_variant STREQUAL "bootloader" AND NOT CORE_BUILD_FIRMWARE_ARTIFACTS)
    message(FATAL_ERROR
      "Cannot build firmware variant '${_inf_esc_firmware_variant}' because CORE_BUILD_FIRMWARE_ARTIFACTS is OFF.")
  endif()
endforeach()

set(_inf_esc_firmware_primary_variant "${_inf_esc_firmware_variants}")
list(GET _inf_esc_firmware_variants 0 _inf_esc_firmware_primary_variant)
if("release" IN_LIST _inf_esc_firmware_variants)
  set(_inf_esc_firmware_primary_variant "release")
endif()
list(LENGTH _inf_esc_firmware_variants _inf_esc_firmware_variant_count)
if(_inf_esc_firmware_variant_count GREATER 1)
  set(_inf_esc_firmware_multi ON)
else()
  set(_inf_esc_firmware_multi OFF)
endif()

set(_startup_sources "")
if(INF_ESC_FIRMWARE_STARTUP_SOURCES AND NOT "${INF_ESC_FIRMWARE_STARTUP_SOURCES}" STREQUAL "")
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

set(_inf_esc_firmware_targets "")

function(_inf_esc_firmware_variant_output_prefix
    role
    primary_variant
    multi_variant
    out_prefix)
  if(role STREQUAL "bootloader")
    set(_prefix "bootloader")
  elseif(role STREQUAL "release")
    set(_prefix "firmware")
  else()
    set(_prefix "firmware_${role}")
  endif()
  set(${out_prefix} "${_prefix}" PARENT_SCOPE)
endfunction()

function(_inf_esc_firmware_variant_config role out_layout out_linker out_flash out_release_template out_release_name out_image_layout)
  set(_artifact_layout "${INF_ESC_FIRMWARE_IMAGE_LAYOUT}")
  if(DEFINED INF_ESC_FIRMWARE_IMAGE_LAYOUT AND NOT "${INF_ESC_FIRMWARE_IMAGE_LAYOUT}" STREQUAL "")
    set(_artifact_layout "${INF_ESC_FIRMWARE_IMAGE_LAYOUT}")
  endif()
  set(_artifact_linker "${INF_ESC_FIRMWARE_LINKER_SCRIPT}")
  set(_artifact_flash "${INF_ESC_FIRMWARE_FLASH_BASE_ADDR}")
  set(_artifact_template "")
  set(_artifact_name "")
  set(_artifact_role "${INF_ESC_FIRMWARE_ARTIFACT_ROLE}")
  if(role STREQUAL "bootloader")
    set(_artifact_role "bootloader")
  elseif(role STREQUAL "factory")
    set(_artifact_role "factory")
  else()
    set(_artifact_role "${INF_ESC_FIRMWARE_ARTIFACT_ROLE}")
  endif()
  if(NOT _artifact_linker AND DEFINED _linker_script AND EXISTS "${_linker_script}")
    set(_artifact_linker "${_linker_script}")
  endif()

  if(role STREQUAL "bootloader")
    if(DEFINED INF_ESC_BOOTLOADER_IMAGE_LAYOUT AND NOT "${INF_ESC_BOOTLOADER_IMAGE_LAYOUT}" STREQUAL "")
      set(_artifact_layout "${INF_ESC_BOOTLOADER_IMAGE_LAYOUT}")
    else()
      set(_artifact_layout "flash")
    endif()
    if(DEFINED INF_ESC_BOOTLOADER_LINKER_SCRIPT AND NOT "${INF_ESC_BOOTLOADER_LINKER_SCRIPT}" STREQUAL "")
      set(_artifact_linker "${INF_ESC_BOOTLOADER_LINKER_SCRIPT}")
    elseif(DEFINED REMORA_BOOTLOADER_LINKER_SCRIPT AND NOT "${REMORA_BOOTLOADER_LINKER_SCRIPT}" STREQUAL "")
      set(_artifact_linker "${REMORA_BOOTLOADER_LINKER_SCRIPT}")
    elseif(DEFINED REMORA_LINKER_FLASH AND EXISTS "${REMORA_LINKER_FLASH}")
      set(_artifact_linker "${REMORA_LINKER_FLASH}")
    elseif(DEFINED REMORA_MCU_LINKER_FLASH AND EXISTS "${REMORA_MCU_LINKER_FLASH}")
      set(_artifact_linker "${REMORA_MCU_LINKER_FLASH}")
    endif()
    if(DEFINED INF_ESC_BOOTLOADER_FLASH_BASE_ADDR AND NOT "${INF_ESC_BOOTLOADER_FLASH_BASE_ADDR}" STREQUAL "")
      set(_artifact_flash "${INF_ESC_BOOTLOADER_FLASH_BASE_ADDR}")
    elseif(DEFINED INF_ESC_BOOT_BOOT_BASE AND NOT "${INF_ESC_BOOT_BOOT_BASE}" STREQUAL "")
      set(_artifact_flash "${INF_ESC_BOOT_BOOT_BASE}")
    elseif(DEFINED REMORA_BOOT_ADDR AND NOT "${REMORA_BOOT_ADDR}" STREQUAL "")
      set(_artifact_flash "${REMORA_BOOT_ADDR}")
    endif()
    if(DEFINED INF_ESC_BOOTLOADER_ARTIFACT_ROLE AND NOT "${INF_ESC_BOOTLOADER_ARTIFACT_ROLE}" STREQUAL "")
      set(_artifact_role "${INF_ESC_BOOTLOADER_ARTIFACT_ROLE}")
    endif()
    if(DEFINED INF_ESC_BOOTLOADER_FILENAME_TEMPLATE)
      set(_artifact_template "${INF_ESC_BOOTLOADER_FILENAME_TEMPLATE}")
    endif()
    if(DEFINED INF_ESC_BOOTLOADER_FILENAME)
      set(_artifact_name "${INF_ESC_BOOTLOADER_FILENAME}")
    endif()
  elseif(role STREQUAL "release")
    set(_artifact_role "release")
    if(DEFINED REMORA_FIRMWARE_VARIANT_RELEASE_IMAGE_LAYOUT AND NOT "${REMORA_FIRMWARE_VARIANT_RELEASE_IMAGE_LAYOUT}" STREQUAL "")
      set(_artifact_layout "${REMORA_FIRMWARE_VARIANT_RELEASE_IMAGE_LAYOUT}")
    endif()
    if(DEFINED REMORA_FIRMWARE_VARIANT_RELEASE_LINKER_SCRIPT AND NOT "${REMORA_FIRMWARE_VARIANT_RELEASE_LINKER_SCRIPT}" STREQUAL "")
      set(_artifact_linker "${REMORA_FIRMWARE_VARIANT_RELEASE_LINKER_SCRIPT}")
    endif()
    if(DEFINED REMORA_FIRMWARE_VARIANT_RELEASE_FLASH_BASE_ADDR AND NOT "${REMORA_FIRMWARE_VARIANT_RELEASE_FLASH_BASE_ADDR}" STREQUAL "")
      set(_artifact_flash "${REMORA_FIRMWARE_VARIANT_RELEASE_FLASH_BASE_ADDR}")
    endif()
    if(DEFINED REMORA_FIRMWARE_VARIANT_RELEASE_ARTIFACT_ROLE AND NOT "${REMORA_FIRMWARE_VARIANT_RELEASE_ARTIFACT_ROLE}" STREQUAL "")
      set(_artifact_role "${REMORA_FIRMWARE_VARIANT_RELEASE_ARTIFACT_ROLE}")
    endif()
    if(DEFINED INF_ESC_FIRMWARE_RELEASE_FILENAME_TEMPLATE)
      set(_artifact_template "${INF_ESC_FIRMWARE_RELEASE_FILENAME_TEMPLATE}")
    endif()
    if(DEFINED INF_ESC_FIRMWARE_RELEASE_FILENAME)
      set(_artifact_name "${INF_ESC_FIRMWARE_RELEASE_FILENAME}")
    endif()
  elseif(role STREQUAL "recovery")
    if(DEFINED REMORA_FIRMWARE_VARIANT_RECOVERY_IMAGE_LAYOUT AND NOT "${REMORA_FIRMWARE_VARIANT_RECOVERY_IMAGE_LAYOUT}" STREQUAL "")
      set(_artifact_layout "${REMORA_FIRMWARE_VARIANT_RECOVERY_IMAGE_LAYOUT}")
    endif()
    if(DEFINED REMORA_FIRMWARE_VARIANT_RECOVERY_LINKER_SCRIPT AND NOT "${REMORA_FIRMWARE_VARIANT_RECOVERY_LINKER_SCRIPT}" STREQUAL "")
      set(_artifact_linker "${REMORA_FIRMWARE_VARIANT_RECOVERY_LINKER_SCRIPT}")
    endif()
    if(DEFINED REMORA_FIRMWARE_VARIANT_RECOVERY_FLASH_BASE_ADDR AND NOT "${REMORA_FIRMWARE_VARIANT_RECOVERY_FLASH_BASE_ADDR}" STREQUAL "")
      set(_artifact_flash "${REMORA_FIRMWARE_VARIANT_RECOVERY_FLASH_BASE_ADDR}")
    endif()
    if(DEFINED REMORA_FIRMWARE_VARIANT_RECOVERY_ARTIFACT_ROLE AND NOT "${REMORA_FIRMWARE_VARIANT_RECOVERY_ARTIFACT_ROLE}" STREQUAL "")
      set(_artifact_role "${REMORA_FIRMWARE_VARIANT_RECOVERY_ARTIFACT_ROLE}")
    endif()
    set(_artifact_template "")
    set(_artifact_name "")
  endif()

  if(NOT DEFINED _artifact_linker OR "${_artifact_linker}" STREQUAL "" OR NOT EXISTS "${_artifact_linker}")
    message(FATAL_ERROR "Firmware artifact variant '${role}' missing linker script.")
  endif()

  if(role STREQUAL "bootloader")
    if(NOT DEFINED _artifact_linker OR "${_artifact_linker}" STREQUAL "")
      message(FATAL_ERROR "No linker script for bootloader variant. Set INF_ESC_BOOTLOADER_LINKER_SCRIPT.")
    endif()
    if(NOT DEFINED _artifact_flash OR "${_artifact_flash}" STREQUAL "")
      message(FATAL_ERROR "No flash base for bootloader variant. Set INF_ESC_BOOTLOADER_FLASH_BASE_ADDR, INF_ESC_BOOT_BOOT_BASE, or REMORA_BOOT_ADDR.")
    endif()
  endif()

  set(${out_layout} "${_artifact_layout}" PARENT_SCOPE)
  set(${out_linker} "${_artifact_linker}" PARENT_SCOPE)
  set(${out_flash} "${_artifact_flash}" PARENT_SCOPE)
  set(${out_release_template} "${_artifact_template}" PARENT_SCOPE)
  set(${out_release_name} "${_artifact_name}" PARENT_SCOPE)
  set(${out_image_layout} "${_artifact_layout}" PARENT_SCOPE)
endfunction()

set(FW_DIR "${CMAKE_BINARY_DIR}/examples/firmware")
file(MAKE_DIRECTORY "${FW_DIR}")

function(_inf_esc_add_firmware_variant role)
  _inf_esc_firmware_variant_config(
    "${role}"
    _role_image_layout
    _role_linker_script
    _role_flash_base
    _role_release_filename_template
    _role_release_filename
    _role_artifact_role
  )

  _inf_esc_firmware_variant_output_prefix("${role}" "${_inf_esc_firmware_primary_variant}" "${_inf_esc_firmware_multi}" _role_prefix)

  set(_binary_name "${_role_prefix}.elf")
  set(_bin_name "${_role_prefix}.bin")
  set(_map_name "${_role_prefix}.map")
  set(_lst_name "${_role_prefix}.lst")
  set(_layout_name "${_role_prefix}_layout.txt")

  set(_bin_path "${FW_DIR}/${_bin_name}")
  set(_elf_path "${FW_DIR}/${_binary_name}")
  set(_map_path "${FW_DIR}/${_map_name}")
  set(_lst_path "${FW_DIR}/${_lst_name}")
  set(_layout_path "${FW_DIR}/${_layout_name}")

  add_executable("firmware_${role}_elf" ${FW_SOURCES})
  set(_variant_target "firmware_${role}_elf")
  target_link_libraries("${_variant_target}" PRIVATE inf_esc_core)
  if(NOT MSVC)
    target_link_libraries("${_variant_target}" PRIVATE m)
  endif()
  target_compile_options("${_variant_target}" PRIVATE
    -Os -ffunction-sections -fdata-sections)

  target_compile_definitions("${_variant_target}" PRIVATE
    INF_ESC_CORE_ENABLE_ADC_OUTPUT_PIPELINE=0
    INF_ESC_CORE_ENABLE_SAFETY=1)
  if(role STREQUAL "bootloader" OR role STREQUAL "recovery" OR role STREQUAL "factory")
    target_compile_definitions("${_variant_target}" PRIVATE INF_ESC_BOOTLOADER_RUNTIME=1)
  endif()

  target_link_options("${_variant_target}" PRIVATE
    -Wl,--gc-sections
    -Wl,--as-needed
    -nostartfiles
    -specs=nosys.specs
    -specs=sync-none.specs
    "-Wl,-Map,${_map_path}"
    "-T${_role_linker_script}"
  )

  if(NOT _role_image_layout)
    set(_role_image_layout "${INF_ESC_FIRMWARE_IMAGE_LAYOUT}")
  endif()

  if(NOT _role_flash_base)
    set(_role_flash_base "${INF_ESC_FIRMWARE_FLASH_BASE_ADDR}")
  endif()
  if(NOT DEFINED _role_artifact_role OR "${_role_artifact_role}" STREQUAL "")
    if(role STREQUAL "bootloader")
      set(_role_artifact_role "bootloader")
    elseif(role STREQUAL "release")
      set(_role_artifact_role "release")
    elseif(role STREQUAL "recovery")
      set(_role_artifact_role "recovery")
    elseif(role STREQUAL "factory")
      set(_role_artifact_role "factory")
    else()
      set(_role_artifact_role "${role}")
    endif()
  endif()

  file(WRITE "${_layout_path}"
    "linker_script=${_role_linker_script}\n"
    "image_layout=${_role_image_layout}\n"
    "artifact_role=${_role_artifact_role}\n"
    "flash_base=${_role_flash_base}\n"
    "official_release_filename_template=${_role_release_filename_template}\n"
    "official_release_filename=${_role_release_filename}\n")

  set(_objcopy "${CMAKE_OBJCOPY}")
  if(NOT _objcopy)
    find_program(_objcopy arm-none-eabi-objcopy)
  endif()
  if(NOT _objcopy)
    message(FATAL_ERROR "arm-none-eabi-objcopy not found in PATH")
  endif()
  add_custom_command(TARGET "${_variant_target}" POST_BUILD
    COMMAND ${_objcopy} -O binary $<TARGET_FILE:${_variant_target}> "${_bin_path}"
    COMMENT "Objcopy -> ${_bin_path}"
  )
  add_custom_command(TARGET "${_variant_target}" POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${_variant_target}> "${_elf_path}"
    COMMENT "Copy ELF -> ${_elf_path}"
  )

  if(EMIT_DEBUG_ARTIFACTS)
    set(_objdump "${CMAKE_OBJDUMP}")
    if(NOT _objdump)
      find_program(_objdump arm-none-eabi-objdump)
    endif()
    if(_objdump)
      add_custom_command(TARGET "${_variant_target}" POST_BUILD
        COMMAND ${_objdump} -d $<TARGET_FILE:${_variant_target}> > "${_lst_path}"
        COMMENT "Objdump -> ${_lst_path}"
      )
    endif()
  endif()

  set(_inf_esc_firmware_targets ${_inf_esc_firmware_targets} "${_variant_target}" PARENT_SCOPE)

  message(STATUS "Firmware artifact variant: ${role}")
  message(STATUS "  target: ${_variant_target}")
  message(STATUS "  link-script: ${_role_linker_script}")
  message(STATUS "  flash base: ${_role_flash_base}")
  message(STATUS "  image layout: ${_role_image_layout}")
  message(STATUS "  artifact role: ${_role_artifact_role}")
  message(STATUS "  bin: ${_bin_path}")
  message(STATUS "  layout: ${_layout_path}")
endfunction()

foreach(_inf_esc_firmware_variant IN LISTS _inf_esc_firmware_variants)
  _inf_esc_add_firmware_variant("${_inf_esc_firmware_variant}")
endforeach()

if(_inf_esc_firmware_targets)
  add_custom_target(firmware_elf DEPENDS ${_inf_esc_firmware_targets})
endif()
