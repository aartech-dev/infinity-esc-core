#pragma once
/*
 * @file api_bootloader_baseline_state.hpp
 * @brief MIT-licensed baseline FSM helpers for bootloader state.
 *
 * The shared shape that both the public Remora lane and the private Remora
 * lane (and any future board) need: initialise a BootloaderState with the
 * canonical magic, mark health on success/failure, expose get/set, and
 * compute the BootloaderFlashLayout from a few primitive values without any
 * board-specific magic embedded.
 *
 * Commercial extensions (CRC validation, flash-page mirror persistence,
 * native OTA packet handling, single/dual slot latch logic) live in
 * esc.engine, not in Core. This header intentionally stays minimal and
 * board-agnostic.
 *
 * [placeholder-version: api_bootloader_baseline_state.hpp v1]
 */

#include <cstdint>

#include <inf_esc_core/bootloader/api/api_bootloader.hpp>

namespace inf_esc_core::bootloader::api {

// Canonical bootloader-state magic ("BST1" in little endian).
inline constexpr std::uint32_t kBootloaderStateMagicV1 = 0x42535431u;

// ---------------------------------------------------------------------------
// Baseline state lifecycle.
// ---------------------------------------------------------------------------

inline void baseline_init_state(BootloaderState& state) noexcept {
    state = BootloaderState{};
    state.magic = kBootloaderStateMagicV1;
    state.active_slot = static_cast<std::uint8_t>(BootloaderSlot::AppA);
    state.pending = 0u;
    state.health_a = 1u;
    state.reserved0 = 0u;
    state.run_count_a = 0u;
    state.crc = 0u;
}

inline void baseline_get_state(const BootloaderState& state, BootloaderState* out) noexcept {
    if (!out) {
        return;
    }
    *out = state;
}

inline void baseline_set_state(BootloaderState& dst, const BootloaderState* src) noexcept {
    if (!src) {
        return;
    }
    dst = *src;
}

inline std::uint8_t baseline_active_slot(const BootloaderState& state) noexcept {
    return state.active_slot;
}

inline void baseline_mark_ok(BootloaderState& state) noexcept {
    state.health_a = 1u;
    if (state.run_count_a != 0xFFFFFFFFu) {
        ++state.run_count_a;
    }
    state.pending = 0u;
}

inline void baseline_mark_fail(BootloaderState& state) noexcept {
    state.health_a = 0u;
    state.pending = 0u;
}

// ---------------------------------------------------------------------------
// Baseline flash layout assembly. Board layer feeds primitive values; this
// helper writes them into the wire-stable BootloaderFlashLayout struct.
// ---------------------------------------------------------------------------

struct BaselineFlashLayoutInputs {
    std::uint32_t flash_base;
    std::uint32_t flash_bytes;
    std::uint32_t page_bytes;
    std::uint32_t boot_base;
    std::uint32_t boot_bytes;
    std::uint32_t app_base;
    std::uint32_t app_bytes;
    std::uint32_t cfg_base;
    std::uint32_t cfg_bytes;
    std::uint32_t vtor_app_offset;
};

inline void baseline_fill_flash_layout(const BaselineFlashLayoutInputs& in,
                                       BootloaderFlashLayout* out) noexcept {
    if (!out) {
        return;
    }
    *out = BootloaderFlashLayout{};
    out->flash_base = in.flash_base;
    out->flash_bytes = in.flash_bytes;
    out->page_bytes = in.page_bytes;
    out->bl_base = in.boot_base;
    out->bl_bytes = in.boot_bytes;
    out->appa_base = in.app_base;
    out->appa_bytes = in.app_bytes;
    out->cfg_base = in.cfg_base;
    out->cfg_bytes = in.cfg_bytes;
    out->vtor_app_offset = in.vtor_app_offset;
}

} // namespace inf_esc_core::bootloader::api
