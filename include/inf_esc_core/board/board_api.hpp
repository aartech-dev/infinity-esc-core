#pragma once
/*
 * @file board_api.hpp
 * @brief Board API/ABI contract for Core and board repos.
 *
 * This header defines the stable board contract without HAL dependencies.
 * The implementation is selected by linking exactly one backend TU.
 *
 * [placeholder-version: board_api.hpp v4]
 */

#include <inf_esc_core/base/types.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

namespace inf_esc_core::board::api {

  using base::u32;
  using base::f32;

  struct BoardStaticInfo {
    // Timing configuration.
    f32 pwm_freq_hz;
    u32 deadtime_ns;

    // Machine-readable identifiers (0 if unknown).
    u32 board_id;
    u32 board_variant_id;
    u32 board_version_major;
    u32 board_version_minor;
    u32 board_version_patch;
    u32 mcu_id;

    // FET identifiers (0 if unknown).
    u32 fet_output_id;
    u32 fet_reverse_id;

    // Board-defined feature flags.
    u32 flags;

    // Human-readable descriptors (null-terminated, static storage).
    const char* board_name;
    const char* board_variant;
    const char* board_version;
    const char* mcu_family;
    const char* fet_output_name;
    const char* fet_reverse_name;
  };

  using init_hook_t = void(*)();

  namespace detail {

    extern "C" {

    // Link-time API revision gate for this header contract.
    void inf_esc_core_hal_board_api_rev_1() noexcept;

    // Board identity.
    const char* inf_esc_core_hal_board_name() noexcept;
    const char* inf_esc_core_hal_board_mcu_family() noexcept;

    // Optional init hook registration and init call.
    void inf_esc_core_hal_board_register_hw_init(init_hook_t fn) noexcept;
    void inf_esc_core_hal_board_init() noexcept;

    // Static metadata.
    void inf_esc_core_hal_board_get_info(BoardStaticInfo* out) noexcept;

    } // extern "C"

  } // namespace detail

  inline void init() noexcept {
    void (*volatile rev)() noexcept = &detail::inf_esc_core_hal_board_api_rev_1;
    (void)rev;
    detail::inf_esc_core_hal_board_init();
  }

  inline const char* name() noexcept {
    return detail::inf_esc_core_hal_board_name();
  }

  inline const char* mcu_family() noexcept {
    return detail::inf_esc_core_hal_board_mcu_family();
  }

  inline void register_hw_init(init_hook_t fn) noexcept {
    detail::inf_esc_core_hal_board_register_hw_init(fn);
  }

  inline BoardStaticInfo info() noexcept {
    BoardStaticInfo out{};
    detail::inf_esc_core_hal_board_get_info(&out);
    return out;
  }

} // namespace inf_esc_core::board::api
