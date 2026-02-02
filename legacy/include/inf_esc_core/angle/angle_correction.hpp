#pragma once
/*
 * include/inf_esc_core/angle/angle_correction.hpp
 * [placeholder-version: angle_correction.hpp v1]
 *
 * Ultra-lightweight correction models for sensorless angle estimation.
 * - No HAL, no RTOS.
 * - Works with tiny linear model (y = a0 + a1*x1 + a2*x2) or a 2D LUT.
 * - Inputs are assumed pre-normalized to small ranges to avoid heavy math.
 */

#include <cstdint>
#include <cstddef>
#include <type_traits>

namespace inf_esc_core::angle {

// -----------------------------
// Linear correction y = a0 + a1*x1 + a2*x2
// -----------------------------
struct LinearCorrection {
    float a0{0.0f};
    float a1{0.0f};
    float a2{0.0f};

    // Compute correction in degrees (or electrical radians if you prefer).
    // The caller decides units; keep it consistent across the pipeline.
    inline float operator()(float x1, float x2) const noexcept {
        return a0 + a1 * x1 + a2 * x2;
    }
};

// -----------------------------
// Compact 2D LUT with bilinear interpolation
// -----------------------------
template <std::size_t NX, std::size_t NY>
struct LUT2D {
    // Uniform grid: x in [x_min, x_max], y in [y_min, y_max]
    float x_min{0.0f}, x_max{1.0f};
    float y_min{0.0f}, y_max{1.0f};

    // Grid values (row-major: x index first, then y)
    float grid[NX][NY]{};

    // Fast bilinear interpolate; inputs outside range are clamped.
    inline float interpolate(float x, float y) const noexcept {
        const float sx = (x - x_min) * (NX - 1) / (x_max - x_min);
        const float sy = (y - y_min) * (NY - 1) / (y_max - y_min);

        int ix = static_cast<int>(sx);
        int iy = static_cast<int>(sy);

        if (ix < 0) { ix = 0; }
        if (iy < 0) { iy = 0; }
        if (ix > static_cast<int>(NX - 2)) { ix = NX - 2; }
        if (iy > static_cast<int>(NY - 2)) { iy = NY - 2; }

        const float fx = sx - ix;
        const float fy = sy - iy;

        const float v00 = grid[ix][iy];
        const float v10 = grid[ix + 1][iy];
        const float v01 = grid[ix][iy + 1];
        const float v11 = grid[ix + 1][iy + 1];

        const float v0 = v00 + (v10 - v00) * fx;
        const float v1 = v01 + (v11 - v01) * fx;
        return v0 + (v1 - v0) * fy;
    }
};

// -----------------------------
// Unified holder populated by generated header
// -----------------------------
enum class ModelKind : std::uint8_t { Linear = 0, Lut2D = 1 };

template <std::size_t NX, std::size_t NY>
struct CorrectionModel {
    ModelKind       kind{ModelKind::Linear};
    LinearCorrection linear{};
    LUT2D<NX, NY>    lut{};

    inline float eval(float x1, float x2) const noexcept {
        return (kind == ModelKind::Linear)
            ? linear(x1, x2)
            : lut.interpolate(x1, x2);
    }
};

} // namespace inf_esc_core::angle
