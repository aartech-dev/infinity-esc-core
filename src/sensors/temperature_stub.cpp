#include "infinity_esc_core/sensors/sensor_base.hpp"
#include "infinity_esc_core/safety.hpp"

namespace infinity::esc::sensors {

  class TemperatureSensorStub : public SensorBase {
  public:
    void init() override {}
    void update() override { _temperature = 25.0f; } // Simulated temperature
    [[nodiscard]] bool valid() const override { return true; }
    [[nodiscard]] float read() const { return _temperature; }

  private:
    float _temperature{25.0f};
  };

  // Global instance (for firmware linkage)
  TemperatureSensorStub g_temperature_sensor;

}  // namespace infinity::esc::sensors
