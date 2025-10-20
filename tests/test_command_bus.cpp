#include <cassert>
#include <cstring>
#include <string>
#include <infinity_esc_core/command_bus.hpp>

int main() {
  using namespace infinity_esc_core;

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

  // Use the parser’s actual keyword for clearing faults: "clear_faults"
  const char* script =
      "arm\n"
      "status\n"
      "set_iq 1.5\n"
      "set_id -0.5\n"
      "clear_faults\n"
      "disarm\n";

  bus.feed(script, std::strlen(script));

  // Final state after 'disarm'
  assert(armed == false);
  assert(disarmed == true);

  // Callbacks must have been invoked
  assert(cleared == true);
  assert(iq == 1.5f);
  assert(id == -0.5f);
  assert(status_calls >= 1);

  return 0;
}
