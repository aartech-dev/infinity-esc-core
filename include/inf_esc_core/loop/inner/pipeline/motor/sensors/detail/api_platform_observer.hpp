#pragma once
/**
 * @file api_platform_observer.hpp
 * @brief Platform ABI for sensorless observer input (Core, detail).
 *
 * Implementations are provided by the board or MCU repo (platform layer).
 * This header is for the observer backend TU only and is not a pipeline contract.
 *
 * [placeholder-version: api_platform_observer.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

// Reject empty -DINF_ESC_PLATFORM_HAL= : defined() above accepts an empty
// expansion which would silently link with no HAL identity. Stringify and
// require a non-empty literal at compile time.
#define INF_ESC_DETAIL_HAL_TOKEN_(x) #x
#define INF_ESC_DETAIL_HAL_TOKEN(x) INF_ESC_DETAIL_HAL_TOKEN_(x)
static_assert(sizeof(INF_ESC_DETAIL_HAL_TOKEN(INF_ESC_PLATFORM_HAL)) > 1,
    "INF_ESC_PLATFORM_HAL must be a non-empty identifier (e.g. -DINF_ESC_PLATFORM_HAL=<mcu_family_id>; the literal is opaque to Core).");
#undef INF_ESC_DETAIL_HAL_TOKEN
#undef INF_ESC_DETAIL_HAL_TOKEN_

namespace inf_esc_core::loop::inner::pipeline::motor::sensors::detail {

  using base::u16;

  struct ObserverSample {
    float v_alpha = 0.0f;
    float v_beta = 0.0f;
    float i_alpha = 0.0f;
    float i_beta = 0.0f;
    float vbus = 0.0f;
    float dt_s = 0.0f;
    u16 flags = 0;
    u16 _reserved0 = 0;
  };

  struct ObserverConfig {
    float Rs = 0.100f;
    float Ld = 0.00006f;
    float Lq = 0.00006f;
    float Ke = 0.020f;
    float pole_pairs = 1.0f;
    float i_lpf_tau_s = 0.00005f;
    float emf_lpf_tau_s = 0.00005f;
    float pll_kp = 200.0f;
    float pll_ki = 2000.0f;
    float fe_min_hz = 0.0f;
    float fe_max_hz = 1500.0f;
    float vbus_min_enable = 3.0f;
  };

  static_assert(sizeof(ObserverSample) == 28,
      "ObserverSample ABI size must be 28 bytes; bump rev symbol on intentional change");
  static_assert(alignof(ObserverSample) == 4,
      "ObserverSample must be 4-byte aligned to match wire layout");
  static_assert(sizeof(ObserverConfig) == 48,
      "ObserverConfig ABI size must be 48 bytes; bump rev symbol on intentional change");
  static_assert(alignof(ObserverConfig) == 4,
      "ObserverConfig must be 4-byte aligned to match wire layout");

  extern "C" {

  // Link-time revision gate for platform observer ABI rev 1.
  void inf_esc_core_hal_observer_api_rev_1() noexcept;

  // Initialize observer input capture at platform level.
  void inf_esc_core_hal_observer_init() noexcept;

  // Optional config provider. Platform should fill all fields it knows.
  void inf_esc_core_hal_observer_get_config(ObserverConfig* out) noexcept;

  // Fill latest observer sample (non-blocking).
  void inf_esc_core_hal_observer_sample(ObserverSample* out) noexcept;

  } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::sensors::detail
