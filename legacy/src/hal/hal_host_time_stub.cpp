// Host-only time stubs for unit tests.
// Comments in English per project rules.

#include <cstdint>
#include <chrono>
#include <thread>

namespace inf_esc_core {
namespace hal {

// Returns monotonic microseconds since process start.
uint32_t get_time_us() {
    using namespace std::chrono;
    static const auto t0 = steady_clock::now();
    return static_cast<uint32_t>(
        duration_cast<microseconds>(steady_clock::now() - t0).count());
}

// Sleep for the requested microseconds.
void delay_us(uint32_t usec) {
    std::this_thread::sleep_for(std::chrono::microseconds(usec));
}

} // namespace hal
} // namespace inf_esc_core
