/**
 * @file input_host_stub.cpp
 * @brief Bare host fallback for the unified motor input symbols (Core).
 *
 * Selected by CMake when INF_ESC_CORE_INPUT_PROFILE=host_stub (host /
 * test builds with no platform HAL linked). Provides the unified motor
 * input C symbols defined in api_input.hpp by returning deterministic
 * zeros: no throttle, no flags, no ERPM.
 *
 * Hot-path role: this is NOT a no-op test fixture. When linked it runs on
 * the inner-loop tick path the same as any other backend; the constant-0
 * accessors are intentional, branchless and trivially inlined by the
 * compiler. Treat changes here with the same scrutiny as other input TUs.
 *
 * Concurrency: stateless. Safe to call from the inner-loop producer.
 *
 * [placeholder-version: input_host_stub.cpp v4]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/init_registry/api_init_registry.hpp>

namespace {

::inf_esc_core::init_registry::InitStatus
host_stub_backend_init() noexcept {
    // Intentional no-op. The registry entry registers presence so the
    // section is non-empty even on host builds without a real
    // platform HAL; the audit (which runs only on ARM builds) catches
    // a host_stub leak by its symbol name (`*_host_stub*`), not by
    // its registry entry — host builds are not audited.
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}

}  // namespace

// v2.1.0 Phase 2 migration.
INF_ESC_REGISTER_INIT_V2(
    motor_input_host_stub,
    &host_stub_backend_init,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);

extern "C" {

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return 0u;
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return 0u;
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    return 0u;
}

} // extern "C"
