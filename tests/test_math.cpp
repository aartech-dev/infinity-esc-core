#include <iostream>
#include <cmath>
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
  std::cout << "[Test] Math utilities..." << std::endl;

  Vec3 i_abc{1.0f, -0.5f, -0.5f};
  Vec2 ab = clarke(i_abc);
  Vec3 abc2 = inv_clarke(ab);
  TEST_CASE("Clarke/InvClarke roundtrip", std::fabs(i_abc.a - abc2.a) < 1e-5f);

  Vec2 dq = park(ab, 0.5f);
  Vec2 ab2 = inv_park(dq, 0.5f);
  TEST_CASE("Park/InvPark roundtrip", std::fabs(ab.x - ab2.x) < 1e-5f);

  LowPass1 filter{0.0f, 0.5f};
  float y = filter.update(1.0f);
  TEST_CASE("LowPass output range", y > 0.0f && y < 1.0f);

  std::cout << "Math tests passed: " << testsPassed
            << ", failed: " << testsFailed << std::endl;

  return testsFailed ? 1 : 0;
}
