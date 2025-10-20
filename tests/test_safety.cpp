#include <cassert>
#include <infinity_esc_core/safety.hpp>

// Safety API smoke tests: initialization, status OK by default, clear latched.
int main() {
  using namespace infinity_esc_core;

  SafetyLimits lim{};
  lim.vbus_over_hi  = 100.0f;
  lim.vbus_over_lo  = 95.0f;
  lim.vbus_under_lo = 5.0f;
  lim.vbus_under_hi = 8.0f;
  lim.temp_over_hi  = 120.0f;
  lim.temp_over_lo  = 110.0f;
  lim.n_debounce    = 4;

  safety_init(lim);

  // With stub HAL and no faults, we should be OK
  auto st0 = safety_last_status();
  assert(st0.ok);
  assert(st0.latched == Fault::None);
  assert(st0.instant == Fault::None);

  // One update tick should keep OK
  auto st1 = safety_update(0.0001f);
  assert(st1.ok);

  // Clear latched should be a no-op safe call
  safety_clear_latched();
  auto st2 = safety_last_status();
  assert(st2.ok);

  return 0;
}
