#include "../../include/inf_esc_core/foc/foc_core.hpp"
#include "../../include/inf_esc_core/hal/hal_stm32.hpp"
#include "../../include/inf_esc_core/hw/drivers.hpp"

namespace inf_esc_core {

  // Static member definitions
  Vec3  FocCore::_i_abc{};
  Vec2  FocCore::_dq_ref{};
  Vec2  FocCore::_v_dq_cmd{};
  Vec2  FocCore::_integrator{};
  float FocCore::_kp = 0.2f;
  float FocCore::_ki = 0.001f;

  void FocCore::init() {
    hal::init();
    _i_abc = {0.0f, 0.0f, 0.0f};
    _dq_ref = {0.0f, 0.0f};
    _v_dq_cmd = {0.0f, 0.0f};
    _integrator = {0.0f, 0.0f};
  }

  void FocCore::setTarget(const Vec2& dq_ref) {
    _dq_ref = dq_ref;
  }

  void FocCore::setMeasuredCurrents(const Vec3& i_abc) {
    _i_abc = i_abc;
  }

  Vec2 FocCore::getVoltageCommand() {
    return _v_dq_cmd;
  }

  void FocCore::update() {
    // 1. Clarke transform
    Vec2 i_ab = clarke(_i_abc);

    // 2. Park transform (stub: assume theta = 0)
    Vec2 i_dq = park(i_ab, 0.0f);

    // 3. Current control (very simplified PI)
    Vec2 err = {_dq_ref.x - i_dq.x, _dq_ref.y - i_dq.y};
    _integrator.x += _ki * err.x;
    _integrator.y += _ki * err.y;

    _v_dq_cmd.x = _kp * err.x + _integrator.x;
    _v_dq_cmd.y = _kp * err.y + _integrator.y;

    // 4. Inverse Park + Clarke to get phase voltages
    Vec2 v_ab = inv_park(_v_dq_cmd, 0.0f);
    Vec3 v_abc = inv_clarke(v_ab);

    // 5. Output normalized PWM duties
    drv::PwmDriver pwm_a(0), pwm_b(1), pwm_c(2);
    pwm_a.write(clampf(v_abc.a, 0.0f, 1.0f));
    pwm_b.write(clampf(v_abc.b, 0.0f, 1.0f));
    pwm_c.write(clampf(v_abc.c, 0.0f, 1.0f));
  }

}  // namespace inf_esc_core
