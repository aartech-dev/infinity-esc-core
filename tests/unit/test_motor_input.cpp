/*
 * @file test_motor_input.cpp
 *
 * [placeholder-version: test_motor_input.cpp v2]
 */

#include <cassert>
#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>

int main() {
  using namespace inf_esc_core::loop::inner::pipeline::motor::api::input;

  // Drive the section-based init registry instead of the removed
  // api::input::init() inline. Every backend TU registers itself
  // via INF_ESC_REGISTER_INIT — the iterator calls them all.
  inf_esc_core::init_registry::inf_esc_core_run_init_registry();

  const auto q15 = command_q15();
  const auto f = flags();
  const auto erpm = erpm_q16();

  assert(q15 <= 32767u);
  (void)q15;  // assert(...) compiles out under NDEBUG
  (void)f;
  (void)erpm;

  return 0;
}
