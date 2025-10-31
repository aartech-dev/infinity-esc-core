#pragma once
/**
 * @file math.hpp
 * @brief Basic math utilities and FOC transforms (Clarke/Park).
 *
 * All math is single-precision for MCU efficiency.
 */

#include <cmath>

namespace infinity_esc_core {

/** 2D vector (alpha/beta or d/q) */
struct Vec2 {
    float x;  ///< first component (alpha or d)
    float y;  ///< second component (beta or q)
};

/** 3-phase vector (a,b,c) */
struct Vec3 {
    float a;
    float b;
    float c;
};

/** Clamp helper */
inline float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

/** Wrap electrical angle to [-pi, pi) */
inline float wrap_angle(float theta) {
    constexpr float PI = 3.14159265358979323846f;
    constexpr float TWO_PI = 2.0f * PI;
    theta = std::fmod(theta + PI, TWO_PI);
    if (theta < 0.0f) theta += TWO_PI;
    return theta - PI;
}

/** First order low-pass filter */
struct LowPass1 {
    float y{0.0f};
    float alpha{0.0f}; // 0..1, higher = faster

    inline float update(float x) {
        y += alpha * (x - y);
        return y;
    }
};

/** Clarke transform: (a,b,c) -> (alpha,beta)
 * Assumes a + b + c = 0 (balanced). c is ignored for numerical stability.
 */
inline Vec2 clarke(const Vec3& iabc) {
    // alpha = a
    // beta  = (a + 2b)/sqrt(3)
    constexpr float INV_SQRT3 = 0.5773502691896258f; // 1/sqrt(3)
    float alpha = iabc.a;
    float beta  = (iabc.a + 2.0f * iabc.b) * INV_SQRT3;
    return {alpha, beta};
}

/** Inverse Clarke: (alpha,beta) -> (a,b,c) with a+b+c = 0 */
inline Vec3 inv_clarke(const Vec2& ab) {
    // a = alpha
    // b = -0.5*alpha + (sqrt(3)/2)*beta
    // c = -a - b
    constexpr float SQRT3_OVER_2 = 0.8660254037844386f;
    float a = ab.x;
    float b = -0.5f * ab.x + SQRT3_OVER_2 * ab.y;
    float c = -a - b;
    return {a, b, c};
}

/** Park transform: (alpha,beta, theta) -> (d,q) */
inline Vec2 park(const Vec2& ab, float theta) {
    float c = std::cos(theta);
    float s = std::sin(theta);
    float d =  c * ab.x + s * ab.y;
    float q = -s * ab.x + c * ab.y;
    return {d, q};
}

/** Inverse Park: (d,q, theta) -> (alpha,beta) */
inline Vec2 inv_park(const Vec2& dq, float theta) {
    float c = std::cos(theta);
    float s = std::sin(theta);
    float alpha =  c * dq.x - s * dq.y;
    float beta  =  s * dq.x + c * dq.y;
    return {alpha, beta};
}

} // namespace infinity::esc
