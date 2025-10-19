#include "infinity_esc_core/sensors/sensor_base.hpp"

namespace infinity::esc::sensors {

  class RpmSensorStub : public SensorBase {
  public:
    void init() override {}
    void update() override { _rpm = 1000.0f; } // Constant simulated RPM
    [[nodiscard]] float rpm() const { return _rpm; }
  private:
    float _rpm{0.0f};
  };

  RpmSensorStub g_rpm_sensor;

}  // namespace infinity::esc::sensors
