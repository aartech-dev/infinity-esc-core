# Resolve BOARD & family and provide per-board startup/linker for firmware target.
# Exposes: BOARD_FAMILY, BOARD_LINKER_SCRIPT, BOARD_STARTUP_SOURCES

if(NOT BOARD)
  set(BOARD "stm32g431x" CACHE STRING "Target board")
endif()

# -------- Family detection --------
if(BOARD MATCHES "stm32g4")
  set(BOARD_FAMILY "stm32g4")
elseif(BOARD MATCHES "stm32f4")
  set(BOARD_FAMILY "stm32f4")
elseif(BOARD MATCHES "stm32h7")
  set(BOARD_FAMILY "stm32h7")
elseif(BOARD MATCHES "remora_at32f421" OR BOARD MATCHES "at32f421")
  set(BOARD_FAMILY "at32f4x1")
else()
  message(FATAL_ERROR "Unknown BOARD='${BOARD}'")
endif()

# -------- Per-board startup/linker mapping --------
unset(BOARD_LINKER_SCRIPT)
unset(BOARD_STARTUP_SOURCES)

# STM32G4 (example)
if(BOARD STREQUAL "stm32g431x" OR BOARD STREQUAL "stm32g474x")
  set(BOARD_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/boards/stm32g4/linker/stm32g431x_flash.ld")
  set(BOARD_STARTUP_SOURCES
          ${CMAKE_SOURCE_DIR}/boards/stm32g4/startup/system_stm32g4.c
          ${CMAKE_SOURCE_DIR}/boards/stm32g4/startup/startup_stm32g4.c
  )

  # STM32F4 (example)
elseif(BOARD STREQUAL "stm32f405x")
  set(BOARD_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/boards/stm32f4/linker/stm32f405x_flash.ld")
  set(BOARD_STARTUP_SOURCES
          ${CMAKE_SOURCE_DIR}/boards/stm32f4/startup/system_stm32f4.c
          ${CMAKE_SOURCE_DIR}/boards/stm32f4/startup/startup_stm32f4.c
  )

  # STM32H7 (example)
elseif(BOARD STREQUAL "stm32h743x" OR BOARD STREQUAL "stm32h7_m4_dual")
  set(BOARD_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/boards/stm32h7/linker/stm32h743x_flash.ld")
  set(BOARD_STARTUP_SOURCES
          ${CMAKE_SOURCE_DIR}/boards/stm32h7/startup/system_stm32h7.c
          ${CMAKE_SOURCE_DIR}/boards/stm32h7/startup/startup_stm32h7.c
  )

  # Remora / AT32F421
elseif(BOARD STREQUAL "remora_at32f421" OR BOARD STREQUAL "at32f421")
  set(BOARD_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/boards/remora/linker/at32f421_flash.ld")
  set(BOARD_STARTUP_SOURCES
          ${CMAKE_SOURCE_DIR}/boards/remora/startup/system_at32f421.c
          ${CMAKE_SOURCE_DIR}/boards/remora/startup/startup_at32f421.c
  )
endif()

# Expose to parent scopes
set(BOARD_FAMILY "${BOARD_FAMILY}" PARENT_SCOPE)
set(BOARD_LINKER_SCRIPT "${BOARD_LINKER_SCRIPT}" PARENT_SCOPE)
set(BOARD_STARTUP_SOURCES "${BOARD_STARTUP_SOURCES}" PARENT_SCOPE)
