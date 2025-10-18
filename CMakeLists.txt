cmake_minimum_required(VERSION 3.16)
project(infinity_esc_core VERSION 1.0.0 LANGUAGES C CXX)

# ==========================================================
# General configuration
# ==========================================================
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ==========================================================
# Core library
# ==========================================================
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
        src/hw/hal_stub.cpp
)

target_include_directories(infinity_esc_core
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(infinity_esc_core PUBLIC m)

# ==========================================================
# Unit tests
# ==========================================================
enable_testing()

add_executable(test_math tests/test_math.cpp)
target_link_libraries(test_math PRIVATE infinity_esc_core)

add_executable(test_foc tests/test_foc.cpp)
target_link_libraries(test_foc PRIVATE infinity_esc_core)

add_test(NAME MathTests COMMAND test_math)
add_test(NAME FocTests COMMAND test_foc)

# ==========================================================
# Example firmware
# ==========================================================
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

# ==========================================================
# Packaging configuration (CPack)
# ==========================================================
include(CPack)

set(CPACK_PACKAGE_NAME "Infinity-ESC-Core")
set(CPACK_PACKAGE_VENDOR "Infinity R&D / SlotRacingClub")
set(CPACK_PACKAGE_CONTACT "support@slotracingclub.com")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
        "Infinity-ESC Core library for STM32 and embedded ESC control."
)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_HOMEPAGE_URL
        "https://gitlab.com/slotracing/infinity-racing/infinity-esc-core"
)

set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_SOURCE_DIR}/README.md")

# Archive formats
set(CPACK_GENERATOR "TGZ;ZIP")

set(CPACK_SOURCE_IGNORE_FILES
        "/build/"
        "/\\.git/"
        "/legacy/"
)

# Define archive filenames
set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}")
set(CPACK_SOURCE_PACKAGE_FILE_NAME
        "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-src"
)
