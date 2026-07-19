#pragma once
/**
 * @file api_platform_faults.hpp
 * @brief Board-level hardware fault signals (Core platform ABI).
 *
 * This header defines a minimal C ABI for fast hardware "trip" signals.
 * Implementations are provided by the board/MCU repo (platform layer).
 *
 * [placeholder-version: api_platform_faults.hpp v4]
 */

#include <inf_esc_core/base/types.hpp>

extern "C" {

/**
 * @brief Link-time revision gate for platform faults ABI rev 1.
 *
 * The board/MCU repo must define this symbol.
 */
void inf_esc_core_hal_faults_api_rev_1() noexcept;

/**
 * @brief Returns 1 if hardware PWM break (BKIN) is latched, otherwise 0.
 */
inf_esc_core::base::u8 inf_esc_core_hal_fault_bkin_latched() noexcept;

/**
 * @brief Returns 1 if gate driver nFAULT pin is active, otherwise 0.
 */
inf_esc_core::base::u8 inf_esc_core_hal_fault_gate_active() noexcept;

/**
 * @brief Returns 1 if the host-link / update-tune channel (e.g. the WiFi-link
 *        dongle, serial host) is detected as present/active, otherwise 0.
 *
 * Board-optional: the Core safety TU provides a weak default returning 0, so a
 * board with no host-link presence hardware links without change. A board that
 * can sense the link (UART activity / dongle-present signal) overrides it. The
 * host-link safety detector forces the motor to a safe stop while this reports
 * present, so the motor never spins while an update/tune channel is live.
 */
inf_esc_core::base::u8 inf_esc_core_hal_host_link_present() noexcept;

} // extern "C"
