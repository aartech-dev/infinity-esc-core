#include "infinity_esc_core/math_stub.hpp"

namespace infinity_esc_core {

float MathStub::clamp(float value, float min, float max) {
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

} // namespace infinity::esc
