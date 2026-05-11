#pragma once
/**
 * @file mock_hal_apply_actuation.hpp
 * @brief Test-side mock for the platform apply-actuation HAL ABI.
 *
 * Provides only the lower HAL surface
 * (inf_esc_core_hal_apply_actuation + rev_1), so apply_actuation tests
 * can link Core's own apply_actuation_platform.cpp / apply_actuation_host_stub.cpp
 * (which provide the unified inf_esc_core_apply_actuation symbol) and
 * still observe what reaches the HAL boundary.
 *
 * [placeholder-version: mock_hal_apply_actuation.hpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_test::mock_hal_apply_actuation {

    using inf_esc_core::loop::inner::pipeline::motor::api::ActuationFrame;
    using inf_esc_core::base::u32;

    void reset() noexcept;
    u32 call_count() noexcept;
    const ActuationFrame& last_frame() noexcept;

} // namespace inf_test::mock_hal_apply_actuation
