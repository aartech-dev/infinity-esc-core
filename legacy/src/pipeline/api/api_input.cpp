/*
* @file input_api.cpp
 * @brief HAL level implementation of the unified input API for Core.
 *
 * This translation unit provides the default, HAL based implementation of
 * the input API (PWM, DShot, CAN). Engine can override this file by defining
 * INF_ESC_ENGINE_INPUT_OVERRIDE at build time and providing its own
 * input_api implementation in the Engine repository.
 *
 * [placeholder-version: input_api.cpp v3]
 */

#include <inf_esc_core/pipeline/api/api_input.hpp>
#include <inf_esc_core/pipeline/input/input_pwm.hpp>
#include <inf_esc_core/pipeline/input/input_dshot.hpp>
#include <inf_esc_core/pipeline/input/input_can.hpp>

namespace inf_esc_core::pipeline::input {

#if !defined(INF_ESC_INPUT_PWM) && \
!defined(INF_ESC_INPUT_DSHOT) && \
!defined(INF_ESC_INPUT_CAN)
#  warning "No Core HAL input backend selected; defaulting to PWM"
#  define INF_ESC_INPUT_PWM 1
#endif

#ifndef INF_ESC_ENGINE_INPUT_OVERRIDE

void init() noexcept {
#if defined(INF_ESC_INPUT_DSHOT)
    dshot_backend::init();
#elif defined(INF_ESC_INPUT_CAN)
    can_backend::init();
#else
    pwm_backend::init();
#endif
}

float throttle_normalized() noexcept {
#if defined(INF_ESC_INPUT_DSHOT)
    return dshot_backend::throttle_normalized();
#elif defined(INF_ESC_INPUT_CAN)
    return can_backend::throttle_normalized();
#else
    return pwm_backend::throttle_normalized();
#endif
}

std::uint32_t flags() noexcept {
#if defined(INF_ESC_INPUT_DSHOT)
    return static_cast<std::uint32_t>(dshot_backend::flags());
#elif defined(INF_ESC_INPUT_CAN)
    return static_cast<std::uint32_t>(can_backend::flags());
#else
    return static_cast<std::uint32_t>(pwm_backend::flags());
#endif
}

#endif // INF_ESC_ENGINE_INPUT_OVERRIDE

} // namespace inf_esc_core::pipeline::input
