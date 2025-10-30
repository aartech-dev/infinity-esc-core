#pragma once
/**
 * @file update_package.hpp
 * @brief Firmware update package (stub format) and signing placeholders.
 */

#include <cstdint>
#include <cstddef>
#include <array>

namespace infinity_esc_core::update {

    /** Fixed header stored in little-endian. */
    struct PackageHeader {
        uint32_t magic      = 0x49534543u; // 'ISEC'
        uint16_t version    = 0x0100;      // format version
        uint16_t flags      = 0;           // reserved
        uint32_t fw_size    = 0;           // payload size in bytes
        uint32_t fw_crc32   = 0;           // CRC32 of payload
        uint32_t app_version= 0;           // encoded app version (see version.hpp)
        std::array<uint8_t, 32> sig{};     // signature placeholder (e.g. HMAC/SHA256)
    };

    /** Trivial CRC32 (poly 0xEDB88320) */
    uint32_t crc32(const uint8_t* data, std::size_t n);

} // namespace infinity_esc_core::update
