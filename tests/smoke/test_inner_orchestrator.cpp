/*
 * @file test_inner_orchestrator.cpp
 *
 * [placeholder-version: test_inner_orchestrator.cpp v1]
 */

#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>

int main() {
  inf_esc_core::loop::inner::api::inf_esc_core_inner_orchestrator_init();
  inf_esc_core::loop::inner::api::inf_esc_core_inner_orchestrator_tick();
  inf_esc_core::loop::inner::api::inf_esc_core_inner_orchestrator_tick();
  return 0;
}
