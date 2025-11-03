# LATEST: 2025-11-03 — canonical board ids (remora_v10/v12/v20), no legacy v1/v2
cmake_minimum_required(VERSION 3.20)
project(inf_esc_core VERSION 1.1.0 LANGUAGES C CXX)

# ==========================================================
# Language & standard
# ==========================================================
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ==========================================================
# Configuration options
# ==========================================================
set(ESC_MCU   "at32f421" CACHE STRING "MCU family (at32f421|stm32g4|stm32f4|stm32h7)")
set(ESC_BOARD "remora_v10" CACHE STRING "Board model (remora_v10|remora_v12|remora_v20)")

# Normalize short aliases provided by external tools (v10/v12/v20)
if(DEFINED ESC_BOARD)
  string(TOLOWER "${ESC_BOARD}" _ESC_LOWER)
  if(_ESC_LOWER STREQUAL "v10")
    set(ESC_BOARD "remora_v10" CACHE STRING "" FORCE)
  elseif(_ESC_LOWER STREQUAL "v12")
    set(ESC_BOARD "remora_v12" CACHE STRING "" FORCE)
  elseif(_ESC_LOWER STREQUAL "v20")
    set(ESC_BOARD "remora_v20" CACHE STRING "" FORCE)
  endif()
endif()

message(STATUS "[Infinity-ESC] Config: ESC_MCU='${ESC_MCU}', ESC_BOARD='${ESC_BOARD}'")

# Optional ESCape32 JSON log adapter
option(ESC_ENABLE_ESCAPE32_LOG "Build ESCape32 JSON logging adapter" ON)
message(STATUS "[Infinity-ESC] ESC_ENABLE_ESCAPE32_LOG=${ESC_ENABLE_ESCAPE32_LOG}")

# ==========================================================
# Core library
# ==========================================================
add_library(inf_esc_core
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
        src/telemetry/telemetry_v2_smoke.cpp

        # Utils
        src/utils/math.cpp
        src/utils/config.cpp
        src/utils/config_store.cpp

        # HAL (reference stubs)
        src/hw/hal_stm32.cpp
        src/hw/drivers.cpp
        src/hw/current_sense.cpp
        src/hw/board_info.cpp
        src/hw/current_sense_defaults.cpp

        # Bootloader / Updater stubs
        src/bootloader/uart_transport.cpp
        src/update/update_package.cpp

        # Boot-control
        src/bootloader/boot_control.cpp
)

