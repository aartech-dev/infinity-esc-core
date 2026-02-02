#pragma once
/*
 * @file input_dshot.hpp
 * @brief HAL-level DShot input backend for Core.
 *
 * This module provides a safe, HAL-based DShot input implementation for
 * Core. It supports the standard DShot speeds (150 / 300 / 600) using
 * MCU vendor HAL libraries. The actual timer, DMA and GPIO configuration
 * is performed in the corresponding .cpp file.
 *
 * [placeholder-version: input_dshot.hpp v1]
 */

#include <cstdint>

namespace inf_esc_core::pipeline::input::dshot_backend {

    /**
     * @brief Supported HAL-level DShot rates in Core.
     *
     * The exact mapping to timer and DMA configuration is back-end
     * specific and defined in the implementation file.
     */
    enum class DshotRate : std::uint16_t {
        dshot150 = 150,
        dshot300 = 300,
        dshot600 = 600
    };

    /**
     * @brief Initialize the HAL DShot input backend.
     *
     * This function configures the underlying timer, DMA and GPIO
     * interfaces using the MCU vendor HAL. The selected DShot speed
     * is controlled via build-time configuration in CMake.
     *
     * It is safe to call this function multiple times, but doing so
     * repeatedly is not recommended during runtime.
     */
    void init() noexcept;

    /**
     * @brief Get the normalized throttle value [0.0f .. 1.0f].
     *
     * The returned value is derived from the last successfully decoded
     * DShot frame. If no valid frame has been received yet, the
     * implementation should return a safe default (typically 0.0f).
     *
     * @return Normalized throttle in range [0.0f .. 1.0f].
     */
    float throttle_normalized() noexcept;

    /**
     * @brief Get backend-specific flags for the DShot input.
     *
     * Flags may indicate signal validity, failsafe state, checksum
     * errors, or timing issues. The exact semantics are backend-specific
     * but should be documented where this backend is used.
     *
     * @return Bitmask of backend-specific flags.
     */
    std::uint32_t flags() noexcept;

} // namespace inf_esc_core::pipeline::input::dshot_backend
