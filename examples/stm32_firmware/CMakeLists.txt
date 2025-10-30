cmake_minimum_required(VERSION 3.20)
project(example_stm32 LANGUAGES C CXX)

# ----------------------------- Common -----------------------------
# Shared include list and a tiny helper to forward core compile defs.
set(_EX_INC
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/boards
        $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
)

function(_forward_core_defs tgt)
  get_target_property(_defs infinity_esc_core COMPILE_DEFINITIONS)
  if(_defs)
    target_compile_definitions(${tgt} PRIVATE ${_defs})
  endif()
endfunction()

# Resolve a friendly alias from core ESC_BOARD input for summary names
set(_ESC_BOARD_ALIAS "${ESC_BOARD}")
if(ESC_BOARD STREQUAL "remora_v1")
  set(_ESC_BOARD_ALIAS "remora_v10")
elseif(ESC_BOARD STREQUAL "remora_v2")
  set(_ESC_BOARD_ALIAS "remora_v12")
endif()

# Compute a short variant label for banner (v10/v12/unknown)
set(_REMORA_VARIANT "unknown")
if(_ESC_BOARD_ALIAS STREQUAL "remora_v10")
  set(_REMORA_VARIANT "v10")
elseif(_ESC_BOARD_ALIAS STREQUAL "remora_v12")
  set(_REMORA_VARIANT "v12")
endif()

# ----------------------------- Host example -----------------------------
add_executable(example_stm32
        main.cpp
        platform_config.hpp
        uart_adapter.cpp
        uart_adapter.hpp
)

target_include_directories(example_stm32 PRIVATE ${_EX_INC})
target_link_libraries(example_stm32 PRIVATE infinity_esc_core)
set_target_properties(example_stm32 PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES)
_forward_core_defs(example_stm32)

# Nice output name and folder (use the friendly alias, not BOARD)
set(_EXE_NAME "example_stm32_${_ESC_BOARD_ALIAS}")
set_target_properties(example_stm32 PROPERTIES
        OUTPUT_NAME "${_EXE_NAME}"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
)

install(TARGETS example_stm32 RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# ----------------------------- Embedded firmware (optional) -----------------------------
option(INFINITY_BUILD_MCU "Build embedded STM32/AT32 firmware target" OFF)
if(INFINITY_BUILD_MCU)
  include(${CMAKE_SOURCE_DIR}/cmake/Boards.cmake)

  add_executable(firmware_stm32
          main.cpp
          platform_config.hpp
          uart_adapter.cpp
          uart_adapter.hpp
          ${BOARD_STARTUP_SOURCES}
  )

  target_include_directories(firmware_stm32 PRIVATE ${_EX_INC})
  target_link_libraries(firmware_stm32 PRIVATE infinity_esc_core)
  set_target_properties(firmware_stm32 PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES)

  # Forward core + per-board compile definitions
  _forward_core_defs(firmware_stm32)
  if(BOARD_COMPILE_DEFS)
    target_compile_definitions(firmware_stm32 PRIVATE ${BOARD_COMPILE_DEFS})
  endif()

  # Linker script and libc specs
  if(NOT BOARD_LINKER_SCRIPT)
    message(FATAL_ERROR "No BOARD_LINKER_SCRIPT for firmware build (set -DBOARD=remora_at32f421)")
  endif()
  target_link_options(firmware_stm32 PRIVATE
          "-T${BOARD_LINKER_SCRIPT}" --specs=nano.specs --specs=nosys.specs
  )

  # Output name & dirs (alias-aware)
  set(_FW_NAME "firmware_stm32_${BOARD}_${_ESC_BOARD_ALIAS}")
  set_target_properties(firmware_stm32 PROPERTIES
          OUTPUT_NAME "${_FW_NAME}"
          RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
          ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
          LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
  )

  # Generate .bin if objcopy exists
  find_program(OBJCOPY arm-none-eabi-objcopy)
  if(NOT OBJCOPY)
    find_program(OBJCOPY objcopy)
  endif()
  if(OBJCOPY)
    add_custom_command(TARGET firmware_stm32 POST_BUILD
            COMMAND ${OBJCOPY} -O binary
            $<TARGET_FILE:firmware_stm32>
            $<TARGET_FILE_DIR:firmware_stm32>/$<TARGET_FILE_BASE_NAME:firmware_stm32>.bin
            COMMENT "Generating firmware binary (.bin)"
            VERBATIM
    )
  else()
    message(WARNING "objcopy not found — .bin will not be generated")
  endif()

  install(TARGETS firmware_stm32 RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  if(OBJCOPY)
    install(FILES
            $<TARGET_FILE_DIR:firmware_stm32>/$<TARGET_FILE_BASE_NAME:firmware_stm32>.bin
            DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
  endif()
endif()

# ----------------------------- Summary banner -----------------------------
message(STATUS "------------------------------------------------------------")
message(STATUS "Infinity ESC Example Build Summary")
message(STATUS "  MCU (core)              : ${ESC_MCU}")
message(STATUS "  Board alias (core)      : ${_ESC_BOARD_ALIAS}")
message(STATUS "  Remora variant (alias)  : ${_REMORA_VARIANT}")
if(INFINITY_BUILD_MCU)
  message(STATUS "  Embedded BOARD (firm)   : ${BOARD}")
  message(STATUS "  Linker script (firm)    : ${BOARD_LINKER_SCRIPT}")
else()
  message(STATUS "  Embedded firmware       : OFF (enable with -DINFINITY_BUILD_MCU=ON)")
endif()
message(STATUS "  Host example output     : ${CMAKE_BINARY_DIR}/examples/${_EXE_NAME}${CMAKE_EXECUTABLE_SUFFIX}")
message(STATUS "------------------------------------------------------------")
