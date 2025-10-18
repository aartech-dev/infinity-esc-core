cmake_minimum_required(VERSION 3.16)
project(infinity_esc_core LANGUAGES C CXX)

add_executable(example_stm32
        main.cpp
        platform_config.hpp
)

# Make sure the example can find Infinity-ESC Core headers
target_include_directories(example_stm32 PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# Link the core library, inheriting its PUBLIC include paths automatically
target_link_libraries(example_stm32 PRIVATE infinity_esc_core)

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

# ==========================================================
# Export and install Infinity-ESC Core as a CMake package
# ==========================================================

include(GNUInstallDirs)
set(INSTALL_CONFIGDIR ${CMAKE_INSTALL_LIBDIR}/cmake/InfinityEscCore)

install(TARGETS infinity_esc_core
        EXPORT InfinityEscCoreTargets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT InfinityEscCoreTargets
        FILE InfinityEscCoreTargets.cmake
        NAMESPACE Infinity::
        DESTINATION ${INSTALL_CONFIGDIR}
)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/InfinityEscCoreConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
)

configure_package_config_file(
        cmake/InfinityEscCoreConfig.cmake
        "${CMAKE_CURRENT_BINARY_DIR}/InfinityEscCoreConfig.cmake"
        INSTALL_DESTINATION ${INSTALL_CONFIGDIR}
)

install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/InfinityEscCoreConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/InfinityEscCoreConfigVersion.cmake"
        DESTINATION ${INSTALL_CONFIGDIR}
)
