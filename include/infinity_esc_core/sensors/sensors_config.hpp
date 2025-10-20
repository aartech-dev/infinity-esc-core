#pragma once
/**
 * @file sensors_config.hpp
 * @brief Common configuration for optional sensors used by Infinity-ESC Core.
 */

#include <cstdint>

namespace infinity::esc::sensors {

  struct SensorsConfig {
    // Enable/disable optional sensors at build- or run-time.
    bool enable_imu{false};
    bool enable_board_temp{true};
    bool enable_rpm{false};

    // IMU sampling (Hz). If zero, use driver default.
    uint16_t imu_sample_rate_hz{0};

    // RPM sampling (Hz). If zero, use driver default.
    uint16_t rpm_sample_rate_hz{0};
  };

} // namespace infinity::esc::sensors
