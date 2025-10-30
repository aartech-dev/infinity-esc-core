#pragma once
/**
 * @file version.hpp
 * @brief Version helpers and encoding for boot/app sync.
 */

#include <cstdint>

#ifndef INFINITY_ESC_VERSION_MAJOR
#define INFINITY_ESC_VERSION_MAJOR 1
#endif
#ifndef INFINITY_ESC_VERSION_MINOR
#define INFINITY_ESC_VERSION_MINOR 1
#endif
#ifndef INFINITY_ESC_VERSION_PATCH
#define INFINITY_ESC_VERSION_PATCH 0
#endif

namespace infinity_esc_core::version {

    /** Pack x.y.z into 0x00XXYYZZ */
    constexpr uint32_t encode(uint8_t major, uint8_t minor, uint8_t patch) {
        return (uint32_t(major) << 16) | (uint32_t(minor) << 8) | uint32_t(patch);
    }

    constexpr uint32_t current() {
        return encode(INFINITY_ESC_VERSION_MAJOR,
                      INFINITY_ESC_VERSION_MINOR,
                      INFINITY_ESC_VERSION_PATCH);
    }

} // namespace infinity_esc_core::version
