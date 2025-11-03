#pragma once
/**
 * @file board_select.hpp
 * @brief Heuristic parser for free-form board names (host-only helper).
 *
 * Usage (host builds):
 *   auto sel = board_select::from_freeform(user_input);
 *   if (!sel.known) { print suggestions; }
 *   else { sel.canonical_id == "remora_v12"; sel.overlay_hint is path-like; }
 *
 * NOTE: Firmware selection remains compile-time via -DESC_BOARD and overlays.
 */

#include <string>
#include <algorithm>
#include <cctype>

namespace board_select {

struct Selection {
  bool        known = false;
  std::string canonical_id;   // "remora_v10" | "remora_v12" | "remora_v20"
  std::string overlay_hint;   // "boards/remora/v10/overlay.cmake", etc.
  std::string pretty_name;    // "Remora 1.0", ...
};

// -- helpers ---------------------------------------------------------------

inline std::string lower_only_alnum(std::string s) {
  std::string out; out.reserve(s.size());
  for (unsigned char c : s) {
    if (std::isalnum(c)) out.push_back(static_cast<char>(std::tolower(c)));
  }
  return out;
}

inline bool contains(const std::string& h, const std::string& n) {
  return h.find(n) != std::string::npos;
}

inline Selection make_sel(const char* canon, const char* pretty, const char* vtag) {
  Selection s;
  s.known         = true;
  s.canonical_id  = canon;               // e.g. "remora_v12"
  s.pretty_name   = pretty;              // e.g. "Remora 1.2"
  s.overlay_hint  = std::string("boards/remora/") + vtag + "/overlay.cmake"; // v10 | v12 | v20
  return s;
}

// -- main parser -----------------------------------------------------------

inline Selection from_freeform(const std::string& freeform) {
  const std::string norm = lower_only_alnum(freeform);

  // Quick exits for exact-ish ids
  if (norm == "remorav10" || norm == "remora10" || norm == "v10") {
    return make_sel("remora_v10", "Remora 1.0", "v10");
  }
  if (norm == "remorav12" || norm == "remora12" || norm == "v12") {
    return make_sel("remora_v12", "Remora 1.2", "v12");
  }
  if (norm == "remorav20" || norm == "remora20" || norm == "v20") {
    return make_sel("remora_v20", "Remora 2.0", "v20");
  }

  // Heuristics: contains "remora" and some digits
  if (contains(norm, "remora")) {
    if (contains(norm, "20")) return make_sel("remora_v20", "Remora 2.0", "v20");
    if (contains(norm, "12")) return make_sel("remora_v12", "Remora 1.2", "v12");
    if (contains(norm, "10") || contains(norm, "100")) // tolerate "1.0"
      return make_sel("remora_v10", "Remora 1.0", "v10");
  } else {
    // Bare versions like "1.2", "1_0", "2.0", "R12", "r20"
    if (contains(norm, "20")) return make_sel("remora_v20", "Remora 2.0", "v20");
    if (contains(norm, "12")) return make_sel("remora_v12", "Remora 1.2", "v12");
    if (contains(norm, "10") || contains(norm, "100")) return make_sel("remora_v10", "Remora 1.0", "v10");
  }

  // Unknown
  return {};
}

// Returns a short help text for unknown inputs
inline const char* help_text() {
  return
    "Supported boards (free-form accepted):\n"
    "  - Remora 1.0   (aliases: remora_v10, v10, remora-1.0)\n"
    "  - Remora 1.2   (aliases: remora_v12, v12, remora-1.2)\n"
    "  - Remora 2.0   (aliases: remora_v20, v20, remora-2.0)\n"
    "Build-time flag (firmware): -DESC_BOARD=remora_v10|remora_v12|remora_v20\n";
}

} // namespace board_select
