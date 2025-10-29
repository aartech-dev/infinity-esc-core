# cmake/Boards.cmake
# Centralized board & family selection for Infinity-ESC builds.
# Exposes to parent scope:
#   BOARD_FAMILY
#   BOARD_STARTUP_SOURCES
#   BOARD_LINKER_SCRIPT
#   BOARD_COMPILE_DEFS

if(NOT BOARD)
  # Reasonable default for local host builds
  set(BOARD "stm32g431x" CACHE STRING "Target board (e.g. stm32g431x, remora_v1, remora_v2)" FORCE)
endif()

# -------------------------
# Family detection
# -------------------------
if(BOARD MATCHES "^stm32g4")
  set(BOARD_FAMILY "stm32g4")
elseif(BOARD MATCHES "^stm32f4")
  set(BOARD_FAMILY "stm32f4")
elseif(BOARD MATCHES "^stm32h7")
  set(BOARD_FAMILY "stm32h7")
elseif(BOARD STREQUAL "remora_v1" OR BOARD STREQUAL "remora_v2")
  set(BOARD_FAMILY "at32f421")
else()
  message(FATAL_ERROR "Unknown BOARD='${BOARD}'. Supported: stm32g431x, stm32f405x, stm32h7_m4_dual, remora_v1, remora_v2")
endif()

# Reset outputs
unset(BOARD_LINKER_SCRIPT)
unset(BOARD_STARTUP_SOURCES)
unset(BOARD_COMPILE_DEFS)

# -------------------------
# Per-board mapping
# -------------------------

# --- STM32G4 example (adjust paths if/when you add real files) ---
if(BOARD STREQUAL "stm32g431x")
  set(BOARD_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/boards/stm32g4/linker/stm32g431x_flash.ld")
  set(BOARD_STARTUP_SOURCES
          ${CMAKE_SOURCE_DIR}/boards/stm32g4/startup/system_stm32g4.c
          ${CMAKE_SOURCE_DIR}/boards/stm32g4/startup/startup_stm32g4.c
  )
  list(APPEND BOARD_COMPILE_DEFS ESC_MCU_STM32G4)

  # --- STM32F4 example ---
elseif(BOARD STREQUAL "stm32f405x")
  set(BOARD_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/boards/stm32f4/linker/stm32f405x_flash.ld")
  set(BOARD_STARTUP_SOURCES
          ${CMAKE_SOURCE_DIR}/boards/stm32f4/startup/system_stm32f4.c
          ${CMAKE_SOURCE_DIR}/boards/stm32f4/startup/startup_stm32f4.c
  )
  list(APPEND BOARD_COMPILE_DEFS ESC_MCU_STM32F4)

  # --- STM32H7 example ---
elseif(BOARD STREQUAL "stm32h7_m4_dual")
  set(BOARD_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/boards/stm32h7/linker/stm32h7_m4_flash.ld")
  set(BOARD_STARTUP_SOURCES
          ${CMAKE_SOURCE_DIR}/boards/stm32h7/startup/system_stm32h7.c
          ${CMAKE_SOURCE_DIR}/boards/stm32h7/startup/startup_stm32h7.c
  )
  list(APPEND BOARD_COMPILE_DEFS ESC_MCU_STM32H7)

  # --- Remora v1 (AT32F421) ---
elseif(BOARD STREQUAL "remora_v1")
  set(BOARD_LINKER_SCRIPT
          ${CMAKE_SOURCE_DIR}/boards/mcu/at32f421/firmware/linker/at32f421_flash.ld)
  set(BOARD_STARTUP_SOURCES
          ${CMAKE_SOURCE_DIR}/boards/mcu/at32f421/firmware/startup/startup_at32f421.c
          ${CMAKE_SOURCE_DIR}/boards/mcu/at32f421/firmware/startup/system_at32f421.c
  )
  list(APPEND BOARD_COMPILE_DEFS
          ESC_MCU_AT32F421
          ESC_BOARD_REMORA_V1
  )

  # --- Remora v2 (AT32F421, different pin map) ---
elseif(BOARD STREQUAL "remora_v2")
  set(BOARD_LINKER_SCRIPT
          ${CMAKE_SOURCE_DIR}/boards/mcu/at32f421/firmware/linker/at32f421_flash.ld)
  set(BOARD_STARTUP_SOURCES
          ${CMAKE_SOURCE_DIR}/boards/mcu/at32f421/firmware/startup/startup_at32f421.c
          ${CMAKE_SOURCE_DIR}/boards/mcu/at32f421/firmware/startup/system_at32f421.c
  )
  list(APPEND BOARD_COMPILE_DEFS
          ESC_MCU_AT32F421
          ESC_BOARD_REMORA_V2
  )
endif()

# Export to parent scope
set(BOARD_FAMILY "${BOARD_FAMILY}" PARENT_SCOPE)
set(BOARD_LINKER_SCRIPT "${BOARD_LINKER_SCRIPT}" PARENT_SCOPE)
set(BOARD_STARTUP_SOURCES "${BOARD_STARTUP_SOURCES}" PARENT_SCOPE)
set(BOARD_COMPILE_DEFS "${BOARD_COMPILE_DEFS}" PARENT_SCOPE)
