// File: src/update/update_package.cpp
#include <../../include/inf_esc_core/update/update_package.hpp>

namespace inf_esc_core::update {

    uint32_t crc32(const uint8_t* data, std::size_t n) {
        uint32_t crc = 0xFFFFFFFFu;
        while (n--) {
            crc ^= *data++;
            for (int i = 0; i < 8; ++i) {
                const uint32_t mask = -(crc & 1u);
                crc = (crc >> 1) ^ (0xEDB88320u & mask);
            }
        }
        return ~crc;
    }

} // namespace inf_esc_core::update
