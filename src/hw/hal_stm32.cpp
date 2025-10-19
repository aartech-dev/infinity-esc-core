#include "infinity_esc_core/hal_stm32.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

namespace infinity::esc::hal {

// -----------------------------------------------------------------------------
// Local portable stub drivers so the core links on host and CI.
// Boards will replace these with real implementations.
// -----------------------------------------------------------------------------
namespace {

class UartStub final : public drv::UartDriver {
public:
    bool init(uint32_t /*baud rate*/) override { return true; }
    bool tx(uint8_t /*byte*/) override { return true; }
    bool rx(uint8_t& /*out*/) override { return false; }
};

class AdcStub final : public drv::AdcDriver {
public:
    bool init() override { return true; }
    bool readRaw(uint8_t /*channel*/, uint16_t& out) override { out = 0; return true; }
    bool readVoltage(uint8_t /*channel*/, float& volts) override { volts = 0.0f; return true; }
};

class PwmStub final : public drv::PwmDriver {
public:
    bool init(float /*pwm_frequency_hz*/) override { return true; }
    void setDuty(float duty_u, float duty_v, float duty_w) override {
        auto clamp = [](float v){ return std::max(0.0f, std::min(1.0f, v)); };
        _du[0] = clamp(duty_u);
        _du[1] = clamp(duty_v);
        _du[2] = clamp(duty_w);
    }
    void setEnabled(bool enabled) override { _enabled = enabled; }
private:
    float _du[3]{0.0f, 0.0f, 0.0f};
    bool  _enabled{false};
};

UartStub g_uart_stub;
AdcStub  g_adc_stub;
PwmStub  g_pwm_stub;

std::atomic<uint32_t> g_us{0};

} // namespace

// -----------------------------------------------------------------------------
// HAL facade implementation
// -----------------------------------------------------------------------------
static drv::UartDriver* s_uart = &g_uart_stub;
static drv::AdcDriver*  s_adc  = &g_adc_stub;
static drv::PwmDriver*  s_pwm  = &g_pwm_stub;

bool init() {
    (void)s_uart->init(115200);
    (void)s_adc->init();
    (void)s_pwm->init(20000.0f); // 20 kHz default
    g_us.store(0);
    return true;
}

uint32_t get_time_us() {
    // Host stub: not wall-clock accurate, but monotonic and sufficient for tests.
    return g_us.fetch_add(1000); // +1000 us per call
}

void delay_us(uint32_t usec) {
    std::this_thread::sleep_for(std::chrono::microseconds(usec));
}

drv::UartDriver* uart() { return s_uart; }
drv::AdcDriver*  adc()  { return s_adc;  }
drv::PwmDriver*  pwm()  { return s_pwm;  }

void set_uart(drv::UartDriver* u) { s_uart = (u ? u : &g_uart_stub); }
void set_adc (drv::AdcDriver* a)  { s_adc  = (a ? a : &g_adc_stub);  }
void set_pwm (drv::PwmDriver* p)  { s_pwm  = (p ? p : &g_pwm_stub);  }

} // namespace infinity::esc::hal
