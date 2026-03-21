[placeholder-version: BOARDS.md v9]

# Core Board ABI Boundary

This document defines the Core-side board ABI boundary.

## Core ownership
- Core owns the HAL-facing board ABI only.
- Core does not own register-level board ABI.
- Core does not interpret product names, board families or board variants beyond the opaque values returned through the ABI.

## Contract header
- `include/inf_esc_core/board/board_api.hpp`

## Required C symbols
- `void inf_esc_core_hal_board_api_rev_1() noexcept;`
- `const char* inf_esc_core_hal_board_name() noexcept;`
- `const char* inf_esc_core_hal_board_mcu_family() noexcept;`
- `void inf_esc_core_hal_board_register_hw_init(void (*)()) noexcept;`
- `void inf_esc_core_hal_board_init() noexcept;`
- `void inf_esc_core_hal_board_get_info(inf_esc_core::board::api::BoardStaticInfo* out) noexcept;`

## Board entrypoint rule
- Core may consume one external `board.cmake` entrypoint through `INF_ESC_CORE_BOARD_ENTRY`.
- The entrypoint must add exactly one TU into `inf_esc_core_board_obj` or explicitly override selection.
- This is a transitional integration point, not a statement that Core owns the board repo.

## Forbidden assumptions in Core docs
- no product-specific release process
- no private register implementation detail
- no Engine provider naming as if it were Core ABI
- no board-family marketing or hardware catalog as Core source-of-truth

## Source-of-truth companions
- `../../schema/repo_identity.json`
- `../../schema/modules/startup_bootstrap_contract.json`
- `../../schema/modules/bootloader_api.json`
