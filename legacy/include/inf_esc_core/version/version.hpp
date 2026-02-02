#pragma once
/**
 * @file version.hpp
 * @brief Project version constants exported to code.
 *
 * Values come from target compile definitions:
 *  - inf_esc_VERSION_MAJOR
 *  - inf_esc_VERSION_MINOR
 *  - inf_esc_VERSION_PATCH
 */

#ifndef inf_esc_VERSION_MAJOR
#define inf_esc_VERSION_MAJOR 1
#endif
#ifndef inf_esc_VERSION_MINOR
#define inf_esc_VERSION_MINOR 1
#endif
#ifndef inf_esc_VERSION_PATCH
#define inf_esc_VERSION_PATCH 0
#endif

#define inf_esc_XSTR(x) #x
#define inf_esc_STR(x) inf_esc_XSTR(x)

#define inf_esc_VERSION_STRING \
inf_esc_STR(inf_esc_VERSION_MAJOR) "." \
inf_esc_STR(inf_esc_VERSION_MINOR) "." \
inf_esc_STR(inf_esc_VERSION_PATCH)

namespace inf_esc_core {
    // Use these in code/tests/telemetry headers if needed
    inline constexpr int VERSION_MAJOR = inf_esc_VERSION_MAJOR;
    inline constexpr int VERSION_MINOR = inf_esc_VERSION_MINOR;
    inline constexpr int VERSION_PATCH = inf_esc_VERSION_PATCH;

    inline constexpr const char* VERSION_STR = inf_esc_VERSION_STRING;
} // namespace inf_esc_core
