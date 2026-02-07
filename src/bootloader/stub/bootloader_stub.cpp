/**
 * @file bootloader_stub.cpp
 * @brief Bootloader stub implementation for host or bring-up.
 *
 * [placeholder-version: bootloader_stub.cpp v1]
 */

#include <inf_esc_core/bootloader/api/api_bootloader.hpp>

namespace boot_api = inf_esc_core::bootloader::api;

namespace {

static boot_api::BootloaderState g_state{};
static bool g_loaded = false;

static void bootloader_stub_init() {
    g_state = boot_api::BootloaderState{};
    g_state.magic = 0x42535431u;
    g_state.active_slot = static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppA);
    g_state.pending = 0;
    g_state.health_a = 1;
    g_state.health_b = 1;
    g_state.run_count_a = 0;
    g_state.run_count_b = 0;
    g_state.crc = 0;
    g_loaded = true;
}

} // namespace

extern "C" {

void inf_esc_core_bootloader_api_rev_1() noexcept {
}

void inf_esc_core_bootloader_get_state(boot_api::BootloaderState* out) noexcept {
    if (!out) {
        return;
    }
    if (!g_loaded) {
        bootloader_stub_init();
    }
    *out = g_state;
}

void inf_esc_core_bootloader_set_state(const boot_api::BootloaderState* st) noexcept {
    if (!st) {
        return;
    }
    g_state = *st;
    g_loaded = true;
}

std::uint8_t inf_esc_core_bootloader_active_slot() noexcept {
    if (!g_loaded) {
        bootloader_stub_init();
    }
    return g_state.active_slot;
}

void inf_esc_core_bootloader_mark_ok() noexcept {
    if (!g_loaded) {
        bootloader_stub_init();
    }

    if (g_state.active_slot == static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppA)) {
        g_state.health_a = 1;
        ++g_state.run_count_a;
    } else {
        g_state.health_b = 1;
        ++g_state.run_count_b;
    }

    g_state.pending = 0;
}

void inf_esc_core_bootloader_mark_fail() noexcept {
    if (!g_loaded) {
        bootloader_stub_init();
    }

    if (g_state.active_slot == static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppA)) {
        g_state.health_a = 0;
        g_state.active_slot = static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppB);
    } else {
        g_state.health_b = 0;
        g_state.active_slot = static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppA);
    }

    g_state.pending = 1;
}

void inf_esc_core_bootloader_get_flash_layout(boot_api::BootloaderFlashLayout* out) noexcept {
    if (!out) {
        return;
    }
    *out = boot_api::BootloaderFlashLayout{};
}

} // extern "C"
