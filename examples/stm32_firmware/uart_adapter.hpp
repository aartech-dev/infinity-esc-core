#pragma once
#include <cstddef>
#include <cstdint>

namespace example_uart {

  /**
   * Minimal UART adapter for the example firmware.
   *
   * On host builds:
   *  - write() goes to stdout
   *  - read_nonblocking() returns 0 (no RX by default)
   *
   * On MCU builds:
   *  - weak board-layer functions can override the behavior:
   *      bool  board_uart_init();
   *      size_t board_uart_write(const char* data, size_t n);
   *      size_t board_uart_read_nonblocking(char* buf, size_t max_n);
   */
  bool   init();
  size_t write(const char* data, size_t n);
  size_t read_nonblocking(char* buf, size_t max_n);

  // Convenience sink for telemetry writers: int(const char*, size_t)
  inline int sink(const char* data, size_t n) {
    return static_cast<int>(write(data, n));
  }

} // namespace example_uart
