#include <cstring>
#include "infinity_esc_core/bootloader/boot_control.hpp"

// Helper to map current slot to the "other" one (AppA <-> AppB)
namespace infinity_esc_core::flash {
  inline Slot other(Slot s) noexcept {
    return (s == Slot::AppA) ? Slot::AppB : Slot::AppA;
  }
}

namespace infinity_esc_core::boot {

namespace {
// Host stub: keep the state static. MCU should persist in a flash CFG region.
static BootState g_state{};
static bool g_loaded = false;

// Small CRC32 for state
static std::uint32_t crc32(const std::uint8_t* p, std::size_t n) {
  std::uint32_t c = 0xFFFFFFFFu;
  for (std::size_t i = 0; i < n; ++i) {
    c ^= p[i];
    for (int b = 0; b < 8; ++b) {
      const std::uint32_t m = -(c & 1u);
      c = (c >> 1) ^ (0xEDB88320u & m);
    }
  }
  return ~c;
}

// Recalculate CRC over BootState except the crc field itself
static void recalc_crc(BootState& st) {
  st.crc = 0;
  st.crc = crc32(reinterpret_cast<const std::uint8_t*>(&st),
                 sizeof(BootState));
}

} // namespace

bool load_state(BootState& out) {
  if (!g_loaded) {
    std::memset(&g_state, 0, sizeof(g_state));
    g_state.magic      = 0x42535431u;
    g_state.activeSlot = static_cast<std::uint8_t>(flash::Slot::AppA);
    g_state.healthA    = 1;
    g_state.healthB    = 1;
    recalc_crc(g_state);
    g_loaded = true;
  }
  out = g_state;
  return true;
}

bool store_state(const BootState& st) {
  g_state = st;
  return true;
}

flash::Slot active_slot() {
  BootState st{};
  (void)load_state(st);
  if (st.magic != 0x42535431u) return flash::Slot::AppA;
  return (st.activeSlot == static_cast<std::uint8_t>(flash::Slot::AppB))
           ? flash::Slot::AppB : flash::Slot::AppA;
}

void mark_boot_ok() {
  BootState st{};
  (void)load_state(st);
  if (active_slot() == flash::Slot::AppA) {
    st.healthA = 1;
    ++st.runCountA;
  } else {
    st.healthB = 1;
    ++st.runCountB;
  }
  st.pending = 0;
  recalc_crc(st);
  (void)store_state(st);
}

void mark_boot_fail_and_request_rollback() {
  BootState st{};
  (void)load_state(st);
  const auto cur = active_slot();
  if (cur == flash::Slot::AppA) st.healthA = 0; else st.healthB = 0;
  st.activeSlot = static_cast<std::uint8_t>(flash::other(cur));
  st.pending    = 1;
  recalc_crc(st);
  (void)store_state(st);
}

} // namespace infinity_esc_core::boot
