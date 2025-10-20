#pragma once
/**
 * @file imu.hpp
 * @brief IMU (accelerometer/gyroscope) abstraction.
 */

#include <cstdint>

namespace infinity::esc::sensors {

  /**
   * @interface IImu
   * @brief Abstract IMU interface. Concrete drivers implement this (e.g., BMI270, ICM-42688).
   */
  class IImu {
  public:
    virtual ~IImu() = default;

    /** Initialize the IMU. Return true on success. */
    virtual bool init() = 0;

    /** Returns true if the device reports data ready. */
    virtual bool dataReady() const = 0;

    /** Read accelerometer (m/s^2). Returns true on success. */
    virtual bool readAccel(float& ax, float& ay, float& az) = 0;

    /** Read gyroscope (rad/s). Returns true on success. */
    virtual bool readGyro(float& gx, float& gy, float& gz) = 0;

    /** Read internal sensor temperature (°C). Optional; returns false if unsupported. */
    virtual bool readTemp(float& t_c) = 0;
  };

  /**
   * @class ImuStub
   * @brief No-op IMU driver used when no physical IMU is present.
   */
  class ImuStub final : public IImu {
  public:
    bool init() override { return true; }
    bool dataReady() const override { return false; }
    bool readAccel(float& ax, float& ay, float& az) override {
      ax = ay = az = 0.0f; return false;
    }
    bool readGyro(float& gx, float& gy, float& gz) override {
      gx = gy = gz = 0.0f; return false;
    }
    bool readTemp(float& t_c) override {
      t_c = 25.0f; return false;
    }
  };

} // namespace infinity::esc::sensors
