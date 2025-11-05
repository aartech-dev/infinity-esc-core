// HAL compatibility shim for minimal boards (e.g., Remora v1.0 / AT32F421).
// Provides missing multi-phase and fault-helper APIs expected by core.
// Comments in English per project rule.

#include <stdint.h>

namespace inf_esc_core {
namespace hal {

// These legacy per-channel primitives are expected to exist in vendor HALs:
void write_pwm(uint8_t channel, float duty);     // 0=A, 1=B, 2=C
bool pwm_fault_active();                         // true if the current fault is active
void pwm_arm_outputs(bool enable);               // arms/disarms outputs

// --- Newer convenience APIs expected by core ---

// Write all three phases in one call (maps to per-channel writes).
void write_pwm(float a, float b, float c) {
    write_pwm(0u, a);
    write_pwm(1u, b);
    write_pwm(2u, c);
}

// Sticky/latched fault query; for minimal HW, alias to "active".
bool pwm_fault_latched() {
    return pwm_fault_active();
}

// Separate gate-driver fault; minimal boards alias to PWM fault.
bool gate_fault_active() {
    return pwm_fault_active();
}

// Clear fault; for minimal HW, re-arm outputs as a best-effort clear.
void pwm_fault_clear() {
    // Best-effort: disarm then re-arm to clear simple latches.
    pwm_arm_outputs(false);
    pwm_arm_outputs(true);
}

} // namespace hal
} // namespace inf_esc_core
