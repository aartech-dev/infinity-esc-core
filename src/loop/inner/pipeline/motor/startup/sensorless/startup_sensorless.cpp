/*
 * @file startup_sensorless.cpp
 * @brief Sensorless startup module (open-loop ramp + BEMF lock).
 *
 * [placeholder-version: startup_sensorless.cpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/startup/sensorless/api/api_startup_sensorless.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace startup_api = inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

extern "C" {
  void inf_esc_core_motor_scheme_step(
      const motor_api::InputSnapshot* in,
      const motor_api::SensorsSnapshot* s,
      const motor_api::ControlSnapshot* c,
      motor_api::ActuationFrame* out_frame) noexcept;
}

namespace {

struct StartupSensorlessRuntime {
  startup_api::StartupSensorlessState state = startup_api::StartupSensorlessState::idle;
  motor_api::u32 ticks_in_state = 0;
  motor_api::u16 ramp_step = 0;
  motor_api::u32 comm_tick = 0;
  motor_api::u32 comm_period_ticks = 0;
  motor_api::u16 duty_q15 = 0;
  motor_api::u8 sector = 0;
  motor_api::u8 prev_sector = 0;
  motor_api::u16 bemf_lock_count = 0;
  motor_api::u32 bemf_ticks = 0;
};

static StartupSensorlessRuntime g_rt{};

static constexpr motor_api::u16 kMaxQ15 = 32767;

static inline motor_api::u16 q15_mul(motor_api::u16 a, motor_api::u16 b) noexcept {
  const motor_api::u32 prod = static_cast<motor_api::u32>(a) * static_cast<motor_api::u32>(b);
  return static_cast<motor_api::u16>(prod >> 15);
}

static inline motor_api::u16 clamp_q15(motor_api::u32 v) noexcept {
  return (v > static_cast<motor_api::u32>(kMaxQ15)) ? kMaxQ15 : static_cast<motor_api::u16>(v);
}

static inline void fill_floating(motor_api::ActuationFrame& f) noexcept {
  f = motor_api::ActuationFrame{};
  f.mode = motor_api::ActuationMode::floating;
  f.phase.a = motor_api::PhaseDrive::floating;
  f.phase.b = motor_api::PhaseDrive::floating;
  f.phase.c = motor_api::PhaseDrive::floating;
  f.phase._reserved0 = 0;
  f.duty_q15 = 0;
  f._reserved = 0;
  f.flags = 0;
}

static inline bool cfg_enabled(const cfg_api::MotorStartupSensorlessConfig* cfg) noexcept {
  if (!cfg) {
    return false;
  }
  return (cfg->startup_sensorless_flags & cfg_api::kStartupSensorlessFlagEnable) != 0u;
}

static inline void reset_runtime() noexcept {
  g_rt = StartupSensorlessRuntime{};
}

static inline void advance_open_loop(
    const cfg_api::MotorStartupSensorlessConfig* cfg) noexcept {
  if (!cfg) {
    return;
  }

  g_rt.comm_tick++;
  if (g_rt.comm_period_ticks == 0) {
    g_rt.comm_period_ticks = 1;
  }
  if (g_rt.comm_tick < g_rt.comm_period_ticks) {
    return;
  }

  g_rt.comm_tick = 0;
  g_rt.sector = static_cast<motor_api::u8>((g_rt.sector + 1u) % 6u);

  if (g_rt.ramp_step < cfg->startup_sensorless_ramp_steps) {
    g_rt.ramp_step++;

    if (cfg->startup_sensorless_comm_period_start_ticks <= cfg->startup_sensorless_comm_period_end_ticks) {
      g_rt.comm_period_ticks += cfg->startup_sensorless_comm_period_step_ticks;
    } else {
      if (g_rt.comm_period_ticks > cfg->startup_sensorless_comm_period_step_ticks) {
        g_rt.comm_period_ticks -= cfg->startup_sensorless_comm_period_step_ticks;
      }
    }

    if (cfg->startup_sensorless_duty_start_q15 <= cfg->startup_sensorless_duty_end_q15) {
      g_rt.duty_q15 = clamp_q15(static_cast<motor_api::u32>(g_rt.duty_q15) +
                                static_cast<motor_api::u32>(cfg->startup_sensorless_duty_step_q15));
    } else {
      if (g_rt.duty_q15 > cfg->startup_sensorless_duty_step_q15) {
        g_rt.duty_q15 = static_cast<motor_api::u16>(g_rt.duty_q15 - cfg->startup_sensorless_duty_step_q15);
      }
    }
  }
}

static inline void update_bemf_lock(
    const cfg_api::MotorStartupSensorlessConfig* cfg,
    const motor_api::SensorsSnapshot* s) noexcept {
  if (!cfg) {
    return;
  }
  g_rt.bemf_ticks++;
  if (!s) {
    return;
  }
  if (s->sector_0_5 != g_rt.prev_sector) {
    if (g_rt.bemf_ticks >= cfg->startup_sensorless_bemf_min_period_ticks) {
      g_rt.bemf_lock_count++;
    } else {
      g_rt.bemf_lock_count = 0;
    }
    g_rt.prev_sector = s->sector_0_5;
    g_rt.bemf_ticks = 0;
  }
}

} // namespace

extern "C" {

void inf_esc_core_motor_startup_sensorless_api_rev_1() noexcept {}

void inf_esc_core_motor_startup_sensorless_init() noexcept {
  reset_runtime();
}

void inf_esc_core_motor_startup_sensorless_tick(
    const startup_api::MotorStartupSensorlessConfig* cfg,
    const startup_api::InputSnapshot* in,
    const startup_api::SensorsSnapshot* s,
    const startup_api::ControlSnapshot* c,
    const startup_api::AdcInputSnapshot* /*adc*/,
    startup_api::ActuationFrame* out_frame,
    startup_api::StartupSensorlessStatus* out_status) noexcept {

  if (!out_frame || !out_status) {
    return;
  }

  out_status->startup_sensorless_active = 0;
  out_status->startup_sensorless_handoff_ready = 0;
  out_status->startup_sensorless_flags = cfg ? cfg->startup_sensorless_flags : 0;

  if (!cfg_enabled(cfg) || !in || !c) {
    reset_runtime();
    out_status->state = startup_api::StartupSensorlessState::idle;
    fill_floating(*out_frame);
    return;
  }

  if (in->command_q15 == 0 || c->drive_q15 == 0) {
    reset_runtime();
    out_status->state = startup_api::StartupSensorlessState::idle;
    fill_floating(*out_frame);
    return;
  }

  out_status->startup_sensorless_active = 1;

  switch (g_rt.state) {
    case startup_api::StartupSensorlessState::idle:
      g_rt.state = startup_api::StartupSensorlessState::align;
      g_rt.ticks_in_state = 0;
      g_rt.ramp_step = 0;
      g_rt.comm_tick = 0;
      g_rt.comm_period_ticks = cfg->startup_sensorless_comm_period_start_ticks;
      g_rt.duty_q15 = cfg->startup_sensorless_duty_start_q15;
      g_rt.sector = 0;
      g_rt.prev_sector = 0;
      g_rt.bemf_lock_count = 0;
      g_rt.bemf_ticks = 0;
      break;

    case startup_api::StartupSensorlessState::align:
      g_rt.ticks_in_state++;
      if (g_rt.ticks_in_state >= cfg->startup_sensorless_align_ticks) {
        g_rt.state = startup_api::StartupSensorlessState::open_loop;
        g_rt.ticks_in_state = 0;
      }
      break;

    case startup_api::StartupSensorlessState::open_loop:
      g_rt.ticks_in_state++;
      advance_open_loop(cfg);
      if (cfg->startup_sensorless_ramp_steps == 0 || g_rt.ramp_step >= cfg->startup_sensorless_ramp_steps) {
        g_rt.state = startup_api::StartupSensorlessState::bemf_lock;
        g_rt.ticks_in_state = 0;
        g_rt.bemf_lock_count = 0;
        g_rt.bemf_ticks = 0;
      }
      break;

    case startup_api::StartupSensorlessState::bemf_lock:
      g_rt.ticks_in_state++;
      advance_open_loop(cfg);
      update_bemf_lock(cfg, s);

      if (cfg->startup_sensorless_bemf_lock_count == 0) {
        g_rt.state = startup_api::StartupSensorlessState::handoff;
      } else if (g_rt.bemf_lock_count >= cfg->startup_sensorless_bemf_lock_count) {
        g_rt.state = startup_api::StartupSensorlessState::handoff;
      } else if (cfg->startup_sensorless_bemf_timeout_ticks > 0 &&
                 g_rt.ticks_in_state >= cfg->startup_sensorless_bemf_timeout_ticks) {
        g_rt.state = startup_api::StartupSensorlessState::align;
        g_rt.ticks_in_state = 0;
        g_rt.ramp_step = 0;
        g_rt.comm_tick = 0;
        g_rt.comm_period_ticks = cfg->startup_sensorless_comm_period_start_ticks;
        g_rt.duty_q15 = cfg->startup_sensorless_duty_start_q15;
        g_rt.sector = 0;
        g_rt.bemf_lock_count = 0;
        g_rt.bemf_ticks = 0;
      }
      break;

    case startup_api::StartupSensorlessState::handoff:
      out_status->startup_sensorless_active = 0;
      out_status->startup_sensorless_handoff_ready = 1;
      out_status->state = startup_api::StartupSensorlessState::handoff;
      fill_floating(*out_frame);
      reset_runtime();
      return;
  }

  out_status->state = g_rt.state;

  motor_api::ActuationFrame f{};
  motor_api::SensorsSnapshot fake_s{};
  fake_s.sector_0_5 = g_rt.sector;
  fake_s.flags = 0;
  fake_s.angle_q16 = 0;
  fake_s.angle_valid = 0;
  fake_s._reserved0 = 0;

  inf_esc_core_motor_scheme_step(in, &fake_s, c, &f);

  const motor_api::u16 base_duty = (g_rt.state == startup_api::StartupSensorlessState::align)
      ? cfg->startup_sensorless_align_duty_q15
      : g_rt.duty_q15;
  const motor_api::u16 scaled = q15_mul(base_duty, c->drive_q15);

  f.mode = motor_api::ActuationMode::drive;
  f.duty_q15 = scaled;
  *out_frame = f;
}

} // extern "C"
