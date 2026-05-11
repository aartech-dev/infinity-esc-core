/**
 * @file bootloader_empty.cpp
 * @brief Empty TU selected when the bootloader module is disabled (Core).
 *
 * Selected by CMake when INF_ESC_CORE_BOOTLOADER=OFF. Provides no
 * symbols and reserves no storage; exists solely to give the
 * inf_esc_core_bootloader_obj OBJECT library at least one TU so the
 * build does not produce an empty archive.
 *
 * [placeholder-version: bootloader_empty.cpp v2]
 */

namespace inf_esc_core::bootloader::empty {
static constexpr int kBootloaderEmpty = 0;
} // namespace inf_esc_core::bootloader::empty
