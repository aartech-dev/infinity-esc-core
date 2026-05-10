/**
 * @file board_backend_platform.cpp
 * @brief Generic platform board backend TU (Core).
 *
 * Selected by CMake when INF_ESC_CORE_BOARD_BACKEND=platform and no
 * external board repo registers its own backend TU through the CMake
 * extension hook. MCU-agnostic and intentionally does not parse board
 * details; external board repos are expected to provide their own
 * backend TU for fully-populated identity and timing.
 *
 * Hot-path role: identical to the host-stub backend — read-only
 * identity / info accessors, no per-tick work.
 *
 * Concurrency: stateless apart from the optional g_hook init pointer,
 * which is set at startup and read once from init().
 *
 * [placeholder-version: board_backend_platform.cpp v5]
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
    // Value-init zeroes every numeric field including any future
    // additions; only the human-readable string descriptors need
    // explicit values for this generic identity.
    board_api::BoardStaticInfo info{};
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
