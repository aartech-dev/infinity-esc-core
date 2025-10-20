#include <cassert>
#include <cstring>
#include <string>
#include <infinity_esc_core/command_bus.hpp>

int main() {
  using namespace infinity_esc_core;

  CommandBus bus;
  bool armed=false, disarmed=true, cleared=false;
  float iq=0.0f, id=0.0f;
  int status_calls=0;

  bus.set_callbacks({
    .arm        = [&]{ armed=true; disarmed=false; },
    .disarm     = [&]{ disarmed=true; armed=false; },
    .clear_faults = [&]{ cleared=true; },
    .set_iq     = [&](float v){ iq=v; },
    .set_id     = [&](float v){ id=v; },
    .get_status = [&]{ ++status_calls; }
  });

  const char* cmd1 = "arm\nstatus\nset_iq 1.5\nset_id -0.5\ndisarm\nclear\n";
  bus.feed(cmd1, std::strlen(cmd1));

  assert(armed == false); // last operation disarm
  assert(disarmed == true);
  assert(cleared == true);
  assert(iq == 1.5f);
  assert(id == -0.5f);
  assert(status_calls >= 1);

  return 0;
}
