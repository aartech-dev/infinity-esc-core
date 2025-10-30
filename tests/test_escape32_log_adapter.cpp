// tests/test_escape32_log_adapter.cpp
// ESCCORE-110 – Smoke test for ESCape32 JSON log adapter (no gtest dependency)

#include <cassert>
#include <string>
#include <iostream>

#include "infinity_esc_core/telemetry/log_adapter.hpp"

using infinity_esc_core::telemetry::log::Adapter;
using infinity_esc_core::telemetry::log::Level;

static void expect_contains(const std::string& haystack, const std::string& needle) {
    if (haystack.find(needle) == std::string::npos) {
        std::cerr << "[FAIL] expected to find: " << needle << "\n"
                  << "       in: " << haystack << std::endl;
        assert(false && "substring not found");
    }
}

int main() {
    // Build a JSON event
    const std::string json = Adapter::make_event_json(Level::Info, "hello");

    // Very light shape checks
    expect_contains(json, "\"ver\":2");
    expect_contains(json, "\"src\":\"core\"");
    expect_contains(json, "\"level\":0");      // Level::Info == 0
    expect_contains(json, "\"msg\":\"hello\"");

    // push() is a no-op, must not throw or crash
    Adapter::push(Level::Info, "noop");

    std::cout << "[OK] log adapter smoke passed\n";
    return 0;
}
