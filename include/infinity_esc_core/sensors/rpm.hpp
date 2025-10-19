#pragma once
/**
 * @file rpm.hpp
 * @brief RPM / speed sensor abstraction (e.g., hall, optical, estimator).
 */

namespace infinity::esc::sensors {

  /**
   * @interface IRpmSensor
   * @brief Abstract RPM interface for mechanical/electrical speed feedback.
   */
  class IRpmSensor {
  public:
    virtual ~IRpmSensor() = default;

    /** Initialize the sensor; return true on success. */
    virtual bool init() = 0;

    /** Read mechanical RPM. Returns true on success. */
    virtual bool readMechanicalRpm(float& rpm_mech) = 0;

    /** Read electrical angular velocity (rad/s). Returns true on success. */
    virtual bool readElectricalRadPerSec(float& w_e) = 0;
  };

  /**
   * @class RpmStub
   * @brief No-op RPM sensor (reports zero; read*() return false).
   */
  class RpmStub final : public IRpmSensor {
  public:
    bool init() override { return true; }
    bool readMechanicalRpm(float& rpm_mech) override { rpm_mech = 0.0f; return false; }
    bool readElectricalRadPerSec(float& w_e) override { w_e = 0.0f; return false; }
  };

} // namespace infinity::esc::sensors
