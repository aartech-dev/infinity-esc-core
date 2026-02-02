#include <inf_esc_core/hw/dshot_decoder.hpp>
#include <inf_esc_core/hal/hal_dshot.hpp>  // low-level access

namespace inf_esc_core::hw {

static volatile DShotFrame g_frame{};

void DShotDecoder::init() noexcept {
    hal::dshot_init();
}

void DShotDecoder::on_dma_update() noexcept {
    uint16_t bits = hal::dshot_read_word();
    // Simple checksum verify (4-bit CRC)
    uint16_t payload = bits >> 4;
    uint8_t  checksum = bits & 0xF;
    uint8_t  calc = ((payload >> 8) ^ (payload >> 4) ^ payload) & 0xF;
    g_frame.valid = (checksum == calc);
    g_frame.raw_value = payload;
    g_frame.telemetry = payload & 1;
}

DShotFrame DShotDecoder::last_frame() const noexcept { return g_frame; }

float DShotDecoder::throttle_normalized() const noexcept {
    if (!g_frame.valid) return 0.0f;
    return static_cast<float>(g_frame.raw_value & 0x7FF) / 2047.0f;
}

} // namespace inf_esc_core::hw
