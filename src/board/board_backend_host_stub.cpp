/**
 * @file board_backend_host_stub.cpp
 * @brief Bare baseline TU for the board backend (Core, host build).
 *
 * Selected by CMake when INF_ESC_CORE_BOARD_BACKEND=host_stub (host /
 * test builds with no platform board repo linked). Provides the unified
 * board C symbols defined in board_api.hpp by reporting a "Host Stub"
 * identity and zero-valued timing / IDs.
 *
 * Hot-path role: this is NOT a no-op test fixture. When linked it serves
 * the read-only identity / info accessors that diagnostic and validation
 * code call at any time; the backing values are static literals and
 * trivially inlined by the compiler.
 *
 * Concurrency: stateless apart from the optional g_hook init pointer,
 * which is set at startup and read once from init().
 *
 * [placeholder-version: board_backend_host_stub.cpp v4]
 */

#include <inf_esc_core/board/board_api.hpp>

namespace board_api = inf_esc_core::board::api;

namespace {

  static board_api::init_hook_t g_hook = nullptr;

  static inline board_api::BoardStaticInfo board_info_value() noexcept {
    // Value-init zeroes every numeric field including any future
    // additions; only the human-readable string descriptors need
    // explicit values for this stub identity.
    board_api::BoardStaticInfo info{};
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
