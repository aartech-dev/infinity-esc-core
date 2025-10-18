cmake_minimum_required(VERSION 3.16)
project(example_stm32 LANGUAGES C CXX)

add_executable(example_stm32
        main.cpp
        platform_config.hpp
)

# Make sure the example can find Infinity-ESC Core headers
target_include_directories(example_stm32 PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# Add this line for CI robustness (ensures core headers visible)
target_include_directories(example_stm32 PRIVATE
        $<TARGET_PROPERTY:infinity_esc_core,INTERFACE_INCLUDE_DIRECTORIES>
)

target_link_libraries(example_stm32 PRIVATE infinity_esc_core)
