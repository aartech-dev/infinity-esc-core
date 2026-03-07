[placeholder-version: BOARDS.md v8]

# Board API and ABI

This document defines the Core board API and the expected ABI surface for board repositories.
Core is HAL-only and HAL-free at the source level. Register-level ABI belongs to Engine and is
not part of Core. Board repos provide the implementation as a separate translation unit.

## Contract header

Include:

- `include/inf_esc_core/board/board_api.hpp`

## Required C symbols

Board backends must provide exactly one implementation of these symbols:

- `void inf_esc_core_hal_board_api_rev_1() noexcept;`
- `const char* inf_esc_core_hal_board_name() noexcept;`
- `const char* inf_esc_core_hal_board_mcu_family() noexcept;`
- `void inf_esc_core_hal_board_register_hw_init(void (*)()) noexcept;`
- `void inf_esc_core_hal_board_init() noexcept;`
- `void inf_esc_core_hal_board_get_info(inf_esc_core::board::api::BoardStaticInfo* out) noexcept;`

These are wrapped by inline helpers in the header.

## BoardStaticInfo

`BoardStaticInfo` provides timing, IDs, and descriptors. Use 0 or empty string when unknown.

- `pwm_freq_hz` - PWM frequency in Hz (float).
- `deadtime_ns` - deadtime in ns (u32).
- `board_id` - board family or catalog ID (u32).
- `board_variant_id` - variant or revision ID (u32).
- `board_version_major` / `board_version_minor` / `board_version_patch` - semantic version components (u32).
- `mcu_id` - MCU catalog ID (u32).
- `fet_output_id` / `fet_reverse_id` - FET catalog IDs (u32).
- `flags` - board-defined feature flags (u32).
- `board_name` / `board_variant` / `board_version` - human-readable strings.
- `mcu_family` - human-readable MCU family string.
- `fet_output_name` / `fet_reverse_name` - human-readable FET names.

## HAL guard

Core requires the compile-time define:

- `INF_ESC_PLATFORM_HAL`

This is enforced by `#error` guards in the ABI headers.
All Core HAL ABI symbols use the `inf_esc_core_hal_` prefix.

## Internal ABI docs (private)

Core also maintains machine-readable ABI/API notes under `docs/internal/`.
This is the required reading order and maintenance policy:

- Start at `docs/internal/INDEX.md` and follow its module map.
- Treat `docs/internal/` as source-of-truth for ABI/API, in addition to code.
- Update `docs/internal/` in the same change whenever ABI/API changes.
- Other projects and agents (Engine, board repos) depend on these docs.
- The folder is git-ignored and private, but must be kept current.

## Board entrypoint (board.cmake)

Core can include a board repo entrypoint when this CMake cache variable is set:

- `INF_ESC_CORE_BOARD_ENTRY=/path/to/board.cmake`

The entrypoint must:

- add exactly one backend TU to `inf_esc_core_board_obj`, and
- set `INF_ESC_CORE_BOARD_SELECTED=ON` in the current scope.

The board repo may define and consume its own cache variables such as:

- `BOARD_VARIANT`
- `BOARD_IMPL` (for example `hal` or `reg`)

Core does not interpret these values.

If the entrypoint needs to bypass Core selection logic, it may set:

- `INF_ESC_CORE_BOARD_OVERRIDE=ON`

Core does not parse or interpret board variants or MCU types. The board repo defines that.

## Backend selection (Core fallback)

Core selects one backend TU via CMake:

- `INF_ESC_CORE_BOARD_BACKEND=platform` (default for MCU builds)
- `INF_ESC_CORE_BOARD_BACKEND=host_stub` (default for host builds)

To fully override selection (external repo supplies the TU), set:

- `INF_ESC_CORE_BOARD_OVERRIDE=ON`

## No MCU or board knowledge in Core

Core does not parse or select MCU families or board names.
Board repositories must provide the backend TU that implements the ABI.

## Example board backend TU

Minimal C++ example:

```
#include <inf_esc_core/board/board_api.hpp>

using inf_esc_core::board::api::BoardStaticInfo;
using inf_esc_core::board::api::init_hook_t;

static init_hook_t g_hook = nullptr;

extern "C" {
void inf_esc_core_hal_board_api_rev_1() noexcept {}
const char* inf_esc_core_hal_board_name() noexcept { return "My Board"; }
const char* inf_esc_core_hal_board_mcu_family() noexcept { return "STM32G4"; }
void inf_esc_core_hal_board_register_hw_init(init_hook_t fn) noexcept { g_hook = fn; }
void inf_esc_core_hal_board_init() noexcept { if (g_hook) { g_hook(); } }
void inf_esc_core_hal_board_get_info(BoardStaticInfo* out) noexcept {
  if (!out) return;
  out->pwm_freq_hz = 20000.0f;
  out->deadtime_ns = 400U;
  out->board_id = 0x00010001U;
  out->board_variant_id = 0x00000002U;
  out->board_version_major = 1U;
  out->board_version_minor = 2U;
  out->board_version_patch = 0U;
  out->mcu_id = 0x32473334U; // example
  out->fet_output_id = 0x00000010U;
  out->fet_reverse_id = 0x00000020U;
  out->flags = 0U;
  out->board_name = "My Board";
  out->board_variant = "v1.2";
  out->board_version = "1.2.0";
  out->mcu_family = "STM32G4";
  out->fet_output_name = "JMSL0302AU";
  out->fet_reverse_name = "TPN1R603PL";
}
}
```

Core remains HAL-free; board repos may use HAL, but keep heavy init out of early hooks.
