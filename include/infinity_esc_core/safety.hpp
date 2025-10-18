#pragma once
/**
 * @file safety.hpp
 * @brief Safety supervision and fault handling state machine.
 */

#include <cstdint>
#include "infinity_esc_core/config.hpp"

namespace infinity::esc {

  /**
   * @enum SafetyState
   * @brief Enumerates the ESC's safety and fault states.
   */
  enum class SafetyState : uint8_t {
    NORMAL = 0,       ///< Normal operating state (no faults)
    OK = NORMAL,      ///< Alias for NORMAL (legacy or readability)
    WARNING = 1,      ///< Minor issue detected (non-critical)
    FAULT = 2,        ///< Generic fault requiring shutdown
    RECOVERY = 3,     ///< Controlled recovery phase after a fault
    OVERTEMP = 4,     ///< Temperature too high
    UNDERVOLTAGE = 5, ///< Input voltage too low
    OVERVOLTAGE = 6,  ///< Input voltage too high
    UNKNOWN = 255     ///< Undefined / uninitialized state
  };

  /**
   * @class Safety
   * @brief Supervises system limits and handles fault transitions.
   */
  class Safety {
  public:
    Safety() = default;

    /** Initialize a safety subsystem with a configuration reference. */
    void init(const SafetyConfig* cfg);

    /** Update state based on live measurements. */
    void update(float current, float voltage, float temperature);

    /** Reset all faults and return to NORMAL/OK state. */
    void reset();

    /** Return current safety state. */
    [[nodiscard]] SafetyState state() const { return _state; }

    /** Returns true if any fault or recovery process is active. */
    [[nodiscard]] bool faultActive() const {
      return _state == SafetyState::FAULT ||
             _state == SafetyState::OVERTEMP ||
             _state == SafetyState::OVERVOLTAGE ||
             _state == SafetyState::UNDERVOLTAGE ||
             _state == SafetyState::RECOVERY;
    }

  private:
    const SafetyConfig* _cfg{nullptr};
    SafetyState _state{SafetyState::NORMAL};
    uint32_t _faultTimer{0};
  };

}  // namespace infinity::esc
