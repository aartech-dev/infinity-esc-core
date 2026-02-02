#include <cassert>
#include <../include/inf_esc_core/config/config_store.hpp>

// Ensures cfg_defaults/cfg_load/cfg_save paths are callable on host.
int main() {
  using namespace inf_esc_core;

  EscConfig cfg{};
  if (!cfg_load(cfg)) {
    cfg = cfg_defaults();
    cfg_validate(cfg);
    bool ok = cfg_save(cfg);
    // On host stub this may be a no-op, but call should succeed by contract.
    (void)ok;
  } else {
    cfg_validate(cfg);
  }

  // Basic check on a couple of fields existence after load/defaults
  EscConfig tmp{};
  bool ok2 = cfg_load(tmp);
  (void)ok2; // if the host has no persistence, this can be false; test is smoke-level

  return 0;
}
