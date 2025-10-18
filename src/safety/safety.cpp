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
  case SafetyState::NORMAL: // OK handled implicitly (alias)
    // Check for over-threshold conditions
    if (current > _cfg->over_current ||
        voltage > _cfg->over_voltage ||
        temperature > _cfg->over_temp) {
      _state = SafetyState::FAULT;
      _faultTimer = hal::get_time_us();
    }
    break;

  case SafetyState::WARNING:
    // Handle non-critical conditions (e.g. temporary undervoltage)
    if (voltage < _cfg->under_voltage) {
      _state = SafetyState::UNDERVOLTAGE;
      _faultTimer = hal::get_time_us();
    } else if (temperature > _cfg->warn_temp) {
      _state = SafetyState::OVERTEMP;
      _faultTimer = hal::get_time_us();
    } else {
      _state = SafetyState::NORMAL;
    }
    break;

  case SafetyState::FAULT:
  case SafetyState::OVERTEMP:
  case SafetyState::UNDERVOLTAGE:
  case SafetyState::OVERVOLTAGE:
    // Stay in fault until manual reset
    break;

  case SafetyState::RECOVERY:
    // Wait a short cooldown time before returning to normal
    if (hal::get_time_us() - _faultTimer > 2'000'000) { // 2 s
      _state = SafetyState::NORMAL;
    }
    break;

  case SafetyState::UNKNOWN:
  default:
    // Defensive fallback for undefined or corrupted state
    _state = SafetyState::NORMAL;
    _faultTimer = hal::get_time_us();
    break;
  }
}

void Safety::reset() {
  // Allow reset only if the fault is active
  if (_state == SafetyState::FAULT ||
      _state == SafetyState::OVERTEMP ||
      _state == SafetyState::UNDERVOLTAGE ||
      _state == SafetyState::OVERVOLTAGE) {
    _state = SafetyState::RECOVERY;
    _faultTimer = hal::get_time_us();
  }
}

}  // namespace infinity::esc
