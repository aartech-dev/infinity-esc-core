#pragma once
/**
 * @file hal_stm32.hpp
 * @brief Cross-platform HAL facade used by the core and drivers.
 *
 * The primary namespace is infinity::esc::hal (matches existing project code).
 * For compatibility, a secondary alias infinity_esc_core::hal is also provided.
 */

#include <cstdint>

namespace infinity::esc::hal {

// --------------------------- Test hook -----------------------
/**
 * @brief Set true when hal::init() is called (host builds).
 * This is harmless in production and enables simple unit tests.
 */
extern bool g_init_called;

// --------------------------- Time ---------------------------

/** Monotonic microseconds since start. */
uint32_t get_time_us();

/** Busy/wait sleep for microseconds (host uses std::this_thread::sleep_for). */
void delay_us(uint32_t usec);

// --------------------------- PWM ----------------------------

/** Initialize PWM timers (frequency/deadtime are hints for the backend). */
void pwm_init(uint32_t pwm_freq_hz = 20000, uint16_t deadtime_ns = 300);

/** Configure brake/kill input (BKIN) behavior if available. */
void pwm_config_bkin(bool enable, bool active_high);

/** Optional: a board gate enables pin (no-op if not present). */
void gate_init();

/** Arm or disarm the power stage outputs (gate driver enable + MOE). */
void pwm_arm_outputs(bool enable);

/** Query whether a hardware fault/BRK is currently asserted (live). */
bool pwm_fault_active();

/** Latched fault state (sticky until cleared). */
bool pwm_fault_latched();

/** Clear any latched PWM/BRK fault flags. */
void pwm_fault_clear();

/** Optional: external gate-driver fault input (alias to pwm_fault_active on host). */
bool gate_fault_active();

/**
 * Write 3-phase duty commands (normalized 0..1).
 * Backends are expected to clamp safely.
 */
void write_pwm(float a, float b, float c);

/**
 * Convenience overload: write single-channel duty (0..1).
 * Channel 0→A, 1→B, 2→C; others ignored. Kept for compatibility.
 */
void write_pwm(uint8_t channel, float duty);

// ---------------------------- ADC ---------------------------

/** Packed the latest raw ADC sample + derived scalars. */
struct AdcSample {
  uint16_t raw_i_a = 0;
  uint16_t raw_i_b = 0;
  uint16_t raw_vbus = 0;
  uint16_t raw_temp = 0;
  float    v_bus    = 0.0f;  // derived (volts)
  float    temp_c   = 0.0f;  // derived (degC)
};

/** Configure ADC(s) in a synchronous sampling mode. */
void adc_init_sync();

/** Zero-point calibration for phase currents and auxiliaries. */
void adc_calibrate_offsets(uint16_t samples, uint32_t inter_sample_delay_us);

/** Start ADC conversions (and DMA if applicable). */
void adc_start();

/** Read a snapshot of the latest ADC values (thread-safe on host). */
void adc_read_latest(AdcSample& out);

/** Legacy helper: read a single ADC channel as float (volts). Optional. */
float read_adc(uint8_t channel);

// -------------------------- Platform ------------------------

/** Optional platform init (clocks, GPIOs, peripherals). */
void init();

} // namespace infinity::esc::hal

// ------------------------------------------------------------------
// Compatibility alias for code that included this header under
// infinity_esc_core::hal in earlier revisions.
// ------------------------------------------------------------------
namespace infinity_esc_core { namespace hal = ::infinity::esc::hal; }
