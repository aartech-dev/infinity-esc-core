#include "inf_esc_core/math_stub.hpp"

namespace inf_esc_core {

float MathStub::clamp(float value, float min, float max) {
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

} // namespace inf_esc
