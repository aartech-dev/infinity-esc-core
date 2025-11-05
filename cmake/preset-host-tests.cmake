# Host-only initial cache preset for CLion/Windows runs.
# Use with: -C cmake/preset-host-tests.cmake

# Do not attempt to build MCU firmwares on this generator/machine.
set(INFINITY_EXCLUDE_FIRMWARE ON CACHE BOOL "Exclude all MCU firmware targets" FORCE)

# Enable host-side unit tests (gtest/ctest) and utilities.
set(INFINITY_BUILD_HOST_TESTS ON CACHE BOOL "Build host-side tests" FORCE)

# Ensure we do not try to fetch/link MCU-specific toolchains or objcopy on Windows.
set(INFINITY_BUILD_MCU OFF CACHE BOOL "Build MCU codepaths (cross-compiled)" FORCE)

# Optional: host logs without Escape32 bridging by default.
set(ESC_ENABLE_ESCAPE32_LOG OFF CACHE BOOL "Enable Escape32 log adapter" FORCE)

# Optional: keep artifacts light for local host builds.
set(EMIT_DEBUG_ARTIFACTS OFF CACHE BOOL "Emit extra debug maps on host builds" FORCE)
