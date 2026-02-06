/*
 * @file test_safety.cpp
 *
 * [placeholder-version: test_safety.cpp v1]
 */

#include <cassert>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>

int main() {
  using namespace inf_esc_core::loop::common::safety::api;

  init();

  SafetyEvent e{};
  e.code = 1;
  e.severity = Severity::fatal;
  e.source = EventSource::system;
  e.timestamp = 42;
  e.context = 0;

  publish(e);

  SafetyEvent out{};
  const auto popped = pop_event(out);
  assert(popped == 1);

  const auto action = inner_action();
  assert(action == SafetyAction::cutoff);

  return 0;
}
