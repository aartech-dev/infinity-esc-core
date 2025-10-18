cmake_minimum_required(VERSION 3.16)
project(infinity_esc_example_stm32 CXX)

add_executable(example_stm32
        main.cpp
        platform_config.hpp
)

target_include_directories(example_stm32 PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(example_stm32 PRIVATE infinity_esc_core)
