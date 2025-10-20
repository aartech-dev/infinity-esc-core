#include <cassert>
#include <cmath>
#include <infinity_esc_core/current_sense.hpp>
#include <infinity_esc_core/hal_stm32.hpp>

// Verifies that current_sense init + conversion from ADC runs and returns finite values.
int main() {
  using namespace infinity_esc_core;
  namespace hal = infinity::esc::hal;

  auto cfg = board_current_sense_defaults();
  current_sense_init(cfg, /*run_auto_calib=*/true);

  hal::AdcSample adc{};
  hal::adc_read_latest(adc); // host stub provides deterministic values

  auto ph = current_sense_from_adc(adc);
  assert(std::isfinite(ph.ia_A));
  assert(std::isfinite(ph.ib_A));

  return 0;
}
