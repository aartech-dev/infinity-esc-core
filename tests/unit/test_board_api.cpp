/*
 * @file test_board_api.cpp
 *
 * [placeholder-version: test_board_api.cpp v1]
 */

#include <cassert>
#include <inf_esc_core/board/board_api.hpp>

int main() {
  using namespace inf_esc_core::board::api;

  init();

  const char* n = name();
  const char* mcu = mcu_family();
  assert(n != nullptr);
  assert(mcu != nullptr);

  const auto bi = info();
  assert(bi.pwm_freq_hz >= 0.0F);

  return 0;
}
