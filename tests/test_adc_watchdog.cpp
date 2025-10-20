#include <cassert>
#include <infinity_esc_core/adc_watchdog.hpp>

// ADC watchdog API smoke tests: init -> no instant faults with defaults.
int main() {
  using namespace infinity_esc_core;

  AdcWdConfig cfg{};
  cfg.ia_min = 1;   cfg.ia_max = 4094;
  cfg.ib_min = 1;   cfg.ib_max = 4094;
  cfg.vbus_min = 1; cfg.vbus_max = 4094;
  cfg.debounce = 2;

  adcwd_init(cfg);
  auto s = adcwd_update();

  // With host stub ADC, values are inside bounds
  assert(!any(s.instant));
  assert(!any(s.latched));

  // Clearing latched should be a safe call
  adcwd_clear();

  return 0;
}
