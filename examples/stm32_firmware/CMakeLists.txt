cmake_minimum_required(VERSION 3.16)
project(infinity_esc_example_stm32 CXX)

add_executable(example_stm32
        main.cpp
        platform_config.hpp
)

# Include directories for Infinity-ESC Core
target_include_directories(example_stm32 PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# Link against the core library target
target_link_libraries(example_stm32 PRIVATE infinity_esc_core)
