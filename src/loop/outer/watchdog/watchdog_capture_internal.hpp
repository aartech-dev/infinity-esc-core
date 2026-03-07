#pragma once

#include <inf_esc_core/loop/outer/watchdog/api_unified_state.hpp>

namespace inf_esc_core::loop::outer::watchdog::capture::detail {

    void clear_capture() noexcept;

    void store_record(
        const inf_esc_core::loop::outer::watchdog::unified_state::api::UnifiedStateRecord&
            record) noexcept;

} // namespace inf_esc_core::loop::outer::watchdog::capture::detail
