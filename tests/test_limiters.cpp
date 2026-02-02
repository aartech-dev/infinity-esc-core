#include <cassert>
#include <../include/inf_esc_core/control/limiters.hpp>
#include <../include/inf_esc_core/control/current_limit.hpp>

int main() {
  using namespace inf_esc_core;

  // Slew limiter
  SlewLimiter sl(100.0f, 200.0f); // up=100, down=200 A/s
  float x = 0.0f;
  x = sl.update(1.0f, 0.001f); // 1ms -> 0.1 max step up
  assert(x <= 0.11f && x >= 0.09f);

  x = sl.update(0.0f, 0.001f); // step down max 0.2
  assert(x <= 0.21f && x >= -0.01f);

  // Current limiter scales
  CurrentLimitConfig cfg{};
  cfg.Iq_max_base = 10.0f;
  cfg.Id_max_base = 5.0f;
  cfg.thermal = ThermalDerate{40,70,90,65,85,0.1f,false};
  cfg.vbus = VbusFoldback{true,12.0f, 6.0f};
  cfg.alpha_smooth = 0.2f;

  CurrentLimiter lim(cfg);
  auto L = lim.update_limits(60.0f, 12.0f); // mid temp, nominal vbus
  assert(L.iq_max <= 10.0f+1e-3f && L.iq_max > 0.0f);
  assert(L.id_max <=  5.0f+1e-3f && L.id_max > 0.0f);

  float iq=20.0f, id=20.0f;
  lim.apply(iq, id);
  assert(iq <= L.iq_max + 1e-3f);
  assert(id <= L.id_max + 1e-3f);

  return 0;
}
