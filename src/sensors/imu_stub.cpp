#include "infinity_esc_core/sensors/sensor_base.hpp"

namespace infinity::esc::sensors {

  class ImuStub : public SensorBase {
  public:
    void init() override {}
    void update() override {
      _ax = 0.0f; _ay = 0.0f; _az = 9.81f; // Static gravity vector
    }

    void get(float& ax, float& ay, float& az) const {
      ax = _ax; ay = _ay; az = _az;
    }

  private:
    float _ax{0.0f}, _ay{0.0f}, _az{9.81f};
  };

  ImuStub g_imu_stub;

}  // namespace infinity::esc::sensors
