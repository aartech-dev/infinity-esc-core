#pragma once
/**
 * @file version.hpp
 * @brief Project version constants exported to code.
 *
 * Values come from target compile definitions:
 *  - INFINITY_ESC_VERSION_MAJOR
 *  - INFINITY_ESC_VERSION_MINOR
 *  - INFINITY_ESC_VERSION_PATCH
 */

#ifndef INFINITY_ESC_VERSION_MAJOR
#define INFINITY_ESC_VERSION_MAJOR 1
#endif
#ifndef INFINITY_ESC_VERSION_MINOR
#define INFINITY_ESC_VERSION_MINOR 1
#endif
#ifndef INFINITY_ESC_VERSION_PATCH
#define INFINITY_ESC_VERSION_PATCH 0
#endif

#define INFINITY_ESC_XSTR(x) #x
#define INFINITY_ESC_STR(x) INFINITY_ESC_XSTR(x)

#define INFINITY_ESC_VERSION_STRING \
INFINITY_ESC_STR(INFINITY_ESC_VERSION_MAJOR) "." \
INFINITY_ESC_STR(INFINITY_ESC_VERSION_MINOR) "." \
INFINITY_ESC_STR(INFINITY_ESC_VERSION_PATCH)

namespace infinity_esc_core {
    // Use these in code/tests/telemetry headers if needed
    inline constexpr int VERSION_MAJOR = INFINITY_ESC_VERSION_MAJOR;
    inline constexpr int VERSION_MINOR = INFINITY_ESC_VERSION_MINOR;
    inline constexpr int VERSION_PATCH = INFINITY_ESC_VERSION_PATCH;

    inline constexpr const char* VERSION_STR = INFINITY_ESC_VERSION_STRING;
} // namespace infinity_esc_core
