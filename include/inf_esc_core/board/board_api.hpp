#pragma once
/**
 * @file board_api.hpp
 * @brief Board API / ABI contract between Core and board repos.
 *
 * Stable board contract: identity strings, machine-readable IDs, timing
 * configuration and the init-hook protocol. The Core consumer interface
 * is fixed; the implementation is selected by linking exactly one
 * backend TU (host_stub, platform, or an external board-repo TU
 * registered through the CMake extension hook).
 *
 * Although the contract itself is portable, this header still requires a
 * non-empty INF_ESC_PLATFORM_HAL token because the linked backend must
 * have a HAL identity for the rev-symbol gate; the static_assert below
 * rejects an empty -DINF_ESC_PLATFORM_HAL= just like the other HAL
 * contracts in Core.
 *
 * Concurrency: init() is called once at startup. info() / name() /
 * mcu_family() are read-only and may be called from any context after
 * init(); backends are expected to return pointers into static storage.
 *
 * [placeholder-version: board_api.hpp v6]
 */

#include <inf_esc_core/base/types.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

// Reject empty -DINF_ESC_PLATFORM_HAL= : the bare defined() check above
// accepts any expansion including the empty token, which lets a
// misconfigured board link with no HAL identity. Stringify and require a
// non-empty literal at compile time.
#define INF_ESC_DETAIL_BOARD_HAL_TOKEN_(x) #x
#define INF_ESC_DETAIL_BOARD_HAL_TOKEN(x) INF_ESC_DETAIL_BOARD_HAL_TOKEN_(x)
static_assert(sizeof(INF_ESC_DETAIL_BOARD_HAL_TOKEN(INF_ESC_PLATFORM_HAL)) > 1,
    "INF_ESC_PLATFORM_HAL must be a non-empty identifier (e.g. -DINF_ESC_PLATFORM_HAL=<mcu_family_id>; the literal is opaque to Core).");
#undef INF_ESC_DETAIL_BOARD_HAL_TOKEN
#undef INF_ESC_DETAIL_BOARD_HAL_TOKEN_

namespace inf_esc_core::board::api {

  using base::u32;
  using base::f32;

  /**
   * @brief Static board identity and timing record returned by the
   *        platform board backend.
   *
   * Wire layout: numeric fields first (timing, IDs, FET identifiers,
   * flags), then six const-char-pointer descriptors that point into
   * static storage owned by the board backend. The complete record is
   * returned by `info()` and consumed by validation tooling.
   */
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

    // FET identifiers (0 if unknown). output covers the forward-drive
    // FET set; reverse covers an optional reverse-drive set on boards
    // that ship a separate reverse-direction power stage.
    u32 fet_output_id;
    u32 fet_reverse_id;

    // Board-defined feature flags.
    u32 flags;

    // Human-readable descriptors (null-terminated, static storage owned
    // by the board backend; never freed by Core).
    const char* board_name;
    const char* board_variant;
    const char* board_version;
    const char* mcu_family;
    const char* fet_output_name;
    const char* fet_reverse_name;
  };

  // BoardStaticInfo holds platform-sized const char* pointers, so
  // sizeof() depends on the pointer width of the target ABI. The
  // production target is a 32-bit Cortex-M MCU (sizeof(void*) == 4);
  // host x86_64 builds use 64-bit pointers and therefore see a larger
  // record. Both layouts are pinned below so any field reorder is caught
  // on either build.
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
  static_assert(sizeof(BoardStaticInfo) == 68,
      "BoardStaticInfo ABI size must be 68 bytes on 32-bit (target) ABI; bump rev symbol on intentional change");
#elif defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8
  static_assert(sizeof(BoardStaticInfo) == 96,
      "BoardStaticInfo ABI size must be 96 bytes on 64-bit (host) ABI; bump rev symbol on intentional change");
#endif
  static_assert(alignof(BoardStaticInfo) == alignof(const char*),
      "BoardStaticInfo alignment must match a pointer; bump rev symbol on intentional change");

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
    // Linker-pinned revision gate: direct call replaces the older
    // volatile-pointer trick and survives LTO/DCE. A missing or
    // mismatched board backend fails to link instead of producing UB at
    // runtime.
    detail::inf_esc_core_hal_board_api_rev_1();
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
