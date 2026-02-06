/*
 * @file board_backend_host_stub.cpp
 * @brief Host stub board backend (Core).
 *
 * [placeholder-version: board_backend_host_stub.cpp v3]
 */

#include <inf_esc_core/board/board_api.hpp>

namespace board_api = inf_esc_core::board::api;

namespace {

  static board_api::init_hook_t g_hook = nullptr;

  static inline board_api::BoardStaticInfo board_info_value() noexcept {
    board_api::BoardStaticInfo info{};
    info.pwm_freq_hz = 0.0F;
    info.deadtime_ns = 0U;
    info.board_id = 0U;
    info.board_variant_id = 0U;
    info.board_version_major = 0U;
    info.board_version_minor = 0U;
    info.board_version_patch = 0U;
    info.mcu_id = 0U;
    info.fet_output_id = 0U;
    info.fet_reverse_id = 0U;
    info.flags = 0U;
    info.board_name = "Host Stub";
    info.board_variant = "host";
    info.board_version = "0.0.0";
    info.mcu_family = "Host";
    info.fet_output_name = "";
    info.fet_reverse_name = "";
    return info;
  }

} // namespace

extern "C" {

void inf_esc_core_hal_board_api_rev_1() noexcept {}

const char* inf_esc_core_hal_board_name() noexcept {
  return "Host Stub";
}

const char* inf_esc_core_hal_board_mcu_family() noexcept {
  return "Host";
}

void inf_esc_core_hal_board_register_hw_init(board_api::init_hook_t fn) noexcept {
  g_hook = fn;
}

void inf_esc_core_hal_board_init() noexcept {
  if (g_hook) {
    g_hook();
  }
}

void inf_esc_core_hal_board_get_info(board_api::BoardStaticInfo* out) noexcept {
  if (!out) {
    return;
  }
  *out = board_info_value();
}

} // extern "C"
