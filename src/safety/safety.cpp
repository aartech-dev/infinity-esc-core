#include "infinity_esc_core/safety.hpp"
#include "infinity_esc_core/hal_stm32.hpp"

namespace infinity::esc {

  void Safety::init(const SafetyConfig* cfg) {
    _cfg = cfg;
    _state = SafetyState::NORMAL;
    _faultTimer = 0;
  }

  void Safety::update(float current, float voltage, float temperature) {
    if (!_cfg) return;

    switch (_state) {
    case SafetyState::NORMAL:
      // Check thresholds
      if (current > _cfg->over_current ||
          voltage > _cfg->over_voltage ||
          temperature > _cfg->over_temp) {
        _state = SafetyState::FAULT;
        _faultTimer = hal::get_time_us();
          }
      break;

    case SafetyState::FAULT:
      // Stay in fault until manual reset
      break;

    case SafetyState::RECOVERY:
      // Wait a short cooldown time before returning to normal
      if (hal::get_time_us() - _faultTimer > 2'000'000) { // 2 s
        _state = SafetyState::NORMAL;
      }
      break;
    }
  }

  void Safety::reset() {
    if (_state == SafetyState::FAULT) {
      _state = SafetyState::RECOVERY;
      _faultTimer = hal::get_time_us();
    }
  }

}  // namespace infinity::esc
