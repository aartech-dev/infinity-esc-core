cmake_minimum_required(VERSION 3.16)
project(example_stm32 LANGUAGES C CXX)

# Example firmware executable
add_executable(example_stm32
        main.cpp
        platform_config.hpp
)

# Include directories for headers
# 1. Repo's public headers (during build)
# 2. Example source directory (local includes)
# 3. Inherit include paths from the core library
target_include_directories(example_stm32 PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
        $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
)

# Link against the core library
target_link_libraries(example_stm32 PRIVATE infinity_esc_core)

# Ensure correct C++ standard
set_target_properties(example_stm32 PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED YES
)
