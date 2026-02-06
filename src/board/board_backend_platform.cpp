/*
 * @file board_backend_platform.cpp
 * @brief Generic board backend (Core).
 *
 * This fallback backend is MCU-agnostic and does not parse board details.
 * External board repos are expected to provide their own backend TU.
 *
 * [placeholder-version: board_backend_platform.cpp v4]
 */

#include <inf_esc_core/board/board_api.hpp>

namespace board_api = inf_esc_core::board::api;

namespace {

  static board_api::init_hook_t g_hook = nullptr;

  static inline const char* board_name_value() noexcept {
    return "Generic Board";
  }

  static inline const char* mcu_family_value() noexcept {
    return "Unknown";
  }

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
    info.board_name = board_name_value();
    info.board_variant = "generic";
    info.board_version = "0.0.0";
    info.mcu_family = mcu_family_value();
    info.fet_output_name = "";
    info.fet_reverse_name = "";
    return info;
  }

} // namespace

extern "C" {

void inf_esc_core_hal_board_api_rev_1() noexcept {}

const char* inf_esc_core_hal_board_name() noexcept {
  return board_name_value();
}

const char* inf_esc_core_hal_board_mcu_family() noexcept {
  return mcu_family_value();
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
