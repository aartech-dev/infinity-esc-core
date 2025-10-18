#pragma once
/**
 * @file math_stub.hpp
 * @brief Math helper utilities (to be expanded later).
 */

namespace infinity::esc {

class MathStub {
public:
    /** Clamp a value between given limits */
    static float clamp(float value, float min, float max);
};

} // namespace infinity::esc
