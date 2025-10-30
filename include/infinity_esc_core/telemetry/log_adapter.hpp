// include/infinity_esc_core/telemetry/log_adapter.hpp
#pragma once
/**
 * @file log_adapter.hpp
 * @brief Placeholder for ESCape32-compatible JSON logging adapter.
 *        Will later translate internal telemetry frames to ESCape32 JSON schema.
 */

#include <string>
#include <cstdint>

namespace infinity_esc_core::telemetry::log {

    /** Log level enumeration (compatible with ESCape32 JSON schema). */
    enum class Level : uint8_t {
        Info = 0,
        Warning,
        Error,
        Debug,
      };

    /** ESCape32-compatible JSON event payload builder (stub). */
    class Adapter {
    public:
        static std::string make_event_json(Level level, const std::string& msg);
        static void push(Level level, const std::string& msg);
    };

} // namespace infinity_esc_core::telemetry::log
