# Host-only initial cache preset for CLion/Windows runs.
# Use with: -C cmake/preset-host-tests.cmake
#
# [placeholder-version: preset-host-tests.cmake v4]

# Do not build MCU/cross targets on host presets.
set(INFINITY_BUILD_MCU OFF CACHE BOOL "Build embedded firmware for MCU targets" FORCE)

# Keep the option around for compatibility, but ensure no firmware targets are produced.
set(INFINITY_EXCLUDE_FIRMWARE ON CACHE BOOL "Exclude all MCU firmware targets" FORCE)

# Enable host-side test utilities if present.
set(INFINITY_BUILD_HOST_TESTS ON CACHE BOOL "Build host-side tests" FORCE)

# Keep artifacts light for local host builds.
set(EMIT_DEBUG_ARTIFACTS OFF CACHE BOOL "Keep ELF/MAP/LST next to firmware.bin" FORCE)

# Default pipeline selection for host runs (can be overridden per profile).
set(INF_ESC_CORE_PIPELINE "motor" CACHE STRING "Core pipeline selection (motor)" FORCE)
set(INF_ESC_CORE_INPUT_BACKEND "host_stub" CACHE STRING "Motor input backend (dshot|pwm|can|host_stub)" FORCE)
set(INF_ESC_CORE_DSHOT_RATE "600" CACHE STRING "DShot rate for dshot backend (150|300|600)" FORCE)
set(INF_ESC_CORE_ADC_INPUT_BACKEND "host_stub" CACHE STRING "ADC input backend (platform|host_stub)" FORCE)
set(INF_ESC_CORE_SENSORS_BACKEND "observer_stub" CACHE STRING "Motor sensors backend (hall|observer|observer_fast|observer_libm|observer_stub)" FORCE)
set(INF_ESC_CORE_BOARD_BACKEND "host_stub" CACHE STRING "Board backend (platform|host_stub)" FORCE)
