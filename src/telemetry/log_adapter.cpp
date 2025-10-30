// src/telemetry/log_adapter.cpp
#include "infinity_esc_core/telemetry/log_adapter.hpp"
#include <sstream>

namespace infinity_esc_core::telemetry::log {

    std::string Adapter::make_event_json(Level level, const std::string& msg) {
        // Placeholder JSON string
        std::ostringstream oss;
        oss << "{\"ver\":2,\"src\":\"core\",\"level\":" << static_cast<int>(level)
            << ",\"msg\":\"" << msg << "\"}";
        return oss.str();
    }

    void Adapter::push(Level level, const std::string& msg) {
        (void)level;
        (void)msg;
        // Later: route to telemetry bus or serial out
    }

} // namespace infinity_esc_core::telemetry::log