# ---- ESCape32 log adapter source added explicitly (with existence check) ----
if(ESC_ENABLE_ESCAPE32_LOG)
  set(_LOG_ADAPTER_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/telemetry/log_adapter.cpp")
  if(EXISTS "${_LOG_ADAPTER_SRC}")
    target_sources(inf_esc_core PRIVATE "${_LOG_ADAPTER_SRC}")
    target_compile_definitions(inf_esc_core PUBLIC ESC_HAVE_ESCAPE32_LOG=1)
    message(STATUS "[Infinity-ESC] log_adapter.cpp added -> ${_LOG_ADAPTER_SRC}")
  else()
    message(FATAL_ERROR "ESC_ENABLE_ESCAPE32_LOG=ON but missing: ${_LOG_ADAPTER_SRC}")
  endif()
else()
  target_compile_definitions(inf_esc_core PUBLIC ESC_HAVE_ESCAPE32_LOG=0)
endif()

# ==========================================================
# Compile definitions (MCU + Board)
# ==========================================================
# MCU selection
if(ESC_MCU STREQUAL "at32f421")
  target_compile_definitions(inf_esc_core PUBLIC ESC_MCU_AT32F421)
elseif(ESC_MCU STREQUAL "stm32g4")
  target_compile_definitions(inf_esc_core PUBLIC ESC_MCU_STM32G4)
elseif(ESC_MCU STREQUAL "stm32f4")
  target_compile_definitions(inf_esc_core PUBLIC ESC_MCU_STM32F4)
elseif(ESC_MCU STREQUAL "stm32h7")
  target_compile_definitions(inf_esc_core PUBLIC ESC_MCU_STM32H7)
else()
  message(FATAL_ERROR "Unsupported MCU: ${ESC_MCU}")
endif()

# Board selection (canonical only)
if(ESC_BOARD STREQUAL "remora_v10")
  target_compile_definitions(inf_esc_core PUBLIC ESC_BOARD_REMORA_V10)
elseif(ESC_BOARD STREQUAL "remora_v12")
  target_compile_definitions(inf_esc_core PUBLIC ESC_BOARD_REMORA_V12)
elseif(ESC_BOARD STREQUAL "remora_v20")
  target_compile_definitions(inf_esc_core PUBLIC ESC_BOARD_REMORA_V20)
else()
  message(WARNING "Unknown board type '${ESC_BOARD}', defaulting to Generic Board.")
endif()

# Version sync
target_compile_definitions(inf_esc_core PUBLIC
        inf_esc_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
        inf_esc_VERSION_MINOR=${PROJECT_VERSION_MINOR}
        inf_esc_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

# ==========================================================
# Include directories (root + boards)
# ==========================================================
include(GNUInstallDirs)
target_include_directories(inf_esc_core
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/boards>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# ==========================================================
# Ensure IDE indexes board & boot headers (header-only)
# ==========================================================
target_sources(inf_esc_core PRIVATE
        boards/mcu/at32f421/include/board_at32f421_common.hpp
        boards/remora/v10/board_remora_v10.hpp
        boards/remora/v12/board_remora_v12.hpp
        boards/remora/v20/board_remora_v20.hpp
        boards/board_common.hpp
        boards/remora/common/board_current_sense_defaults.hpp
        include/inf_esc_core/bootloader/boot_control.hpp
        include/inf_esc_core/bootloader/flash_layout.hpp
        include/inf_esc_core/board_info.hpp
        include/inf_esc_core/current_sense_defaults.hpp
        include/inf_esc_core/telemetry_v2_smoke.hpp
        include/inf_esc_core/telemetry/log_adapter.hpp
)
set_source_files_properties(
        boards/mcu/at32f421/include/board_at32f421_common.hpp
        boards/remora/v10/board_remora_v10.hpp
        boards/remora/v12/board_remora_v12.hpp
        boards/remora/v20/board_remora_v20.hpp
        boards/board_common.hpp
        boards/remora/common/board_current_sense_defaults.hpp
        include/inf_esc_core/bootloader/boot_control.hpp
        include/inf_esc_core/bootloader/flash_layout.hpp
        include/inf_esc_core/board_info.hpp
        include/inf_esc_core/current_sense_defaults.hpp
        include/inf_esc_core/telemetry_v2_smoke.hpp
        include/inf_esc_core/telemetry/log_adapter.hpp
        PROPERTIES HEADER_FILE_ONLY TRUE
)

# ==========================================================
# Linking
# ==========================================================
target_link_libraries(inf_esc_core PUBLIC m)

# Detect if we are using an ARM bare-metal toolchain.
set(_INF_ESC_ARM_EABI FALSE)
if(CMAKE_C_COMPILER MATCHES "arm-none-eabi" OR CMAKE_CXX_COMPILER MATCHES "arm-none-eabi")
  set(_INF_ESC_ARM_EABI TRUE)
endif()

# Allow forcing the shim (defaults to ON for ARM EABI cross builds).
option(INF_ESC_FORCE_ATOMIC_SHIM "Force using built-in atomic shim instead of libatomic" ${_INF_ESC_ARM_EABI})

if(CMAKE_CROSSCOMPILING AND (INF_ESC_FORCE_ATOMIC_SHIM OR _INF_ESC_ARM_EABI))
  # Bare-metal: never try to link libatomic; provide our minimal shim.
  target_sources(inf_esc_core PRIVATE src/compat/atomic_shim.c)
  target_compile_definitions(inf_esc_core PUBLIC INF_ESC_ATOMIC_SHIM=1)
  message(STATUS "[Infinity-ESC] Atomic: using built-in shim (cross/arm-none-eabi)")
else()
  include(CheckLibraryExists)
  check_library_exists(atomic __atomic_store "" HAVE_LIBATOMIC)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND HAVE_LIBATOMIC)
    target_link_libraries(inf_esc_core PUBLIC atomic)
    message(STATUS "[Infinity-ESC] Atomic: linking libatomic")
  else()
    message(STATUS "[Infinity-ESC] Atomic: not linking libatomic (not needed or unavailable)")
  endif()
endif()

# ==========================================================
# Unit Tests — host-only (never on arm-none-eabi)
# ==========================================================
include(CTest)               # provides BUILD_TESTING option
if(CMAKE_CROSSCOMPILING)
  set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
endif()

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  file(GLOB TEST_SOURCES "tests/*.cpp")
  if(NOT ESC_ENABLE_ESCAPE32_LOG)
    list(REMOVE_ITEM TEST_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_escape32_log_adapter.cpp")
  endif()
  foreach(test_src ${TEST_SOURCES})
    get_filename_component(test_name ${test_src} NAME_WE)
    add_executable(${test_name} ${test_src})
    target_link_libraries(${test_name} PRIVATE inf_esc_core m)
    add_test(NAME ${test_name} COMMAND ${test_name})
  endforeach()
else()
  message(STATUS "[Infinity-ESC] Skipping unit tests (BUILD_TESTING=OFF or cross-compiling).")
endif()

# ==========================================================
# Example firmware (added by root only)
# ==========================================================
add_subdirectory(examples/stm32_firmware)

# ==========================================================
# Export & Packaging
# ==========================================================
set(INSTALL_CONFIGDIR ${CMAKE_INSTALL_LIBDIR}/cmake/InfinityEscCore)

install(TARGETS inf_esc_core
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
        cmake/InfinityEscCoreConfig.cmake.in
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
