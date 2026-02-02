#pragma once
/*
 * @file input_can.hpp
 * @brief HAL-level CAN input backend for Core.
 *
 * Provides normalized throttle from a CAN frame using only HAL hooks.
 * The HAL layer is responsible for receiving and decoding CAN payloads.
 *
 * [placeholder-version: input_can.hpp v2]
 */

#include <cstdint>

namespace inf_esc_core::pipeline::input::can_backend {

/**
 * @brief Initialize CAN input backend.
 *
 * Configures HAL CAN interface to start receiving throttle frames.
 */
void init() noexcept;

/**
 * @brief Get normalized throttle value.
 *
 * Returns last known throttle in [0.0 .. 1.0].
 * A fresh value is read from the HAL if available.
 *
 * @return Normalized throttle value.
 */
float throttle_normalized() noexcept;

/**
 * @brief Optional backend-specific flags.
 *
 * Flags may indicate protocol states or error conditions.
 *
 * @return Bitmask of flags.
 */
std::uint32_t flags() noexcept;

} // namespace inf_esc_core::pipeline::input::can_backend
