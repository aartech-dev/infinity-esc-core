#include "infinity_esc_core/board_info.hpp"

// Use the shared board-common shim that normalizes per-board headers.
#include "boards/board_common.hpp"

namespace infinity_esc_core {

    const char* board_name() {
        return ::infinity_esc_core::board::board_name();
    }

    const char* mcu_family() {
        return ::infinity_esc_core::board::mcu_family();
    }

    BoardInfo board_info() {
        BoardInfo bi{};
        // Prefer strongly-typed info() if present, otherwise fall back to names only.
        bi.name        = ::infinity_esc_core::board::board_name();
        bi.family      = ::infinity_esc_core::board::mcu_family();
        // Try to read fields from the optional board::info object if available.
#if __has_include("boards/board_common.hpp")
        // board_common.hpp guarantees inline constexpr 'info' with pwm/deadtime in our tree.
        using ::infinity_esc_core::board::info;
        bi.pwm_freq_hz = info.pwm_freq_hz;
        bi.deadtime_ns = info.deadtime_ns;
#endif
        return bi;
    }

} // namespace infinity_esc_core
