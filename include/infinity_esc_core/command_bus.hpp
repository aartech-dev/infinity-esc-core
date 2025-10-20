#pragma once
#include <cstdint>
#include <cstddef>
#include <functional>
#include <string_view>
#include <string>

namespace infinity_esc_core {

  // Simple ASCII command bus (line-based) for eCom/Remora style control.
  // Supported commands (examples):
  //   ARM
  //   DISARM
  //   CLEAR_FAULTS
  //   SET_IQ <refA>
  //   SET_ID <refA>
  //   GET_STATUS
  //
  // Hook into firmware by wiring RX bytes to feed() and providing callbacks.

  struct CommandCallbacks {
    std::function<void()> arm;
    std::function<void()> disarm;
    std::function<void()> clear_faults;
    std::function<void(float)> set_iq;
    std::function<void(float)> set_id;
    std::function<void()> get_status; // typically triggers one telemetry frame
  };

  class CommandBus {
  public:
    void set_callbacks(const CommandCallbacks& cb) { cb_ = cb; }
    // Feed a chunk of RX bytes; returns number of bytes consumed
    size_t feed(const char* data, size_t n);

  private:
    void handle_line_(std::string_view line);
    CommandCallbacks cb_;
    static float parse_float_(std::string_view s, bool& ok);
    std::string buf_;
  };

} // namespace infinity_esc_core
