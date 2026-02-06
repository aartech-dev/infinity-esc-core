/*
 * @file test_motor_input.cpp
 *
 * [placeholder-version: test_motor_input.cpp v1]
 */

#include <cassert>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>

int main() {
  using namespace inf_esc_core::loop::inner::pipeline::motor::api::input;

  init();

  const auto q15 = command_q15();
  const auto f = flags();

  assert(q15 <= 32767u);
  (void)f;

  return 0;
}
