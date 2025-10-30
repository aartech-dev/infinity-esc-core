cmake_minimum_required(VERSION 3.20)
project(infinity_esc_core VERSION 1.1.0 LANGUAGES C CXX)

# ==========================================================
# Language & standard
# ==========================================================
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ==========================================================
# Configuration options
# ==========================================================
set(ESC_MCU   "at32f421" CACHE STRING "MCU family (at32f421|stm32g4|stm32f4|stm32h7)")
set(ESC_BOARD "remora_v1" CACHE STRING "Board model (remora_v1|remora_v2|...)")

message(STATUS "[Infinity-ESC] Config: ESC_MCU='${ESC_MCU}', ESC_BOARD='${ESC_BOARD}'")

# ==========================================================
# Core library
# ==========================================================
add_library(infinity_esc_core
        # Control
        src/control/foc_core.cpp
        src/control/estimator.cpp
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

        # HAL (reference stubs)
        src/hw/hal_stm32.cpp
        src/hw/drivers.cpp
        src/hw/current_sense.cpp

        # Bootloader / Updater stubs (NEW)
        src/bootloader/uart_transport.cpp
        src/update/update_package.cpp
)

# ==========================================================
# Compile definitions
# ==========================================================
if(ESC_MCU STREQUAL "at32f421")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_MCU_AT32F421)
elseif(ESC_MCU STREQUAL "stm32g4")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_MCU_STM32G4)
elseif(ESC_MCU STREQUAL "stm32f4")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_MCU_STM32F4)
elseif(ESC_MCU STREQUAL "stm32h7")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_MCU_STM32H7)
else()
  message(FATAL_ERROR "Unsupported MCU: ${ESC_MCU}")
endif()

if(ESC_BOARD STREQUAL "remora_v1")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_BOARD_REMORA_V1)
elseif(ESC_BOARD STREQUAL "remora_v2")
  target_compile_definitions(infinity_esc_core PUBLIC ESC_BOARD_REMORA_V2)
endif()

# Expose project version numbers to code (for version sync)
target_compile_definitions(infinity_esc_core PUBLIC
        INFINITY_ESC_VERSION_MAJOR=$<IF:$<BOOL:${PROJECT_VERSION_MAJOR}>,${PROJECT_VERSION_MAJOR},1>
        INFINITY_ESC_VERSION_MINOR=$<IF:$<BOOL:${PROJECT_VERSION_MINOR}>,${PROJECT_VERSION_MINOR},1>
        INFINITY_ESC_VERSION_PATCH=$<IF:$<BOOL:${PROJECT_VERSION_PATCH}>,${PROJECT_VERSION_PATCH},0>
)

# ==========================================================
# Include directories (CI fix: add project root & make boards PUBLIC)
#  - Root dir needed because sources include "boards/board_common.hpp"
#  - Boards path PUBLIC so downstream targets inherit it in CI
# ==========================================================
include(GNUInstallDirs)
target_include_directories(infinity_esc_core
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>          # project root (for "boards/...")
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/boards>   # boards visible to dependents
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# ==========================================================
# Ensure IDE indexes headers (header-only flag)
# ==========================================================
target_sources(infinity_esc_core PRIVATE
        boards/mcu/at32f421/include/board_at32f421_common.hpp
        boards/remora/v10/board_remora_v10.hpp
        boards/remora/v12/board_remora_v12.hpp
        boards/board_common.hpp
        boards/remora/common/board_current_sense_defaults.hpp
        include/infinity_esc_core/version.hpp
)
set_source_files_properties(
        boards/mcu/at32f421/include/board_at32f421_common.hpp
        boards/remora/v10/board_remora_v10.hpp
        boards/remora/v12/board_remora_v12.hpp
        boards/board_common.hpp
        boards/remora/common/board_current_sense_defaults.hpp
        include/infinity_esc_core/version.hpp
        PROPERTIES HEADER_FILE_ONLY TRUE
)

# ==========================================================
# Linking
# ==========================================================
target_link_libraries(infinity_esc_core PUBLIC m)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_link_libraries(infinity_esc_core PUBLIC atomic)
endif()

# ==========================================================
# Unit Tests
# ==========================================================
enable_testing()
file(GLOB TEST_SOURCES "tests/*.cpp")
foreach(test_src ${TEST_SOURCES})
  get_filename_component(test_name ${test_src} NAME_WE)
  add_executable(${test_name} ${test_src})
  target_link_libraries(${test_name} PRIVATE infinity_esc_core)
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

# ==========================================================
# Example firmware
# ==========================================================
add_subdirectory(examples/stm32_firmware)

# ==========================================================
# Export & Packaging
# ==========================================================
set(INSTALL_CONFIGDIR ${CMAKE_INSTALL_LIBDIR}/cmake/InfinityEscCore)

install(TARGETS infinity_esc_core
        EXPORT InfinityEscCoreTargets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# Install public headers (include/)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# Optional: install board headers too
# install(DIRECTORY boards/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/boards)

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

include(CPack)
set(CPACK_PACKAGE_NAME "Infinity-ESC-Core")
set(CPACK_PACKAGE_VENDOR "Infinity R&D / SlotRacingClub")
set(CPACK_PACKAGE_CONTACT "support@slotracingclub.com")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Infinity-ESC Core library for STM32 and AT32F421 MCU families.")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_HOMEPAGE_URL "https://gitlab.com/slotracing/infinity-racing/infinity-esc-core")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_SOURCE_DIR}/README.md")
set(CPACK_GENERATOR "TGZ;ZIP")
set(CPACK_SOURCE_IGNORE_FILES "/build/;/\\.git/;/legacy/")
set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}")
set(CPACK_SOURCE_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-src")

# ------------------------------------------------------------
# IDE helper: attach MCU startup sources so CLion indexes them
# ------------------------------------------------------------
add_library(ide_firmware_sources OBJECT EXCLUDE_FROM_ALL
        boards/mcu/at32f421/firmware/startup/startup_at32f421.c
        boards/mcu/at32f421/firmware/startup/system_at32f421.c
)
target_include_directories(ide_firmware_sources PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/boards
)
set_target_properties(ide_firmware_sources PROPERTIES LINKER_LANGUAGE C)
