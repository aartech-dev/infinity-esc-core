#include <infinity_esc_core/bootloader/uart_transport.hpp>

namespace infinity_esc_core::bootloader {

    // Very small framing: [LEN][PAYLOAD][CRC16(low)][CRC16(high)]
    static uint16_t crc16_ibm(const uint8_t* p, std::size_t n) {
        uint16_t crc = 0xFFFF;
        while (n--) {
            crc ^= *p++;
            for (int i = 0; i < 8; ++i)
                crc = (crc & 1) ? (crc >> 1) ^ 0xA001u : (crc >> 1);
        }
        return crc;
    }

    int UartTransport::transact(const uint8_t* req, std::size_t req_n,
                                uint8_t* resp, std::size_t resp_max,
                                uint32_t timeout_ms) {
        if (!tx_ || !rx_ || !req || req_n == 0) return -1;

        // Build frame
        uint8_t hdr[1] = { static_cast<uint8_t>(req_n & 0xFF) };
        const uint16_t c = crc16_ibm(req, req_n);
        uint8_t tail[2] = { static_cast<uint8_t>(c & 0xFF), static_cast<uint8_t>(c >> 8) };

        if (tx_(hdr, sizeof(hdr)) != (int)sizeof(hdr)) return -2;
        if (tx_(req, req_n) != (int)req_n)             return -3;
        if (tx_(tail, sizeof(tail)) != (int)sizeof(tail)) return -4;

        // Read answer header (LEN)
        uint8_t rlen = 0;
        if (rx_(&rlen, 1, timeout_ms) != 1) return -5;
        if (rlen == 0 || rlen > resp_max)   return -6;

        // Read payload and CRC
        if (rx_(resp, rlen, timeout_ms) != rlen) return -7;
        uint8_t rcrc[2] = {0,0};
        if (rx_(rcrc, 2, timeout_ms) != 2) return -8;

        const uint16_t c2 = crc16_ibm(resp, rlen);
        if (rcrc[0] != (c2 & 0xFF) || rcrc[1] != (c2 >> 8)) return -9;

        return (int)rlen;
    }

} // namespace infinity_esc_core::bootloader
