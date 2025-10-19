cmake_minimum_required(VERSION 3.16)
project(example_stm32 LANGUAGES C CXX)

# ------------------------------------------------------------
# Example firmware executable
# ------------------------------------------------------------
add_executable(example_stm32
        main.cpp
        platform_config.hpp
)

# ------------------------------------------------------------
# Include directories for headers
# 1) Repo public headers (build time)
# 2) This example directory (local includes)
# 3) Inherit PUBLIC include paths from the core target
#    (boards/ + include/ via INTERFACE_INCLUDE_DIRECTORIES)
# ------------------------------------------------------------
target_include_directories(example_stm32 PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
        $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
)

# ------------------------------------------------------------
# Link against the core library (pulls PUBLIC include dirs too)
# ------------------------------------------------------------
target_link_libraries(example_stm32 PRIVATE infinity_esc_core)

# ------------------------------------------------------------
# C++ standard for this target
# ------------------------------------------------------------
set_target_properties(example_stm32 PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED YES
)

# ------------------------------------------------------------
# Nice binary name with board suffix (if -DBOARD=... given)
# No effect on build logic; helps distinguish artifacts.
# ------------------------------------------------------------
set(_EXAMPLE_OUT "example_stm32")
if(DEFINED BOARD)
  string(REPLACE " " "_" _BOARD_SAFE "${BOARD}")
  set(_EXAMPLE_OUT "example_stm32_${_BOARD_SAFE}")
endif()
set_target_properties(example_stm32 PROPERTIES OUTPUT_NAME "${_EXAMPLE_OUT}")
