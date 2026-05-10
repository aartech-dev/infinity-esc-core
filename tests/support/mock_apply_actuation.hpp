#pragma once
/**
 * @file mock_apply_actuation.hpp
 * @brief Test-side mock for the inner-loop apply_actuation ABI.
 *
 * Records every frame that motor_pipeline_tick pushes through the inner
 * apply_actuation surface so tests can verify what was applied.
 *
 * [placeholder-version: mock_apply_actuation.hpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_test::mock_apply_actuation {

    using inf_esc_core::loop::inner::pipeline::motor::api::ActuationFrame;
    using inf_esc_core::base::u32;

    void reset() noexcept;
    u32 call_count() noexcept;
    const ActuationFrame& last_frame() noexcept;

} // namespace inf_test::mock_apply_actuation
