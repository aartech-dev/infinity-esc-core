#include <iostream>
#include <thread>
#include <chrono>
#include <cstdio>

// Core HAL & control/safety modules
#include <infinity_esc_core/hal_stm32.hpp>
#include <infinity_esc_core/safety.hpp>
#include <infinity_esc_core/svpwm.hpp>
#include <infinity_esc_core/pi.hpp>
#include <infinity_esc_core/limiters.hpp>
#include <infinity_esc_core/current_limit.hpp>
#include <infinity_esc_core/telemetry_frames.hpp>
#include <infinity_esc_core/command_bus.hpp>

// Board abstraction (header-only, from boards/)
#include "board_common.hpp"

using namespace std::chrono_literals;

namespace hal       = infinity::esc::hal;
namespace safety    = infinity_esc_core;
namespace control   = infinity_esc_core;
namespace board     = infinity::esc::board;

int main() {
  std::cout << "Infinity-ESC Core — STM32 example\n";

  // Board info & init (pins, clocks, AF mux done in board layer)
  std::cout << "Board: "  << board::info.name
            << "  (family: " << board::info.family << ")\n";
  board::init_board();

  // --- Platform bring-up (safe: outputs disarmed) ---
  hal::init();
  hal::gate_init();
  hal::pwm_init(/*pwm_freq_hz=*/20000, /*deadtime_ns=*/300);
  hal::pwm_config_bkin(/*enable=*/true, /*active_high=*/true);
  hal::pwm_arm_outputs(false);

  // --- ADC offsets & start ---
  hal::adc_init_sync();
  hal::adc_calibrate_offsets(/*samples=*/256, /*delay_us=*/50);
  hal::adc_start();

  // --- Safety limits & init ---
  safety::SafetyLimits lim{};
  lim.vbus_over_hi  = 16.5f; lim.vbus_over_lo  = 16.0f;
  lim.vbus_under_lo = 6.0f;  lim.vbus_under_hi = 6.5f;
  lim.temp_over_hi  = 95.0f; lim.temp_over_lo  = 85.0f;
  lim.n_debounce    = 8;
  safety::safety_init(lim);

  // --- Controllers & limiters (example gains; tune on hardware) ---
  control::PI iq_pi({ .kp=0.2f, .ki=150.0f, .umin=-1.0f, .umax=1.0f,
                      .aw=control::AntiWindupMode::BackCalc, .kaw=100.0f });
  control::PI id_pi({ .kp=0.2f, .ki=150.0f, .umin=-1.0f, .umax=1.0f,
                      .aw=control::AntiWindupMode::BackCalc, .kaw=100.0f });

  control::SlewLimiter iq_slew(/*up*/600.0f, /*down*/1000.0f);
  control::CurrentLimiter cur_lim(control::CurrentLimitConfig{
    .Iq_max_base=25.0f, .Id_max_base=5.0f,
    .thermal=control::ThermalDerate{40,70,90,65,85,0.1f,false},
    .vbus=control::VbusFoldback{true,12.0f,6.0f},
    .alpha_smooth=0.15f
  });

  // Optional soft-start target for current
  control::SoftStartRamp ssr;
  ssr.configure(control::RampMode::Linear, /*duration_s=*/0.25f);
  ssr.start(/*target=*/0.0f, /*y_start=*/0.0f);

  // --- Telemetry sink and command bus setup ---
  auto sink = [](const char* data, size_t n)->int {
    return static_cast<int>(std::fwrite(data, 1, n, stdout));
  };

  infinity_esc_core::CommandBus cmd;
  float g_iq_ref_cmd = 0.0f;
  float g_id_ref_cmd = 0.0f;

  cmd.set_callbacks({
    .arm = [](){ hal::pwm_arm_outputs(true); },
    .disarm = [](){ hal::pwm_arm_outputs(false); },
    .clear_faults = [](){ safety::safety_clear_latched(); },
    .set_iq = [&](float v){ g_iq_ref_cmd = v; },
    .set_id = [&](float v){ g_id_ref_cmd = v; },
    .get_status = [&](){
      infinity_esc_core::TlmSnapshot snap{};
      auto st = safety::safety_last_status();
      hal::AdcSample s{}; hal::adc_read_latest(s);
      snap.safety_ok = st.ok;
      snap.safety_latched = static_cast<uint16_t>(st.latched);
      snap.safety_instant = static_cast<uint16_t>(st.instant);
      snap.vbus_V = s.v_bus;
      snap.temp_C = s.temp_c;
      infinity_esc_core::TelemetryFrames::write_line(snap, sink);
    }
  });

  // --- Example control loop (replace with your scheduler/timer) ---
  const float dt_s = 1.0f / 10000.0f; // 10 kHz control tick
  uint32_t ticks = 0;

  // Commissioning: leave outputs disarmed until first OK window elapsed
  bool ready_to_arm = false;
  uint32_t ok_stable_cnt = 0;

  while (true) {
    // 1) Safety tick
    auto st = safety::safety_update(dt_s);
    if (!st.ok) {
      ok_stable_cnt = 0;     // reset OK window on any fault
      hal::pwm_arm_outputs(false);
    } else {
      if (ok_stable_cnt < 500) ++ok_stable_cnt; // ~50 ms at 10 kHz
      if (!ready_to_arm && ok_stable_cnt >= 500) {
        ready_to_arm = true;
        hal::pwm_arm_outputs(true);
      }
    }

    // 2) Read latest ADC snapshot
    hal::AdcSample s{}; hal::adc_read_latest(s);

    // 3) Setpoints (commandable)
    float iq_ref = g_iq_ref_cmd;
    float id_ref = g_id_ref_cmd;

    // Optional soft start ramp on iq_ref
    if (ssr.active()) {
      ssr.set_start_reference(0.0f);
      iq_ref = ssr.update(dt_s);
    }

    // 4) Current limiters (thermal / vbus + slew)
    auto lims = cur_lim.update_limits(/*temp_C=*/s.temp_c, /*vbus_V=*/s.v_bus);
    cur_lim.apply(iq_ref, id_ref);
    iq_ref = iq_slew.update(iq_ref, dt_s);

    // 5) PI control (placeholder: replace iq_meas/id_meas with estimator)
    const float iq_meas = 0.0f;
    const float id_meas = 0.0f;
    const float vq = iq_pi.update(iq_ref, iq_meas, dt_s);
    const float vd = id_pi.update(id_ref, id_meas, dt_s);

    // 6) Inverse Park placeholder: alpha=vd, beta=vq (until angle/observer online)
    float v_alpha = vd;
    float v_beta  = vq;

    // 7) SVPWM with linear region limit
    control::svpwm_apply_saturated(v_alpha, v_beta, s.v_bus, /*out_scale=*/nullptr);

    // 8) Periodic telemetry (50 Hz)
    if ((ticks % 200) == 0) {
      infinity_esc_core::TlmSnapshot snap{};
      auto st2 = safety::safety_last_status();
      snap.safety_ok = st2.ok;
      snap.safety_latched = static_cast<uint16_t>(st2.latched);
      snap.safety_instant = static_cast<uint16_t>(st2.instant);
      snap.vbus_V = s.v_bus;
      snap.temp_C = s.temp_c;
      snap.iq_max_A = lims.iq_max;
      snap.id_max_A = lims.id_max;
      snap.scale_T  = lims.scale_thermal;
      snap.scale_V  = lims.scale_vbus;
      snap.iq_ref_A = iq_ref;
      snap.id_ref_A = id_ref;
      snap.vq_cmd   = vq;
      snap.vd_cmd   = vd;
      infinity_esc_core::TelemetryFrames::write_line(snap, sink);
    }

    // 9) Optional: feed command bus from UART RX
    // Example pseudo:
    // char rxbuf[64];
    // size_t n = board::uart_read_nonblocking(rxbuf, sizeof(rxbuf));
    // if (n) { cmd.feed(rxbuf, n); }

    ++ticks;
    std::this_thread::sleep_for(100us);
  }

  return 0;
}
