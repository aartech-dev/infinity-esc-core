#pragma once
#include <cstdint>
#include <cstddef>

namespace infinity_esc_core {

  /**
   * Software ADC watchdog for raw channels. Compares raw samples against
   * configured min/max thresholds with small debouncing. Uses hal::adc_read_latest().
   *
   * Fast hardware trips (ANALOG WATCHDOG / COMP / BKIN)
   */
  struct AdcWdConfig {
    // Raw 12-bit thresholds (inclusive ranges)
    uint16_t ia_min = 1,    ia_max = 4094;
    uint16_t ib_min = 1,    ib_max = 4094;
    uint16_t vbus_min = 1,  vbus_max = 4094;

    // Debounce in control ticks
    uint16_t debounce = 4;
  };

  enum class AdcWdFault : uint8_t {
    None  = 0,
    IA    = 1 << 0,
    IB    = 1 << 1,
    VBUS  = 1 << 2,
  };

  inline AdcWdFault operator|(AdcWdFault a, AdcWdFault b) {
    return static_cast<AdcWdFault>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
  }
  inline bool any(AdcWdFault f) { return static_cast<uint8_t>(f) != 0; }

  struct AdcWdState {
    AdcWdFault instant = AdcWdFault::None; // this cycle
    AdcWdFault latched = AdcWdFault::None; // sticky
  };

  /** Initialize with config (copies cfg). */
  void adcwd_init(const AdcWdConfig& cfg);
  /** One watchdog tick; returns current state and latches faults. */
  AdcWdState adcwd_update();
  /** Clear latched faults. */
  void adcwd_clear();
  /** Get the last computed state without updating. */
  AdcWdState adcwd_last();

} // namespace infinity_esc_core
