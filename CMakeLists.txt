cmake_minimum_required(VERSION 3.20)
project(infinity_esc_core LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Core library
add_library(infinity_esc_core
    src/control/foc_core.cpp
    src/control/estimator.cpp
    src/safety/safety.cpp
    src/telemetry/telemetry_core.cpp
    src/telemetry/telemetry_commands.cpp
    src/utils/math.cpp
    src/utils/config.cpp
    src/hw/hal_stm32.cpp
    src/hw/drivers.cpp
)

target_include_directories(infinity_esc_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(infinity_esc_core
    PUBLIC
        m
)

# Legacy code (not compiled)
# Sources under /legacy are kept for reference and should not be part of the build.

# ---------------------------
# Unit Tests
# ---------------------------
enable_testing()

add_executable(test_math tests/test_math.cpp)
target_link_libraries(test_math PRIVATE infinity_esc_core)

add_executable(test_foc tests/test_foc.cpp)
target_link_libraries(test_foc PRIVATE infinity_esc_core)

add_test(NAME MathTests COMMAND test_math)
add_test(NAME FocTests  COMMAND test_foc)

add_subdirectory(examples/stm32_firmware)
