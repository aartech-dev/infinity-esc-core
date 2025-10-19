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
#include <infinity_esc_core/observer.hpp>
#include <infinity_esc_core/adc_watchdog.hpp>
#include <infinity_esc_core/config_store.hpp>
#include <infinity_esc_core/current_sense.hpp>

// Telemetry & command bus
#include <infinity_esc_core/telemetry_frames.hpp>
#include <infinity_esc_core/telemetry_v2.hpp>
#include <infinity_esc_core/command_bus.hpp>

// Board abstraction (header-only, from boards/)
#include "board_common.hpp"

// Local example UART adapter
#include "uart_adapter.hpp"

using namespace std::chrono_literals;

namespace hal       = infinity::esc::hal;
namespace safety_ns = infinity_esc_core;
namespace control   = infinity_esc_core;
namespace board     = infinity::esc::board;

int main() {
  std::cout << "Infinity-ESC Core — STM32 example\n";
  std::cout << "Board: "  << board::info.name
            << "  (family: " << board::info.family << ")\n";

  // Board init and UART adapter (stdout fallback on host)
  board::init_board();
  example_uart::init();

  // Load configuration or apply defaults
  control::EscConfig cfg{};
  if (!control::cfg_load(cfg)) {
    cfg = control::cfg_defaults();
    control::cfg_save(cfg);
    std::cout << "[CFG] Defaults applied and saved.\n";
  } else {
    control::cfg_validate(cfg);
    std::cout << "[CFG] Loaded from storage.\n";
  }

  // Safe platform bring-up (outputs disarmed)
  hal::init();
  hal::gate_init();
  hal::pwm_init(/*pwm_freq_hz=*/cfg.pwm_freq_hz, /*deadtime_ns=*/cfg.deadtime_ns);
  hal::pwm_config_bkin(/*enable=*/true, /*active_high=*/true);
  hal::pwm_arm_outputs(false);
  bool armed_state = false;

  // ADC setup
  hal::adc_init_sync();
  hal::adc_calibrate_offsets(/*samples=*/256, /*inter_sample_delay_us=*/50);
  hal::adc_start();

  // Safety & ADC watchdog
  safety_ns::SafetyLimits lim{};
  lim.vbus_over_hi  = cfg.vbus_over_hi;  lim.vbus_over_lo  = cfg.vbus_over_lo;
  lim.vbus_under_lo = cfg.vbus_under_lo; lim.vbus_under_hi = cfg.vbus_under_hi;
  lim.temp_over_hi  = cfg.temp_over_hi;  lim.temp_over_lo  = cfg.temp_over_lo;
  lim.n_debounce    = 8;
  safety_ns::safety_init(lim);

  safety_ns::AdcWdConfig awd{};
  awd.ia_min = 1;    awd.ia_max = 4094;
  awd.ib_min = 1;    awd.ib_max = 4094;
  awd.vbus_min = 1;  awd.vbus_max = 4094;
  awd.debounce = 4;
  safety_ns::adcwd_init(awd);

  // Current sense configuration + auto offset calibration
  auto cs_cfg = control::board_current_sense_defaults();
  control::current_sense_init(cs_cfg, /*run_auto_calib=*/true);

  // Controllers & limiters
  control::PI iq_pi({ .kp=0.2f, .ki=150.0f, .umin=-1.0f, .umax=1.0f,
                      .aw=control::AntiWindupMode::BackCalc, .kaw=100.0f });
  control::PI id_pi({ .kp=0.2f, .ki=150.0f, .umin=-1.0f, .umax=1.0f,
                      .aw=control::AntiWindupMode::BackCalc, .kaw=100.0f });

  control::SlewLimiter iq_slew(/*up*/600.0f, /*down*/1000.0f);
  control::CurrentLimiter cur_lim(control::CurrentLimitConfig{
    .Iq_max_base=cfg.iq_max_base, .Id_max_base=cfg.id_max_base,
    .thermal=control::ThermalDerate{40,70,90,65,85,0.1f,false},
    .vbus=control::VbusFoldback{true,12.0f,6.0f},
    .alpha_smooth=0.15f
  });

  // Open-loop angle source (align + ramp) for startup
  control::OpenLoopAngle theta_ol({ .align_time_s=cfg.f_align_s, .align_theta=0.0f,
                                    .ramp_time_s=cfg.f_ramp_s,  .f_target_hz=cfg.fe_target_hz });
  theta_ol.reset(0.0f);

  // Sensorless observer (voltage model + PLL)
  control::ObserverConfig ob_cfg{};
  control::VoltageModelPLL observer(ob_cfg);
  observer.reset(/*theta0=*/0.0f, /*fe0_hz=*/0.0f);

  // Command bus (UART) + telemetry sink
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
      // tlm v1
      infinity_esc_core::TlmSnapshot s1{};
      auto st = safety_ns::safety_last_status();
      hal::AdcSample as{}; hal::adc_read_latest(as);
      s1.safety_ok     = st.ok;
      s1.safety_latched= static_cast<uint16_t>(st.latched);
      s1.safety_instant= static_cast<uint16_t>(st.instant);
      s1.vbus_V        = as.v_bus;
      s1.temp_C        = as.temp_c;
      infinity_esc_core::TelemetryFrames::write_line(s1, example_uart::sink);

      // tlm2
      infinity_esc_core::Tlm2Snapshot s2{};
      s2.safety_ok   = st.ok;
      s2.latched     = static_cast<uint16_t>(st.latched);
      s2.instant     = static_cast<uint16_t>(st.instant);
      s2.armed       = armed_state;
      s2.vbus_V      = as.v_bus;
      s2.temp_C      = as.temp_c;
      s2.theta_e_rad = observer.state().theta_e;
      s2.fe_hz       = observer.state().fe_hz;
      infinity_esc_core::TelemetryV2::write_line(s2, example_uart::sink);
    }
  });

  // Control loop
  const float ctrl_hz = 10000.0f;
  const float dt_s = 1.0f / ctrl_hz;
  uint32_t ticks = 0;

  bool ready_to_arm = false;
  uint32_t ok_stable_cnt = 0;

  bool use_observer = false;
  const auto min_ol_ticks = static_cast<uint32_t>((cfg.f_align_s + cfg.f_ramp_s) * ctrl_hz);

  while (true) {
    // 1) Safety + ADC watchdog
    auto st = safety_ns::safety_update(dt_s);
    auto aw = safety_ns::adcwd_update();
    if (safety_ns::any(aw.instant)) {
      hal::pwm_arm_outputs(false);
      armed_state = false;
      ok_stable_cnt = 0;
    }

    if (!st.ok) {
      ok_stable_cnt = 0;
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

    // 2b) Convert raw ADC to physical phase currents
    const auto i_ph = control::current_sense_from_adc(s);

    // 2c) Clarke to alpha/beta
    float i_alpha = 0.0f, i_beta = 0.0f;
    control::Clarke::to_alpha_beta(i_ph.ia_A, i_ph.ib_A, i_alpha, i_beta);

    // 3) Reference inputs (commandable)
    float iq_ref = g_iq_ref_cmd;
    float id_ref = g_id_ref_cmd;

    // 4) Limiters
    auto lims = cur_lim.update_limits(/*temperature_C=*/s.temp_c, /*vbus_V=*/s.v_bus);
    cur_lim.apply(iq_ref, id_ref);
    iq_ref = iq_slew.update(iq_ref, dt_s);

    // 5) PI control using measured dq currents
    // For PI, we need dq-measured currents -> Park(i_alpha, i_beta, theta)
    // We'll compute theta first using OL/observer selection, then PI.

    // Angle selection / handover
    if (!use_observer) {
      if (ticks >= min_ol_ticks && s.v_bus >= 3.0f) { // basic enable guard
        use_observer = true;
        observer.reset(theta_ol.update(0.0f), cfg.fe_target_hz);
      }
    }

    float theta_e = use_observer ? observer.state().theta_e : theta_ol.update(dt_s);

    // Measured dq from currents
    float id_meas = 0.0f, iq_meas = 0.0f;
    control::Park::to_dq(i_alpha, i_beta, theta_e, id_meas, iq_meas);

    // PI control
    const float vq_cmd = iq_pi.update(iq_ref, iq_meas, dt_s);
    const float vd_cmd = id_pi.update(id_ref, id_meas, dt_s);

    // Observer update if enabled (needs αβ voltages actually applied)
    float v_alpha = 0.0f, v_beta  = 0.0f;
    control::Park::inv(vd_cmd, vq_cmd, theta_e, v_alpha, v_beta);

    if (use_observer) {
      theta_e = observer.update(v_alpha, v_beta, i_alpha, i_beta, s.v_bus, dt_s);
    }

    // SVPWM with linear region limit
    float sv_scale = 1.0f;
    control::svpwm_apply_saturated(v_alpha, v_beta, s.v_bus, &sv_scale);

    // Periodic telemetry (50 Hz): tlm + tlm2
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
      snap.vq_cmd   = vq_cmd;
      snap.vd_cmd   = vd_cmd;
      infinity_esc_core::TelemetryFrames::write_line(snap, example_uart::sink);

      // tlm2
      infinity_esc_core::Tlm2Snapshot s2{};
      s2.safety_ok = st2.ok;
      s2.latched   = static_cast<uint16_t>(st2.latched);
      s2.instant   = static_cast<uint16_t>(st2.instant);
      s2.armed     = armed_state;
      s2.vbus_V    = s.v_bus;
      s2.temp_C    = s.temp_c;
      s2.theta_e_rad = theta_e;
      s2.fe_hz       = use_observer ? observer.state().fe_hz : theta_ol.electrical_speed_hz();
      s2.iq_ref_A    = iq_ref;
      s2.id_ref_A    = id_ref;
      s2.vq_cmd      = vq_cmd;
      s2.vd_cmd      = vd_cmd;
      s2.v_alpha     = v_alpha;
      s2.v_beta      = v_beta;
      s2.svpwm_scale = sv_scale;
      s2.iq_max_A    = lims.iq_max;
      s2.id_max_A    = lims.id_max;
      infinity_esc_core::TelemetryV2::write_line(s2, example_uart::sink);
    }

    // Command RX (UART adapter; nonblocking)
    char rxbuf[96];
    const size_t n = example_uart::read_nonblocking(rxbuf, sizeof(rxbuf));
    if (n) { cmd.feed(rxbuf, n); }

    ++ticks;
    std::this_thread::sleep_for(100us);
  }

  return 0;
}
