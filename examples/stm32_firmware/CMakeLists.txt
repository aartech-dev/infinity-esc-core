cmake_minimum_required(VERSION 3.16)
project(example_stm32 LANGUAGES C CXX)

# ------------------------------------------------------------
# Example (host) firmware executable
# ------------------------------------------------------------
add_executable(example_stm32
        main.cpp
        platform_config.hpp
)

target_include_directories(example_stm32 PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
        $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
)

target_link_libraries(example_stm32 PRIVATE infinity_esc_core)

set_target_properties(example_stm32 PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED YES
)

set(_EXAMPLE_OUT "example_stm32")
if(DEFINED BOARD)
  string(REPLACE " " "_" _BOARD_SAFE "${BOARD}")
  set(_EXAMPLE_OUT "example_stm32_${_BOARD_SAFE}")
endif()
set_target_properties(example_stm32 PROPERTIES OUTPUT_NAME "${_EXAMPLE_OUT}")

# ------------------------------------------------------------
# Optional embedded build (MCU ELF) — OFF by default
# ------------------------------------------------------------
option(INFINITY_BUILD_MCU "Build embedded STM32 firmware target" OFF)

if(INFINITY_BUILD_MCU)
  message(STATUS "Embedded firmware build enabled (INFINITY_BUILD_MCU=ON)")

  # Resolve board family, startup, and linker
  include(${CMAKE_SOURCE_DIR}/cmake/Boards.cmake)

  add_executable(firmware_stm32
          main.cpp
          platform_config.hpp
          ${BOARD_STARTUP_SOURCES}
  )

  target_include_directories(firmware_stm32 PRIVATE
          ${CMAKE_SOURCE_DIR}/include
          ${CMAKE_CURRENT_SOURCE_DIR}
          $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
  )

  target_link_libraries(firmware_stm32 PRIVATE infinity_esc_core)

  set_target_properties(firmware_stm32 PROPERTIES
          CXX_STANDARD 20
          CXX_STANDARD_REQUIRED YES
  )

  # Linker script
  if(BOARD_LINKER_SCRIPT)
    target_link_options(firmware_stm32 PRIVATE "-T${BOARD_LINKER_SCRIPT}")
  endif()

  # Output name suffix
  set(_FW_OUT "firmware_stm32")
  if(DEFINED BOARD)
    string(REPLACE " " "_" _BOARD_SAFE "${BOARD}")
    set(_FW_OUT "firmware_stm32_${_BOARD_SAFE}")
  endif()
  set_target_properties(firmware_stm32 PROPERTIES OUTPUT_NAME "${_FW_OUT}")

  # Post-build .bin
  find_program(OBJCOPY arm-none-eabi-objcopy objcopy)
  if(OBJCOPY)
    add_custom_command(TARGET firmware_stm32 POST_BUILD
            COMMAND ${OBJCOPY} -O binary $<TARGET_FILE:firmware_stm32> $<TARGET_FILE_DIR:firmware_stm32>/$<TARGET_FILE_BASE_NAME:firmware_stm32>.bin
            COMMENT "Generating firmware binary (.bin) with objcopy"
            VERBATIM
    )
  endif()
endif()
