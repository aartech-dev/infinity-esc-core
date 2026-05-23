/**
 * @file adc_input_host_stub.cpp
 * @brief Bare baseline TU for the common ADC raw input (Core).
 *
 * Selected by CMake when INF_ESC_CORE_ADC_INPUT_BACKEND=host_stub (any
 * build that does not link a platform ADC HAL). Provides the unified ADC
 * input C symbols defined in api_adc_input.hpp by emitting a zero-filled
 * AdcInputSnapshot deterministically so downstream consumers see a
 * defined neutral baseline instead of uninitialised memory.
 *
 * Hot-path role: this is NOT a no-op test fixture. When linked it runs
 * on the inner-loop tick path the same as the platform backend; the
 * single value-init store is intentional, branchless and trivially
 * inlined by the compiler. Treat changes here with the same scrutiny as
 * adc_input_platform.cpp.
 *
 * Concurrency: stateless. Safe to call from the inner-loop producer.
 *
 * [placeholder-version: adc_input_host_stub.cpp v3]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>

namespace adc_input_api = inf_esc_core::loop::common::adc::input::api;

extern "C" {

void inf_esc_core_adc_input_api_rev_1() noexcept {}

void inf_esc_core_adc_input_init() noexcept {}

void inf_esc_core_adc_input_make_snapshot(
    adc_input_api::AdcInputSnapshot* out) noexcept {
    if (!out) {
        return;
    }
    // Value-init zeroes every field including any future additions; do
    // not list per-field assignments here because they would silently
    // drift if AdcInputSnapshot grows.
    *out = adc_input_api::AdcInputSnapshot{};
}

} // extern "C"

namespace {
// v2.1.0 Phase 3.B registry wrapper. Host-stub init is a no-op but the
// registration keeps introspection consistent across backends.
::inf_esc_core::init_registry::InitStatus
adc_input_host_stub_init_v2() noexcept {
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

INF_ESC_REGISTER_INIT_V2(
    adc_input_host_stub,
    &adc_input_host_stub_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);
