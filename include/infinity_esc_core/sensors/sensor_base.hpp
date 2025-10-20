#pragma once
/**
 * @file sensor_base.hpp
 * @brief Base interface for sensor components (temperature, RPM, IMU).
 */

#include <cstdint>

namespace infinity::esc::sensors {

  /**
   * @class SensorBase
   * @brief Abstract base for all sensors.
   */
  class SensorBase {
  public:
    virtual ~SensorBase() = default;

    /** Initialize the sensor. */
    virtual void init() {}

    /** Poll sensor value(s). */
    virtual void update() {}

    /** Returns true if data is valid. */
    virtual bool valid() const { return true; }
  };

}  // namespace infinity::esc::sensors
