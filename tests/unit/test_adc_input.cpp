/*
 * @file test_adc_input.cpp
 *
 * [placeholder-version: test_adc_input.cpp v1]
 */

#include <cassert>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>

int main() {
  using namespace inf_esc_core::loop::common::adc::input::api;

  init();

  AdcInputSnapshot s{};
  make_snapshot(s);

  assert(s.vbus_raw == 0);
  assert(s.itotal_raw == 0);
  assert(s.tmos_raw == 0);
  assert(s.flags == 0);

  return 0;
}
