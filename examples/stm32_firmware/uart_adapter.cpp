#include "uart_adapter.hpp"
#include <cstdio>

namespace example_uart {

  // ---- Weak board overrides (MCU can provide concrete versions) ----
  extern "C" __attribute__((weak))
  bool board_uart_init() { return false; }

  extern "C" __attribute__((weak))
  size_t board_uart_write(const char* /*data*/, size_t /*n*/) { return 0; }

  extern "C" __attribute__((weak))
  size_t board_uart_read_nonblocking(char* /*buf*/, size_t /*max_n*/) { return 0; }

  // ---- Adapter impl ----
  static bool s_board_uart = false;

  bool init() {
    s_board_uart = board_uart_init();
    return true; // always usable (stdout fallback)
  }

  size_t write(const char* data, size_t n) {
    if (s_board_uart) {
      const size_t w = board_uart_write(data, n);
      if (w) return w;
      // fallback on failure
    }
    return std::fwrite(data, 1, n, stdout);
  }

  size_t read_nonblocking(char* buf, size_t max_n) {
    if (s_board_uart) {
      return board_uart_read_nonblocking(buf, max_n);
    }
    // Host fallback: no RX by default
    (void)buf; (void)max_n;
    return 0;
  }

} // namespace example_uart
