#include "../../include/inf_esc_core/board/board_info.hpp"

// Use the shared board-common shim that normalizes per-board headers.
#include "boards/board_common.hpp"

namespace inf_esc_core {

    const char* board_name() {
        return ::inf_esc_core::board::board_name();
    }

    const char* mcu_family() {
        return ::inf_esc_core::board::mcu_family();
    }

    BoardInfo board_info() {
        BoardInfo bi{};
        // Prefer strongly-typed info() if present, otherwise fall back to names only.
        bi.name        = ::inf_esc_core::board::board_name();
        bi.family      = ::inf_esc_core::board::mcu_family();
        // Try to read fields from the optional board::info object if available.
#if __has_include("boards/board_common.hpp")
        // board_common.hpp guarantees inline constexpr 'info' with pwm/deadtime in our tree.
        using ::inf_esc_core::board::info;
        bi.pwm_freq_hz = info.pwm_freq_hz;
        bi.deadtime_ns = info.deadtime_ns;
#endif
        return bi;
    }

} // namespace inf_esc_core
