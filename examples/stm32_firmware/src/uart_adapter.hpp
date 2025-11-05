#pragma once
#include <cstddef>

namespace example_uart {

  // Board-level weak hooks (MCU can override in C linkage)
  extern "C" bool board_uart_init();
  extern "C" std::size_t board_uart_write(const char* data, std::size_t n);
  extern "C" std::size_t board_uart_read_nonblocking(char* buf, std::size_t max_n);

  // Adapter API
  bool   init();
  std::size_t write(const char* data, std::size_t n);
  std::size_t read_nonblocking(char* buf, std::size_t max_n);

  // Simple sink for telemetry writers
  inline std::size_t sink(const char* data, std::size_t n) { return write(data, n); }

} // namespace example_uart
