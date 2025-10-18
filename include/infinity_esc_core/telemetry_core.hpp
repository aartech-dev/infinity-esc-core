#pragma once
/**
 * @file telemetry_core.hpp
 * @brief Communication and telemetry interface.
 */

namespace infinity::esc {

class TelemetryCore {
public:
    /** Send one telemetry frame */
    static void send();
};

} // namespace infinity::esc
