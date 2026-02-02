#pragma once
/*
 * include/inf_esc_core/pipeline/api/api_commutation.hpp
 * [placeholder-version: api_commutation.hpp v2]
 *
 * Core commutation facade:
 *   - Provides a simple 6-step commutation backend.
 *   - Engine may implement its own commutation layer independently.
 *
 * Pipeline flow conceptually:
 *   input layer  -> (throttle, direction, angle, torque_limit, mode)
 *   commutation  -> per-phase PWM duties [0..1]
 *   HAL / MCU    -> timers, deadtime, gate drivers
 */

#include <cstdint>

namespace inf_esc_core::pipeline::commutation {

enum class Mode : std::uint8_t {
    SixStep = 0
};

enum class Direction : std::uint8_t {
    Forward = 0,
    Reverse = 1
};

enum class OutputMode : std::uint8_t {
    Drive = 0,   // normal drive (throttle-based)
    Brake = 1,   // active electrical brake
    Coast = 2    // freewheel, no active braking
};

/**
 * @brief Inputs from a pipeline into the commutation layer.
 *
 * All units are normalized / abstract:
 *   - throttle_norm : 0..1 (after angle / torque limiting)
 *   - theta_e_rad   : electrical angle in radians [0, 2π)
 *   - advance_deg   : timing advance (lead/lag) in degrees (may be 0)
 *   - vbus_norm     : normalized DC bus voltage [0..1] (optional)
 *
 * OutputMode:
 *   - Drive : normal commutation based on angle + throttle.
 *   - Brake : commutation layer requests active braking pattern.
 *   - Coast : ESC should freewheel (no active torque, no brake).
 */
struct CommutationInputs {
    float       throttle_norm = 0.0f;    // 0..1
    float       theta_e_rad   = 0.0f;    // [0, 2π)
    float       advance_deg   = 0.0f;    // lead/lag in degrees
    float       vbus_norm     = 1.0f;    // normalized bus [0..1]
    Direction   direction     = Direction::Forward;
    OutputMode  mode          = OutputMode::Drive;
};

/**
 * @brief Outputs from commutation layer to MCU/HAL.
 *
 * duty_a/b/c are normalized PWM duties in [0,1].
 */
struct CommutationOutputs {
    float duty_a = 0.5f;
    float duty_b = 0.5f;
    float duty_c = 0.5f;
};

/**
 * @brief One-time initialization of commutation backend.
 * Core sets default Mode::SixStep and initializes PWM HAL.
 */
void init() noexcept;

/** @brief Select commutation mode. In Core this is always SixStep. */
void set_mode(Mode mode) noexcept;

/** @brief Return current commutation mode. */
Mode current_mode() noexcept;

/**
 * @brief Push new inputs from a pipeline.
 *
 * This does not necessarily compute duties immediately; some backends
 * may cache inputs and evaluate inside update().
 */
void set_inputs(const CommutationInputs& in) noexcept;

/**
 * @brief Perform one commutation step and update duties.
 *
 * dt_s is the control-loop period in seconds.
 */
void update(float dt_s) noexcept;

/**
 * @brief Fetch last computed duties.
 */
CommutationOutputs outputs() noexcept;

} // namespace inf_esc_core::pipeline::commutation
