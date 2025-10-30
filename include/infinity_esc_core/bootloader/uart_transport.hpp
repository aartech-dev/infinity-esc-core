#pragma once
/**
 * @file uart_transport.hpp
 * @brief Bootloader UART transport (stub).
 *
 * Goals:
 *  - Tiny, dependency-free API usable on both host and MCU targets.
 *  - Replaceable TX/RX callbacks (HAL, POSIX, etc.).
 */

#include <cstddef>
#include <cstdint>
#include <functional>

namespace infinity_esc_core::bootloader {

    struct UartConfig {
        uint32_t baud = 115200;
        uint8_t  parity = 0;  // 0=none, 1=odd, 2=even
        uint8_t  stop   = 1;  // 1 or 2
    };

    using TxFn = std::function<int(const uint8_t*, std::size_t)>;
    using RxFn = std::function<int(uint8_t*, std::size_t, uint32_t /*timeout_ms*/)>;

    class UartTransport {
    public:
        UartTransport() = default;

        void set_io(TxFn tx, RxFn rx) { tx_ = std::move(tx); rx_ = std::move(rx); }
        void set_config(const UartConfig& c) { cfg_ = c; }

        // Simple request/response style transaction.
        // Returns number of bytes received, or <0 on error.
        int transact(const uint8_t* req, std::size_t req_n,
                     uint8_t* resp, std::size_t resp_max,
                     uint32_t timeout_ms);

    private:
        UartConfig cfg_{};
        TxFn tx_{};
        RxFn rx_{};
    };

} // namespace infinity_esc_core::bootloader
