#pragma once
/**
 * @file board_remora_at32f421.hpp
 * @brief Remora AT32F421 board header (stub).
 *
 * This header intentionally avoids defining the same symbols as the generic
 * facade in board_common.hpp (e.g., `board::info`, `init_board()`), so the
 * inline defaults remain valid. When real Remora support is completed, this
 * file can provide non-inline definitions to override those defaults via ODR.
 *
 * The placeholders below document likely pin maps and scaling constants.
 */

#include <cstdint>

namespace infinity::esc::board::remora {

  /** Likely GPIO/pin placeholders for PWM and ADC (to be finalized). */
  struct PinMap {
    // PWM phases (timer channels) — examples, adjust to real design.
    // e.g., TIM1_CH1/CH1N, CH2/CH2N, CH3/CH3N on Remora
    int pwm_ah = -1;
    int pwm_al = -1;
    int pwm_bh = -1;
    int pwm_bl = -1;
    int pwm_ch = -1;
    int pwm_cl = -1;

    // ADC channels for phase currents and bus voltage
    int adc_ia = -1;
    int adc_ib = -1;
    int adc_vbus = -1;
    int adc_ntc  = -1;

    // UART pins (TX/RX) if needed for telemetry
    int uart_tx = -1;
    int uart_rx = -1;

    // BKIN / comparator fault input
    int bkin = -1;
  };

  /** Electrical scaling placeholders (refines current/voltage from raw ADC). */
  struct Scaling {
    // Shunt/gain mapping for phase/ibus currents (A per ADC-LSB or per volt)
    float ia_A_per_lsb = 0.0f;
    float ib_A_per_lsb = 0.0f;

    // DC bus voltage scaling (V per ADC-LSB)
    float vbus_V_per_lsb = 0.0f;

    // NTC conversion constants could live here if board specific
    float ntc_k = 0.0f;
  };

  /** Default (unset) instances — real values to be provided later. */
  inline constexpr PinMap   pins{};
  inline constexpr Scaling  scale{};

} // namespace infinity::esc::board::remora
