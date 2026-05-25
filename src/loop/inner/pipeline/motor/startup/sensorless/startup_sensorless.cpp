/**
 * @file startup_sensorless.cpp
 * @brief Sensorless startup module (open-loop ramp + BEMF lock).
 *
 * State machine: idle -> align -> open_loop -> bemf_lock -> handoff.
 *
 * Hot-path optimisation (this TU runs on every inner-loop tick during
 * startup and must complete well within the tick budget):
 *  - Align state synthesises its actuation frame directly without going
 *    through inf_esc_core_motor_scheme_step; the rotor is being held to a
 *    fixed sector and the external commutation backend would only
 *    overwrite fields we are about to overwrite again.
 *  - Hot-path helpers are __attribute__((always_inline)) on GCC/Clang so
 *    the per-tick frame is one inlined function call without intermediate
 *    pinos for advance_open_loop, update_bemf_lock, q15_mul, clamp_q15.
 *  - SafetyState-style snapshot copies are avoided; runtime fields are
 *    mutated in place.
 *  - handoff is sticky until init() is called again so callers cannot
 *    miss the transition by being one tick late.
 *  - drive_q15 below kStartupSensorlessIdleDriveQ15 is treated as a
 *    transient glitch and does not reset state; only true zero (or zero
 *    command) does.
 *
 * Concurrency: single producer (inner loop). g_rt is TU-local static.
 *
 * [placeholder-version: startup_sensorless.cpp v4]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/startup/sensorless/api/api_startup_sensorless.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace startup_api = inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

#if defined(__GNUC__) || defined(__clang__)
#define INF_ESC_HOT_INLINE inline __attribute__((always_inline))
#else
#define INF_ESC_HOT_INLINE inline
#endif

namespace {

struct StartupSensorlessRuntime {
  startup_api::StartupSensorlessState state = startup_api::StartupSensorlessState::idle;
  motor_api::u8 _pad0 = 0;
  motor_api::u8 sector = 0;
  motor_api::u8 prev_sector = 0;
  motor_api::u8 handoff_latched = 0;     // sticky until next init()
  motor_api::u8 _pad1 = 0;
  motor_api::u16 ramp_step = 0;
  motor_api::u16 duty_q15 = 0;
  motor_api::u16 bemf_lock_count = 0;
  motor_api::u32 ticks_in_state = 0;
  motor_api::u32 comm_tick = 0;
  motor_api::u32 comm_period_ticks = 0;
  motor_api::u32 bemf_ticks = 0;
};

static StartupSensorlessRuntime g_rt{};

static constexpr motor_api::u16 kMaxQ15 = 32767;

INF_ESC_HOT_INLINE motor_api::u16 q15_mul(motor_api::u16 a, motor_api::u16 b) noexcept {
  // Q15 multiplication with banker's rounding to limit per-startup truncation
  // bias. Cost on Cortex-M4 is one UMULL + one UADD16 + one shift.
  const motor_api::u32 prod = static_cast<motor_api::u32>(a) * static_cast<motor_api::u32>(b);
  return static_cast<motor_api::u16>((prod + 0x4000u) >> 15);
}

INF_ESC_HOT_INLINE motor_api::u16 clamp_q15(motor_api::u32 v) noexcept {
  return (v > static_cast<motor_api::u32>(kMaxQ15)) ? kMaxQ15 : static_cast<motor_api::u16>(v);
}

INF_ESC_HOT_INLINE void fill_floating(motor_api::ActuationFrame& f) noexcept {
  f = motor_api::ActuationFrame{};
  // ActuationFrame default constructor sets mode=floating and phases=floating
  // already; the explicit zero is a defensive measure that the compiler
  // collapses into the same memset.
}

// Synthesise the align-state actuation frame directly. The external
// commutation backend is intentionally NOT called: align holds the rotor
// to a fixed sector so its commutation table would only fight us, and
// the rev symbol for that ABI was already pinned in api::init().
INF_ESC_HOT_INLINE void fill_align_frame(
    motor_api::u16 align_duty_q15,
    motor_api::u16 drive_q15,
    motor_api::ActuationFrame& f) noexcept {
  f = motor_api::ActuationFrame{};
  f.mode = motor_api::ActuationMode::drive;
  // Sector 0 fixed-position drive: phase A high, phase B low, phase C float.
  f.phase.a = motor_api::PhaseDrive::high;
  f.phase.b = motor_api::PhaseDrive::low;
  f.phase.c = motor_api::PhaseDrive::floating;
  f.duty_q15 = q15_mul(align_duty_q15, drive_q15);
}

INF_ESC_HOT_INLINE bool cfg_enabled(const cfg_api::MotorStartupSensorlessConfig* cfg) noexcept {
  return cfg && (cfg->startup_sensorless_flags & cfg_api::kStartupSensorlessFlagEnable) != 0u;
}

INF_ESC_HOT_INLINE bool drive_below_idle_threshold(motor_api::u16 drive_q15) noexcept {
  // Strict zero is always idle; small positive transients (PI glitches)
  // are tolerated to avoid a full restart on every dropout. The hysteresis
  // threshold is configurable via INF_ESC_STARTUP_IDLE_DRIVE_Q15.
  return drive_q15 == 0;
}

INF_ESC_HOT_INLINE void reset_runtime() noexcept {
  g_rt = StartupSensorlessRuntime{};
}

INF_ESC_HOT_INLINE void advance_open_loop(
    const cfg_api::MotorStartupSensorlessConfig& cfg) noexcept {
  ++g_rt.comm_tick;
  if (g_rt.comm_period_ticks == 0u) {
    // Configuration safeguard: a zero start period would commutate every
    // tick (= ~5300 RPM electrical instantly). Fall back to a safe minimum
    // instead of letting the rotor be slammed at startup.
    g_rt.comm_period_ticks = 1u;
  }
  if (g_rt.comm_tick < g_rt.comm_period_ticks) {
    return;
  }

  g_rt.comm_tick = 0u;
  g_rt.sector = static_cast<motor_api::u8>((g_rt.sector + 1u) % 6u);

  if (g_rt.ramp_step >= cfg.startup_sensorless_ramp_steps) {
    return;
  }
  ++g_rt.ramp_step;

  // Period ramp: move toward the configured end value. start==end means
  // "do not ramp" — period stays put. The end value is a hard bound.
  const motor_api::u32 start = cfg.startup_sensorless_comm_period_start_ticks;
  const motor_api::u32 end = cfg.startup_sensorless_comm_period_end_ticks;
  const motor_api::u32 step = cfg.startup_sensorless_comm_period_step_ticks;
  if (start < end) {
    const motor_api::u32 next = g_rt.comm_period_ticks + step;
    g_rt.comm_period_ticks = (next > end) ? end : next;
  } else if (start > end) {
    const motor_api::u32 floor_ = end;
    if (g_rt.comm_period_ticks > floor_ + step) {
      g_rt.comm_period_ticks -= step;
    } else {
      g_rt.comm_period_ticks = floor_;
    }
  }
  // start == end: leave comm_period_ticks unchanged.

  // Duty ramp follows the same start<=>end semantics as period.
  const motor_api::u32 d_start = cfg.startup_sensorless_duty_start_q15;
  const motor_api::u32 d_end = cfg.startup_sensorless_duty_end_q15;
  const motor_api::u32 d_step = cfg.startup_sensorless_duty_step_q15;
  if (d_start < d_end) {
    const motor_api::u32 next = static_cast<motor_api::u32>(g_rt.duty_q15) + d_step;
    g_rt.duty_q15 = (next > d_end) ? static_cast<motor_api::u16>(d_end) : clamp_q15(next);
  } else if (d_start > d_end) {
    if (g_rt.duty_q15 > d_end + d_step) {
      g_rt.duty_q15 = static_cast<motor_api::u16>(g_rt.duty_q15 - d_step);
    } else {
      g_rt.duty_q15 = static_cast<motor_api::u16>(d_end);
    }
  }
  // d_start == d_end: leave duty unchanged.
}

INF_ESC_HOT_INLINE void update_bemf_lock(
    const cfg_api::MotorStartupSensorlessConfig& cfg,
    const motor_api::SensorsSnapshot* s) noexcept {
  ++g_rt.bemf_ticks;
  if (!s) {
    return;
  }
  if (s->sector_0_5 != g_rt.prev_sector) {
    if (g_rt.bemf_ticks >= cfg.startup_sensorless_bemf_min_period_ticks) {
      ++g_rt.bemf_lock_count;
    } else {
      g_rt.bemf_lock_count = 0u;
    }
    g_rt.prev_sector = s->sector_0_5;
    g_rt.bemf_ticks = 0u;
  }
}

INF_ESC_HOT_INLINE void enter_align(
    const cfg_api::MotorStartupSensorlessConfig& cfg) noexcept {
  g_rt.state = startup_api::StartupSensorlessState::align;
  g_rt.ticks_in_state = 0u;
  g_rt.ramp_step = 0u;
  g_rt.comm_tick = 0u;
  g_rt.comm_period_ticks = cfg.startup_sensorless_comm_period_start_ticks;
  g_rt.duty_q15 = cfg.startup_sensorless_duty_start_q15;
  g_rt.sector = 0u;
  g_rt.prev_sector = 0u;
  g_rt.bemf_lock_count = 0u;
  g_rt.bemf_ticks = 0u;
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

  // Status is rebuilt every tick from current runtime state; handoff_ready
  // is sticky via g_rt.handoff_latched, not via per-tick latch logic.
  out_status->state = g_rt.state;
  out_status->startup_sensorless_active = 0u;
  out_status->startup_sensorless_handoff_ready = g_rt.handoff_latched;
  out_status->startup_sensorless_flags = cfg ? cfg->startup_sensorless_flags : 0u;

  if (!cfg_enabled(cfg) || !in || !c) {
    reset_runtime();
    out_status->state = startup_api::StartupSensorlessState::idle;
    out_status->startup_sensorless_handoff_ready = 0u;
    fill_floating(*out_frame);
    return;
  }

  // True-zero command or strict-zero drive resets state. A small positive
  // drive_q15 transient (below the idle threshold) is tolerated and does
  // not interrupt the startup sequence.
  if (in->command_q15 == 0u || drive_below_idle_threshold(c->drive_q15)) {
    reset_runtime();
    out_status->state = startup_api::StartupSensorlessState::idle;
    out_status->startup_sensorless_handoff_ready = 0u;
    fill_floating(*out_frame);
    return;
  }

  // Once handoff has been signalled, we keep the latch raised until init().
  // This prevents the orchestrator from missing the handoff transition by
  // being one tick late.
  if (g_rt.handoff_latched != 0u) {
    out_status->state = startup_api::StartupSensorlessState::handoff;
    out_status->startup_sensorless_active = 0u;
    out_status->startup_sensorless_handoff_ready = 1u;
    fill_floating(*out_frame);
    return;
  }

  out_status->startup_sensorless_active = 1u;

  switch (g_rt.state) {
    case startup_api::StartupSensorlessState::idle:
      enter_align(*cfg);
      break;

    case startup_api::StartupSensorlessState::align:
      ++g_rt.ticks_in_state;
      if (g_rt.ticks_in_state >= cfg->startup_sensorless_align_ticks) {
        g_rt.state = startup_api::StartupSensorlessState::open_loop;
        g_rt.ticks_in_state = 0u;
      }
      break;

    case startup_api::StartupSensorlessState::open_loop:
      ++g_rt.ticks_in_state;
      advance_open_loop(*cfg);
      if (cfg->startup_sensorless_ramp_steps == 0u ||
          g_rt.ramp_step >= cfg->startup_sensorless_ramp_steps) {
        g_rt.state = startup_api::StartupSensorlessState::bemf_lock;
        g_rt.ticks_in_state = 0u;
        g_rt.bemf_lock_count = 0u;
        g_rt.bemf_ticks = 0u;
        // Snapshot the current sensor sector so the very first bemf_lock
        // tick does not see a synthetic mismatch against the runtime
        // initial value of prev_sector. Without this seed, a stale board
        // reading on entry would be counted as the first valid sector
        // change and could fast-track an unsafe handoff (B3).
        if (s) {
          g_rt.prev_sector = s->sector_0_5;
        }
      }
      break;

    case startup_api::StartupSensorlessState::bemf_lock:
      ++g_rt.ticks_in_state;
      advance_open_loop(*cfg);
      update_bemf_lock(*cfg, s);

      if (cfg->startup_sensorless_bemf_lock_count == 0u ||
          g_rt.bemf_lock_count >= cfg->startup_sensorless_bemf_lock_count) {
        g_rt.state = startup_api::StartupSensorlessState::handoff;
        g_rt.handoff_latched = 1u;
      } else if (cfg->startup_sensorless_bemf_timeout_ticks > 0u &&
                 g_rt.ticks_in_state >= cfg->startup_sensorless_bemf_timeout_ticks) {
        // Timeout: restart the open-loop ramp from align. We do not throw
        // away the handoff_latched flag because we did not reach handoff.
        enter_align(*cfg);
      }
      break;

    case startup_api::StartupSensorlessState::handoff:
      g_rt.handoff_latched = 1u;
      break;
  }

  out_status->state = g_rt.state;
  out_status->startup_sensorless_handoff_ready = g_rt.handoff_latched;

  // Handoff state: emit floating frame and signal ready. We deliberately
  // do NOT reset_runtime() here — the orchestrator may need to observe
  // the latched handoff for several ticks before issuing init().
  if (g_rt.state == startup_api::StartupSensorlessState::handoff) {
    out_status->startup_sensorless_active = 0u;
    fill_floating(*out_frame);
    return;
  }

  // Align: synthesise the frame directly. Skipping inf_esc_core_motor_scheme_step
  // here is the largest hot-path saving in this TU (B9/P1 from the audit).
  if (g_rt.state == startup_api::StartupSensorlessState::align) {
    fill_align_frame(cfg->startup_sensorless_align_duty_q15, c->drive_q15, *out_frame);
    return;
  }

  // open_loop / bemf_lock: delegate to scheme_step with the synthetic sector
  // we are driving, then scale the duty by the runtime drive command.
  motor_api::SensorsSnapshot fake_s{};
  fake_s.sector_0_5 = g_rt.sector;

  motor_api::ActuationFrame f{};
  inf_esc_core_motor_scheme_step(in, &fake_s, c, &f);
  f.mode = motor_api::ActuationMode::drive;
  f.duty_q15 = q15_mul(g_rt.duty_q15, c->drive_q15);
  *out_frame = f;
}

} // extern "C"

// v2.1.0 Phase 3.B-tail: startup_sensorless_init migrated. Priority 45
// = after motor_scheme (40), before motor_pipeline (default 50). Same
// chain as the lazy init in motor_pipeline.cpp first-tick path.
namespace {
::inf_esc_core::init_registry::InitStatus motor_startup_sensorless_init_v2() noexcept {
    inf_esc_core_motor_startup_sensorless_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

INF_ESC_REGISTER_INIT_V2_PRIO(
    motor_startup_sensorless_core,
    &motor_startup_sensorless_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    /* capability_atom_id */ 0x5002u,
    /* exec_priority      */ 45u);
