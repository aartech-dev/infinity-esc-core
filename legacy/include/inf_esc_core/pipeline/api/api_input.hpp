#pragma once
/*
 * @file input_api.hpp
 * @brief Unified input API facade for Core.
 *
 * This header defines the high-level input interface that the rest of the
 * Infinity ESC pipeline uses. Core provides a HAL-based implementation,
 * while Engine can override it with a register-level implementation.
 *
 * [placeholder-version: input_api.hpp v3]
 */

#include <cstdint>

/// Top-level namespace for Infinity ESC Core.
namespace inf_esc_core {

/// Pipeline related modules.
namespace pipeline {

/// Input layer for an ESC control pipeline.
namespace input {

/**
 * @brief Initialize the active input backend.
 *
 * The Core implementation uses HAL-based backends (PWM, DShot, CAN).
 * Engine can provide its own register-level implementation and override
 * the Core version by defining INF_ESC_ENGINE_INPUT_OVERRIDE at build time
 * and supplying a replacement translation unit.
 */
void init() noexcept;

/**
 * @brief Get normalized throttle value in range [0.0f, 1.0f].
 *
 * The exact mapping and filtering depend on the active backend
 * (PWM, DShot, CAN, or Engine-specific input).
 *
 * @return Normalized throttle value.
 */
float throttle_normalized() noexcept;

/**
 * @brief Get backend-specific flags for the current input source.
 *
 * Flags are backend defined and may represent link quality,
 * failsafe state, protocol-specific error bits, etc.
 *
 * @return Bitmask of backend-specific flags.
 */
std::uint32_t flags() noexcept;

/**
 * @def INF_ESC_INPUT_PWM
 * @brief Build time switch to enable the PWM input backend in Core.
 */

/**
 * @def INF_ESC_INPUT_DSHOT
 * @brief Build time switch to enable the DShot input backend in Core.
 */

/**
 * @def INF_ESC_INPUT_CAN
 * @brief Build time switch to enable the CAN input backend in Core.
 *
 * Exactly one of these should be defined at build time when using the
 * Core HAL implementation. If none is defined, PWM is selected by
 * default inside input_api.cpp.
 */

} // namespace input
} // namespace pipeline
} // namespace inf_esc_core