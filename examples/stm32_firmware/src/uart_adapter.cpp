#include "uart_adapter.hpp"
#include <cstdio>

namespace example_uart {

  extern "C" bool board_uart_init() { return false; }
  extern "C" std::size_t board_uart_write(const char*, std::size_t) { return 0; }
  extern "C" std::size_t board_uart_read_nonblocking(char*, std::size_t) { return 0; }

  static bool s_board_uart = false;

  bool init() {
    s_board_uart = board_uart_init();
    return true; // stdout fallback is always usable
  }

  std::size_t write(const char* data, std::size_t n) {
    if (s_board_uart) {
      const std::size_t w = board_uart_write(data, n);
      if (w) return w;
    }
    return std::fwrite(data, 1, n, stdout);
  }

  std::size_t read_nonblocking(char* buf, std::size_t max_n) {
    if (s_board_uart) return board_uart_read_nonblocking(buf, max_n);
    (void)buf; (void)max_n;
    return 0;
  }

} // namespace example_uart
