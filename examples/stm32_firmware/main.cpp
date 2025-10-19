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
#include <infinity_esc_core/transform.hpp>
#include <infinity_esc_core/angle_source.hpp>
#include <infinity_esc_core/adc_watchdog.hpp>

// Telemetry & command bus
#include <infinity_esc_core/telemetry_frames.hpp>
#include <infinity_esc_core/telemetry_v2.hpp>
#include <infinity_esc_core/command_bus.hpp>

// Board abstraction (header-only, from boards/)
#include "board_common.hpp"

using namespace std::chrono_literals;

namespace hal       = infinity::esc::hal;
namespace safety_ns = infinity_esc_core;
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
  bool armed_state = false;

  // --- ADC offsets & start ---
  hal::adc_init_sync();
  hal::adc_calibrate_offsets(/*samples=*/256, /*delay_us=*/50);
  hal::adc_start();

  // --- Safety limits & init ---
  safety_ns::SafetyLimits lim{};
  lim.vbus_over_hi  = 16.5f; lim.vbus_over_lo  = 16.0f;
  lim.vbus_under_lo = 6.0f;  lim.vbus_under_hi = 6.5f;
  lim.temp_over_hi  = 95.0f; lim.temp_over_lo  = 85.0f;
  lim.n_debounce    = 8;
  safety_ns::safety_init(lim);

  // --- ADC Watchdog init (raw thresholds, simple debounce) ---
  safety_ns::AdcWdConfig awd{};
  awd.ia_min = 1;    awd.ia_max = 4094;
  awd.ib_min = 1;    awd.ib_max = 4094;
  awd.vbus_min = 1;  awd.vbus_max = 4094;
  awd.debounce = 4;
  safety_ns::adcwd_init(awd);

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

  // Angle source: open-loop align + freq ramp
  control::OpenLoopAngle theta_src({ .align_time_s=0.25f, .align_theta=0.0f,
                                     .ramp_time_s=0.50f, .f_target_hz=200.0f });
  theta_src.reset(0.0f);

  // --- Telemetry sink and command bus setup ---
  auto sink = [](const char* data, size_t n)->int {
    return static_cast<int>(std::fwrite(data, 1, n, stdout));
  };

  infinity_esc_core::CommandBus cmd;
  float g_iq_ref_cmd = 0.0f;
  float g_id_ref_cmd = 0.0f;

  cmd.set_callbacks({
    .arm = [&](){ hal::pwm_arm_outputs(true);  armed_state = true; },
    .disarm = [&](){ hal::pwm_arm_outputs(false); armed_state = false; },
    .clear_faults = [](){ safety_ns::safety_clear_latched(); safety_ns::adcwd_clear(); },
    .set_iq = [&](float v){ g_iq_ref_cmd = v; },
    .set_id = [&](float v){ g_id_ref_cmd = v; },
    .get_status = [&](){
      // Build and send both telemetry frames on request (tlm + tlm2)
      infinity_esc_core::TlmSnapshot s1{};
      auto st = safety_ns::safety_last_status();
      hal::AdcSample s{}; hal::adc_read_latest(s);
      s1.safety_ok = st.ok;
      s1.safety_latched = static_cast<uint16_t>(st.latched);
      s1.safety_instant = static_cast<uint16_t>(st.instant);
      s1.vbus_V = s.v_bus;
      s1.temp_C = s.temp_c;
      infinity_esc_core::TelemetryFrames::write_line(s1, sink);

      infinity_esc_core::Tlm2Snapshot s2{};
      s2.safety_ok = st.ok;
      s2.latched   = static_cast<uint16_t>(st.latched);
      s2.instant   = static_cast<uint16_t>(st.instant);
      s2.armed     = armed_state;
      s2.vbus_V    = s.v_bus;
      s2.temp_C    = s.temp_c;
      s2.theta_e_rad = theta_src.update(0.0f); // no advance, just read current
      s2.fe_hz       = theta_src.electrical_speed_hz();
      infinity_esc_core::TelemetryV2::write_line(s2, sink);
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
    auto st = safety_ns::safety_update(dt_s);

    // 1b) ADC Watchdog tick
    auto aw = safety_ns::adcwd_update();
    if (safety_ns::any(aw.instant)) {
      // Treat ADC WD as an immediate stop condition
      hal::pwm_arm_outputs(false);
      armed_state = false;
      ok_stable_cnt = 0;
    }

    if (!st.ok) {
      ok_stable_cnt = 0;     // reset OK window on any fault
      hal::pwm_arm_outputs(false);
      armed_state = false;
    } else if (!safety_ns::any(aw.instant)) {
      if (ok_stable_cnt < 500) ++ok_stable_cnt; // ~50 ms at 10 kHz
      if (!ready_to_arm && ok_stable_cnt >= 500) {
        ready_to_arm = true;
        hal::pwm_arm_outputs(true);
        armed_state = true;
      }
    }

    // 2) Read latest ADC snapshot
    hal::AdcSample s{}; hal::adc_read_latest(s);

    // 3) Setpoints (commandable)
    float iq_ref = g_iq_ref_cmd;
    float id_ref = g_id_ref_cmd;

    // 4) Current limiters (thermal / vbus + slew)
    auto lims = cur_lim.update_limits(/*temp_C=*/s.temp_c, /*vbus_V=*/s.v_bus);
    cur_lim.apply(iq_ref, id_ref);
    iq_ref = iq_slew.update(iq_ref, dt_s);

    // 5) Update electrical angle (open-loop align + ramp)
    const float theta_e = theta_src.update(dt_s);

    // 6) PI control (placeholder: replace iq_meas/id_meas with estimator)
    const float iq_meas = 0.0f;
    const float id_meas = 0.0f;
    const float vq = iq_pi.update(iq_ref, iq_meas, dt_s);
    const float vd = id_pi.update(id_ref, id_meas, dt_s);

    // 7) Inverse Park: (vd,vq,theta) -> (alpha,beta)
    float v_alpha = 0.0f, v_beta  = 0.0f;
    control::Park::inv(vd, vq, theta_e, v_alpha, v_beta);

    // 8) SVPWM with linear region limit (capture scale)
    float sv_scale = 1.0f;
    control::svpwm_apply_saturated(v_alpha, v_beta, s.v_bus, &sv_scale);

    // 9) Periodic telemetry (50 Hz): send tlm + tlm2 frames
    if ((ticks % 200) == 0) {
      // tlm v1
      infinity_esc_core::TlmSnapshot snap{};
      auto st2 = safety_ns::safety_last_status();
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

      // tlm2 (richer snapshot)
      infinity_esc_core::Tlm2Snapshot s2{};
      s2.safety_ok = st2.ok;
      s2.latched   = static_cast<uint16_t>(st2.latched);
      s2.instant   = static_cast<uint16_t>(st2.instant);
      s2.armed     = armed_state;
      s2.vbus_V    = s.v_bus;
      s2.temp_C    = s.temp_c;
      s2.theta_e_rad = theta_e;
      s2.fe_hz       = theta_src.electrical_speed_hz();
      s2.iq_ref_A    = iq_ref;
      s2.id_ref_A    = id_ref;
      s2.vq_cmd      = vq;
      s2.vd_cmd      = vd;
      s2.v_alpha     = v_alpha;
      s2.v_beta      = v_beta;
      s2.svpwm_scale = sv_scale;
      s2.iq_max_A    = lims.iq_max;
      s2.id_max_A    = lims.id_max;
      infinity_esc_core::TelemetryV2::write_line(s2, sink);
    }

    // 10) Optional: feed command bus from UART RX
    // Example pseudo:
    // char rxbuf[64];
    // size_t n = board::uart_read_nonblocking(rxbuf, sizeof(rxbuf));
    // if (n) { cmd.feed(rxbuf, n); }

    ++ticks;
    std::this_thread::sleep_for(100us);
  }

  return 0;
}
