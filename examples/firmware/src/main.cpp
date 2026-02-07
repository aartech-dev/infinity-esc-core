// [placeholder-version: main.cpp v1]
/*
 * @file main.cpp
 * @brief Minimal firmware entry for Core bring-up.
 */

#include <inf_esc_core/board/board_api.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>

int main() {
  inf_esc_core::board::api::init();
  inf_esc_core::loop::common::safety::api::init();
  inf_esc_core::loop::inner::api::inf_esc_core_inner_orchestrator_init();

  for (;;) {
    inf_esc_core::loop::inner::api::inf_esc_core_inner_orchestrator_tick();
  }
}
