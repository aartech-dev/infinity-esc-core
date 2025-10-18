#include <iostream>
#include <cmath>
#include "infinity_esc_core/foc_core.hpp"
#include "infinity_esc_core/math.hpp"

using namespace infinity::esc;

static int testsPassed = 0;
static int testsFailed = 0;

#define TEST_CASE(name, expr) \
do { \
if (expr) { ++testsPassed; } \
else { ++testsFailed; std::cerr << "FAILED: " << name << std::endl; } \
} while (0)

int main() {
  std::cout << "[Test] FOC core behavior..." << std::endl;

  FocCore::init();

  Vec2 target{0.5f, 0.5f};
  FocCore::setTarget(target);
  FocCore::setMeasuredCurrents({0.2f, 0.1f, -0.3f});
  FocCore::update();
  Vec2 v = FocCore::getVoltageCommand();

  TEST_CASE("Voltage command finite", std::isfinite(v.x) && std::isfinite(v.y));
  TEST_CASE("Voltage command nonzero", std::fabs(v.x) > 1e-6f || std::fabs(v.y) > 1e-6f);

  std::cout << "FOC tests passed: " << testsPassed
            << ", failed: " << testsFailed << std::endl;

  return testsFailed ? 1 : 0;
}
