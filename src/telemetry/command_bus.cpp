#include "infinity_esc_core/command_bus.hpp"
#include <cctype>
#include <cstdlib>   // strtof
#include <cerrno>

namespace infinity_esc_core {

size_t CommandBus::feed(const char* data, size_t n) {
  buf_.append(data, n);
  size_t consumed = 0;
  for (;;) {
    const auto pos = buf_.find('\n');
    if (pos == std::string::npos) break;
    std::string line = buf_.substr(0, pos);
    // Trim CR
    if (!line.empty() && line.back() == '\r') line.pop_back();
    handle_line_(std::string_view{line});
    buf_.erase(0, pos + 1);
    consumed += pos + 1;
  }
  return consumed;
}

void CommandBus::handle_line_(std::string_view line) {
  auto ieq = [](char a, char b){
    return std::toupper(static_cast<unsigned char>(a)) ==
           std::toupper(static_cast<unsigned char>(b));
  };

  auto starts = [&](std::string_view pfx) {
    if (pfx.size() > line.size()) return false;
    for (size_t i = 0; i < pfx.size(); ++i) if (!ieq(line[i], pfx[i])) return false;
    return true;
  };

  if (starts("ARM")) {
    if (cb_.arm) cb_.arm();
    return;
  }
  if (starts("DISARM")) {
    if (cb_.disarm) cb_.disarm();
    return;
  }
  if (starts("CLEAR_FAULTS")) {
    if (cb_.clear_faults) cb_.clear_faults();
    return;
  }
  if (starts("SET_IQ")) {
    // SET_IQ <val>
    size_t sp = line.find_first_of(" \t");
    if (sp != std::string::npos) {
      bool ok=false;
      float v = parse_float_(line.substr(sp+1), ok);
      if (ok && cb_.set_iq) cb_.set_iq(v);
    }
    return;
  }
  if (starts("SET_ID")) {
    // SET_ID <val>
    size_t sp = line.find_first_of(" \t");
    if (sp != std::string::npos) {
      bool ok=false;
      float v = parse_float_(line.substr(sp+1), ok);
      if (ok && cb_.set_id) cb_.set_id(v);
    }
    return;
  }
  if (starts("GET_STATUS")) {
    if (cb_.get_status) cb_.get_status();
    return;
  }
  // Unknown: ignore silently
}

float CommandBus::parse_float_(std::string_view s, bool& ok) {
  // Trim ASCII whitespace
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e-1]))) --e;

  // Copy the trimmed slice to a small temporary buffer for strtof (null-terminated)
  // This avoids relying on std::from_chars(float) which may be unavailable.
  char buf[48]; // plenty for typical command numbers
  size_t len = e > b ? (e - b) : 0;
  if (len >= sizeof(buf)) len = sizeof(buf) - 1;
  for (size_t i = 0; i < len; ++i) buf[i] = s[b + i];
  buf[len] = '\0';

  // Parse using C-locale strtof
  errno = 0;
  char* endp = nullptr;
  float v = std::strtof(buf, &endp);

  // Valid if at least one char consumed and no ERANGE
  ok = (endp != buf) && (errno == 0);
  return v;
}

} // namespace infinity_esc_core
