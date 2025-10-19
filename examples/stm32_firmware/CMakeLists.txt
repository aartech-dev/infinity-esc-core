cmake_minimum_required(VERSION 3.16)
project(example_stm32 LANGUAGES C CXX)

# ------------------------------------------------------------
# Example (host) firmware executable
# ------------------------------------------------------------
add_executable(example_stm32
        main.cpp
        platform_config.hpp
        uart_adapter.cpp
        uart_adapter.hpp
)

# Inherit public include dirs from the core; add this example dir and boards/
target_include_directories(example_stm32 PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/boards
        $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
)

# Link the core library (brings in control, safety, HAL, telemetry, etc.)
target_link_libraries(example_stm32 PRIVATE infinity_esc_core)

# Match language standard
set_target_properties(example_stm32 PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED YES
)

# Propagate compile definitions from the core (e.g., ESC_TARGET_STM32G4/AT32F4X1)
get_target_property(_core_defs infinity_esc_core COMPILE_DEFINITIONS)
if(_core_defs)
  target_compile_definitions(example_stm32 PRIVATE ${_core_defs})
endif()

# Output name includes BOARD if provided
set(_EXAMPLE_OUT "example_stm32")
if(DEFINED BOARD)
  string(REPLACE " " "_" _BOARD_SAFE "${BOARD}")
  set(_EXAMPLE_OUT "example_stm32_${_BOARD_SAFE}")
endif()
set_target_properties(example_stm32 PROPERTIES OUTPUT_NAME "${_EXAMPLE_OUT}")

# Place example binary under a predictable subfolder in the build tree
set_target_properties(example_stm32 PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
)

# Optional install of the host example
install(TARGETS example_stm32
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# ------------------------------------------------------------
# Optional embedded build (MCU ELF) — OFF by default
# ------------------------------------------------------------
option(INFINITY_BUILD_MCU "Build embedded STM32/AT32 firmware target" OFF)

if(INFINITY_BUILD_MCU)
  message(STATUS "Embedded firmware build enabled (INFINITY_BUILD_MCU=ON)")

  # Resolve board family, startup, and linker (maps BOARD -> startup/linker paths)
  include(${CMAKE_SOURCE_DIR}/cmake/Boards.cmake)

  add_executable(firmware_stm32
          main.cpp
          platform_config.hpp
          uart_adapter.cpp
          uart_adapter.hpp
          ${BOARD_STARTUP_SOURCES}
  )

  target_include_directories(firmware_stm32 PRIVATE
          ${CMAKE_SOURCE_DIR}/include
          ${CMAKE_CURRENT_SOURCE_DIR}
          ${CMAKE_SOURCE_DIR}/boards
          $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
  )

  target_link_libraries(firmware_stm32 PRIVATE infinity_esc_core)

  set_target_properties(firmware_stm32 PROPERTIES
          CXX_STANDARD 20
          CXX_STANDARD_REQUIRED YES
  )

  # Propagate compile definitions (BOARD/ESC_TARGET_* etc.) to firmware target
  get_target_property(_core_defs2 infinity_esc_core COMPILE_DEFINITIONS)
  if(_core_defs2)
    target_compile_definitions(firmware_stm32 PRIVATE ${_core_defs2})
  endif()

  # Linker script if provided by Boards.cmake (required for MCU build)
  if(BOARD_LINKER_SCRIPT)
    target_link_options(firmware_stm32 PRIVATE "-T${BOARD_LINKER_SCRIPT}")
  else()
    message(FATAL_ERROR "No BOARD_LINKER_SCRIPT set for BOARD='${BOARD}' – check cmake/Boards.cmake and boards/<family>/linker/")
  endif()

  # Output name includes BOARD if provided
  set(_FW_OUT "firmware_stm32")
  if(DEFINED BOARD)
    string(REPLACE " " "_" _BOARD_SAFE2 "${BOARD}")
    set(_FW_OUT "firmware_stm32_${_BOARD_SAFE2}")
  endif()
  set_target_properties(firmware_stm32 PROPERTIES OUTPUT_NAME "${_FW_OUT}")

  # Place firmware outputs under examples as well
  set_target_properties(firmware_stm32 PROPERTIES
          RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
          ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
          LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
  )

  # Post-build .bin (uses objcopy if available)
  # Tries both GNU triplet name and generic 'objcopy' to support different toolchains
  find_program(OBJCOPY arm-none-eabi-objcopy)
  if(NOT OBJCOPY)
    find_program(OBJCOPY objcopy)
  endif()

  if(OBJCOPY)
    add_custom_command(TARGET firmware_stm32 POST_BUILD
            COMMAND ${OBJCOPY} -O binary
            $<TARGET_FILE:firmware_stm32>
            $<TARGET_FILE_DIR:firmware_stm32>/$<TARGET_FILE_BASE_NAME:firmware_stm32>.bin
            COMMENT "Generating firmware binary (.bin) with objcopy"
            VERBATIM
    )
  else()
    message(WARNING "objcopy not found — .bin artifact will not be generated")
  endif()

  # Optional install of the embedded firmware ELF/BIN
  install(TARGETS firmware_stm32
          RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  )
  if(OBJCOPY)
    install(FILES
            $<TARGET_FILE_DIR:firmware_stm32>/$<TARGET_FILE_BASE_NAME:firmware_stm32>.bin
            DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
  endif()
endif()
