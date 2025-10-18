#pragma once
/**
 * @file safety.hpp
 * @brief Safety supervision and fault handling state machine.
 */

#include <cstdint>
#include "infinity_esc_core/config.hpp"

namespace infinity::esc {

  /** Possible safety states. */
  enum class SafetyState : uint8_t {
    NORMAL = 0,   ///< All systems nominal
    FAULT,        ///< Fault detected – outputs disabled
    RECOVERY      ///< Recovering after fault cleared
};

  /**
   * @class Safety
   * @brief Supervises system limits and handles fault transitions.
   */
  class Safety {
  public:
    Safety() = default;

    /** Initialize safety system with configuration reference. */
    void init(const SafetyConfig* cfg);

    /** Update state based on current measurements. */
    void update(float current, float voltage, float temperature);

    /** Reset all faults and return to NORMAL state. */
    void reset();

    /** Return current safety state. */
    SafetyState state() const { return _state; }

    /** Returns true if a fault is active. */
    bool faultActive() const { return _state == SafetyState::FAULT; }

  private:
    const SafetyConfig* _cfg{nullptr};
    SafetyState _state{SafetyState::NORMAL};
    uint32_t _faultTimer{0};
  };

}  // namespace infinity::esc
