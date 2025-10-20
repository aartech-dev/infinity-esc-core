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

        # Optional: Remora/AT32 backend (only if present & selected)
        # src/hw/hal_at32f421.cpp   # <- added conditionally below
)

# ==========================================================
# Board selection (header-only; paths exposed to target)
# ==========================================================
set(BOARD "stm32g431x" CACHE STRING "Target board (e.g. stm32g431x, stm32f405x, stm32h7_m4_dual; remora_at32f421)")
message(STATUS "Building for board: ${BOARD}")

if(BOARD MATCHES "stm32g4")
  set(BOARD_FAMILY "stm32g4")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_TARGET_STM32G4)
elseif(BOARD MATCHES "stm32f4")
  set(BOARD_FAMILY "stm32f4")
elseif(BOARD MATCHES "stm32h7")
  set(BOARD_FAMILY "stm32h7")
elseif(BOARD MATCHES "remora")
  set(BOARD_FAMILY "remora")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_TARGET_REMORA_AT32F421)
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
)

# ----------------------------------------------------------
# Optional: list board headers visibly in IDE (family-scoped)
# ----------------------------------------------------------
# Always present
target_sources(infinity_esc_core PRIVATE
        boards/board_common.hpp
)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/stm32g4/board_stm32g431x.hpp")
  target_sources(infinity_esc_core PRIVATE boards/stm32g4/board_stm32g431x.hpp)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/stm32f4/board_stm32f405x.hpp")
  target_sources(infinity_esc_core PRIVATE boards/stm32f4/board_stm32f405x.hpp)
endif()
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/stm32h7/board_stm32h7_m4_dual.hpp")
  target_sources(infinity_esc_core PRIVATE boards/stm32h7/board_stm32h7_m4_dual.hpp)
endif()
# Remora header listed only if it exists in the tree
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/remora/board_remora_at32f421.hpp")
  target_sources(infinity_esc_core PRIVATE boards/remora/board_remora_at32f421.hpp)
endif()

# ----------------------------------------------------------
# Family-specific sources (compiled only when selected)
# ----------------------------------------------------------
if(BOARD_FAMILY STREQUAL "stm32g4")
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/stm32g4/board_uart_stm32g4.cpp")
    target_sources(infinity_esc_core PRIVATE boards/stm32g4/board_uart_stm32g4.cpp)
  endif()
elseif(BOARD_FAMILY STREQUAL "remora")
  # HAL backend (only if present)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/hw/hal_at32f421.cpp")
    target_sources(infinity_esc_core PRIVATE src/hw/hal_at32f421.cpp)
  endif()

  # Board UART, startup and linker (guard every file with EXISTS)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/remora/board_uart_remora.cpp")
    target_sources(infinity_esc_core PRIVATE boards/remora/board_uart_remora.cpp)
  endif()

  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/remora/startup/startup_at32f421.c")
    target_sources(infinity_esc_core PRIVATE boards/remora/startup/startup_at32f421.c)
  endif()

  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/remora/linker/at32f421_flash.ld")
    # Linker script is passed as a link option (not compiled)
    target_link_options(infinity_esc_core PRIVATE "-T${CMAKE_CURRENT_SOURCE_DIR}/boards/remora/linker/at32f421_flash.ld")
  endif()

  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/remora/board_current_sense_defaults.cpp")
    target_sources(infinity_esc_core PRIVATE boards/remora/board_current_sense_defaults.cpp)
  endif()
endif()

# Link C math lib on UNIX; harmless on Linux CI. On Windows the linker ignores it.
target_link_libraries(infinity_esc_core PUBLIC m)

# Some host toolchains require atomic lib explicitly (seen on CI with std::atomic<T> aggregates)
if(UNIX AND NOT APPLE)
  target_link_libraries(infinity_esc_core PUBLIC atomic)
endif()

# ==========================================================
# Unit Tests
# ==========================================================
enable_testing()

add_executable(test_math tests/test_math.cpp)
target_link_libraries(test_math PRIVATE infinity_esc_core)
add_test(NAME MathTests COMMAND test_math)

add_executable(test_foc tests/test_foc.cpp)
target_link_libraries(test_foc PRIVATE infinity_esc_core)
add_test(NAME FocTests COMMAND test_foc)

add_executable(test_limiters tests/test_limiters.cpp)
target_link_libraries(test_limiters PRIVATE infinity_esc_core)
add_test(NAME LimitersTests COMMAND test_limiters)

add_executable(test_command_bus tests/test_command_bus.cpp)
target_link_libraries(test_command_bus PRIVATE infinity_esc_core)
add_test(NAME CommandBusTests COMMAND test_command_bus)

add_executable(test_telemetry_crc tests/test_telemetry_crc.cpp)
target_link_libraries(test_telemetry_crc PRIVATE infinity_esc_core)
add_test(NAME TelemetryCrcTests COMMAND test_telemetry_crc)

add_executable(test_telemetry_frames tests/test_telemetry_frames.cpp)
target_link_libraries(test_telemetry_frames PRIVATE infinity_esc_core)
add_test(NAME TelemetryFramesTests COMMAND test_telemetry_frames)

add_executable(test_pi tests/test_pi.cpp)
target_link_libraries(test_pi PRIVATE infinity_esc_core)
add_test(NAME PiTests COMMAND test_pi)

add_executable(test_safety tests/test_safety.cpp)
target_link_libraries(test_safety PRIVATE infinity_esc_core)
add_test(NAME SafetyTests COMMAND test_safety)

add_executable(test_adc_watchdog tests/test_adc_watchdog.cpp)
target_link_libraries(test_adc_watchdog PRIVATE infinity_esc_core)
add_test(NAME AdcWatchdogTests COMMAND test_adc_watchdog)

add_executable(test_current_sense tests/test_current_sense.cpp)
target_link_libraries(test_current_sense PRIVATE infinity_esc_core)
add_test(NAME CurrentSenseTests COMMAND test_current_sense)

add_executable(test_observer tests/test_observer.cpp)
target_link_libraries(test_observer PRIVATE infinity_esc_core)
add_test(NAME ObserverTests COMMAND test_observer)

add_executable(test_config_store tests/test_config_store.cpp)
target_link_libraries(test_config_store PRIVATE infinity_esc_core)
add_test(NAME ConfigStoreTests COMMAND test_config_store)

# ==========================================================
# Example firmware (STM32 reference)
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
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Infinity-ESC Core library for STM32 and embedded ESC control.")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_HOMEPAGE_URL "https://gitlab.com/slotracing/infinity-racing/infinity-esc-core")

set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_SOURCE_DIR}/README.md")

set(CPACK_GENERATOR "TGZ;ZIP")

set(CPACK_SOURCE_IGNORE_FILES
        "/build/"
        "/\\.git/"
        "/legacy/"
)

set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}")
set(CPACK_SOURCE_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-src")
