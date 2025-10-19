cmake_minimum_required(VERSION 3.16)
project(example_stm32 LANGUAGES C CXX)

# ------------------------------------------------------------
# Example (host) firmware executable — säilytetään ennallaan
# ------------------------------------------------------------
add_executable(example_stm32
        main.cpp
        platform_config.hpp
)

# Include directories for headers
target_include_directories(example_stm32 PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
        $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
)

# Link against the core library
target_link_libraries(example_stm32 PRIVATE infinity_esc_core)

# C++ standard
set_target_properties(example_stm32 PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED YES
)

# Artifact name with board suffix (if set)
set(_EXAMPLE_OUT "example_stm32")
if(DEFINED BOARD)
  string(REPLACE " " "_" _BOARD_SAFE "${BOARD}")
  set(_EXAMPLE_OUT "example_stm32_${_BOARD_SAFE}")
endif()
set_target_properties(example_stm32 PROPERTIES OUTPUT_NAME "${_EXAMPLE_OUT}")

# ------------------------------------------------------------
# Optional embedded build (MCU ELF) — OFF by default
# This block does NOT run in CI unless explicitly enabled.
# ------------------------------------------------------------
option(INFINITY_BUILD_MCU "Build embedded STM32 firmware target" OFF)

if(INFINITY_BUILD_MCU)
  message(STATUS "Embedded firmware build enabled (INFINITY_BUILD_MCU=ON)")

  add_executable(firmware_stm32
          main.cpp
          platform_config.hpp
  )

  # Inherit includes (same as example)
  target_include_directories(firmware_stm32 PRIVATE
          ${CMAKE_SOURCE_DIR}/include
          ${CMAKE_CURRENT_SOURCE_DIR}
          $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
  )

  target_link_libraries(firmware_stm32 PRIVATE infinity_esc_core)

  # MCU target should use C++17/20 depending on toolchain; keep 20 for consistency
  set_target_properties(firmware_stm32 PROPERTIES
          CXX_STANDARD 20
          CXX_STANDARD_REQUIRED YES
  )

  # Nicer name with BOARD value
  set(_FW_OUT "firmware_stm32")
  if(DEFINED BOARD)
    string(REPLACE " " "_" _BOARD_SAFE "${BOARD}")
    set(_FW_OUT "firmware_stm32_${_BOARD_SAFE}")
  endif()
  set_target_properties(firmware_stm32 PROPERTIES OUTPUT_NAME "${_FW_OUT}")

  # Post-build: try to create .bin if objcopy exists (toolchain dependent)
  find_program(OBJCOPY arm-none-eabi-objcopy objcopy)
  if(OBJCOPY)
    add_custom_command(TARGET firmware_stm32 POST_BUILD
            COMMAND ${OBJCOPY} -O binary $<TARGET_FILE:firmware_stm32> $<TARGET_FILE_DIR:firmware_stm32>/$<TARGET_FILE_BASE_NAME:firmware_stm32>.bin
            COMMENT "Generating firmware binary (.bin) with objcopy"
            VERBATIM
    )
  endif()
endif()
