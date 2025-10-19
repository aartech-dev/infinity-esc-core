cmake_minimum_required(VERSION 3.16)
project(infinity_esc_core VERSION 1.0.0 LANGUAGES C CXX)

# ==========================================================
# Language & standard
# ==========================================================
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ==========================================================
# Core library
# ==========================================================
add_library(infinity_esc_core
        # Control (existing)
        src/control/foc_core.cpp
        src/control/estimator.cpp

        # Control (new: #13–#20 + observer)
        src/control/svpwm.cpp
        src/control/pi.cpp
        src/control/limiters.cpp
        src/control/current_limit.cpp
        src/control/transform.cpp
        src/control/angle_source.cpp
        src/control/observer.cpp

        # Safety
        src/safety/safety.cpp
        src/safety/adc_watchdog.cpp

        # Telemetry
        src/telemetry/telemetry_core.cpp
        src/telemetry/telemetry_commands.cpp
        src/telemetry/telemetry_frames.cpp
        src/telemetry/command_bus.cpp
        src/telemetry/telemetry_v2.cpp

        # Utils
        src/utils/math.cpp
        src/utils/config.cpp
        src/utils/config_store.cpp

        # HAL (stub / reference)
        src/hw/hal_stm32.cpp
        src/hw/drivers.cpp
        src/hw/current_sense.cpp

        # Sensors (stub implementations; safe to link without hardware)
        src/sensors/imu_stub.cpp
        src/sensors/temperature_stub.cpp
        src/sensors/rpm_stub.cpp
)

# ==========================================================
# Board Selection (header-only; paths exposed to target)
# ==========================================================
# Add Remora/AT32 to the known targets
set(BOARD "stm32g431x" CACHE STRING "Target board (e.g. stm32g431x, stm32f405x, stm32h7_m4_dual, remora_at32f421)")
message(STATUS "Building for board: ${BOARD}")

if(BOARD MATCHES "stm32g4")
  set(BOARD_FAMILY "stm32g4")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_TARGET_STM32G4)
elseif(BOARD MATCHES "stm32f4")
  set(BOARD_FAMILY "stm32f4")
elseif(BOARD MATCHES "stm32h7")
  set(BOARD_FAMILY "stm32h7")
elseif(BOARD MATCHES "remora_at32f421" OR BOARD MATCHES "at32f421")
  set(BOARD_FAMILY "at32f4x1")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_TARGET_AT32F4X1 ESC_BOARD_REMORA)
else()
  message(FATAL_ERROR "Unsupported board: ${BOARD}")
endif()

target_compile_definitions(infinity_esc_core PUBLIC "TARGET_BOARD_${BOARD}")

# Public headers + board header paths
include(GNUInstallDirs)
target_include_directories(infinity_esc_core
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>

        # Board headers – safe for build, excluded from install
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/boards>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/boards/${BOARD_FAMILY}>
        # Ensure remora headers are visible even if BOARD_FAMILY != remora folder name
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/boards/remora>
)

# Optional: list board headers visibly in IDE
target_sources(infinity_esc_core PRIVATE
        boards/board_common.hpp
        boards/stm32g4/board_stm32g431x.hpp
        boards/stm32f4/board_stm32f405x.hpp
        boards/stm32h7/board_stm32h7_m4_dual.hpp
        boards/remora/board_remora.hpp
)

# Board-specific source implementations
if(BOARD_FAMILY STREQUAL "stm32g4")
  target_sources(infinity_esc_core PRIVATE
          boards/stm32g4/board_uart_stm32g4.cpp
  )
elseif(BOARD_FAMILY STREQUAL "at32f4x1")
  # Remora / AT32F421 backend and board overrides
  target_sources(infinity_esc_core PRIVATE
          boards/remora/board_current_sense_defaults.cpp
          src/hw/hal_at32f421.cpp
  )
endif()

# Link C math lib on UNIX; harmless on Linux CI. On Windows the linker ignores it.
target_link_libraries(infinity_esc_core PUBLIC m)

# ==========================================================
# Unit Tests
# ==========================================================
enable_testing()

add_executable(test_math tests/test_math.cpp)
target_link_libraries(test_math PRIVATE infinity_esc_core)

add_executable(test_foc tests/test_foc.cpp)
target_link_libraries(test_foc PRIVATE infinity_esc_core)

add_test(NAME MathTests COMMAND test_math)
add_test(NAME FocTests  COMMAND test_foc)

# ==========================================================
# Example firmware (STM32/AT32 reference)
# ==========================================================
add_subdirectory(examples/stm32_firmware)

# ==========================================================
# Export and install as a CMake package
# ==========================================================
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
# Packaging (CPack)
# ==========================================================
include(CPack)

set(CPACK_PACKAGE_NAME "Infinity-ESC-Core")
set(CPACK_PACKAGE_VENDOR "Infinity R&D / SlotRacingClub")
set(CPACK_PACKAGE_CONTACT "support@slotracingclub.com")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Infinity-ESC Core library for STM32/AT32 embedded ESC control.")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_HOMEPAGE_URL "https://gitlab.com/slotracing/infinity-racing/infinity-esc-core")

set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_SOURCE_DIR}/README.md")

# Archive (tar.gz and zip) formats
set(CPACK_GENERATOR "TGZ;ZIP")

set(CPACK_SOURCE_IGNORE_FILES
        "/build/"
        "/\\.git/"
        "/legacy/"
)

# Define archive filenames
set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}")
set(CPACK_SOURCE_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-src")
