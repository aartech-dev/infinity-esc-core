#include <cassert>
#include <cstring>
#include <string>
#include <../include/inf_esc_core/utils/command_cli.hpp>

// Exercise parser with multiple synonyms and CRLF/LF endings.

int main() {
  using namespace inf_esc_core;

  CommandBus bus;
  bool armed = false, disarmed = true, cleared = false;
  float iq = 0.0f, id = 0.0f;
  int status_calls = 0;

  bus.set_callbacks({
      .arm = [&] { armed = true; disarmed = false; },
      .disarm = [&] { disarmed = true; armed = false; },
      .clear_faults = [&] { cleared = true; },
      .set_iq = [&](float v) { iq = v; },
      .set_id = [&](float v) { id = v; },
      .get_status = [&] { ++status_calls; },
  });

  // Try both "status" and "get_status", with mixed newline styles.
  const char* script =
      "arm\r\n"
      "status\n"
      "set_iq 1.5\r\n"
      "set_id -0.5\n"
      "clear_faults\r\n"
      "get_status\n"
      "disarm\r\n";

  bus.feed(script, std::strlen(script));

  // Final state after 'disarm'
  assert(armed == false);
  assert(disarmed == true);

  // Callbacks must have been invoked
  assert(cleared == true);
  assert(iq == 1.5f);
  assert(id == -0.5f);
  assert(status_calls >= 1); // at least one of status/get_status fired

  return 0;
}
