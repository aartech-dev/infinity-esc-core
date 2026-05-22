/*
 * @file init_registry.cpp
 * @brief Init-registry iterator. Walks the inf_esc_init_list linker
 *        section in link order and calls every registered backend
 *        init function once per boot.
 *
 * See `<inf_esc_core/init_registry/api_init_registry.hpp>` for the
 * registration macro and the architectural rationale (closes the
 * 2026-05-21 silent-no-spin bug class at the architectural level —
 * orchestrator no longer needs to know which ABIs exist, backends
 * announce themselves into the section).
 *
 * Concurrency: single-threaded boot path. Backends register at
 * static-init time so the section content is fixed before any code
 * runs.
 *
 * Hot vs cold: this TU is COLD — it runs once per boot. Production
 * `--gc-sections` keeps it because `inner_orchestrator_init()`
 * references `inf_esc_core_run_init_registry`.
 *
 * [placeholder-version: init_registry.cpp v2]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>

extern "C" void inf_esc_core_run_init_registry() noexcept {
    const ::inf_esc_core::init_registry::init_fn_t* const begin =
        ::inf_esc_core::init_registry::__start_inf_esc_init_list;
    const ::inf_esc_core::init_registry::init_fn_t* const end =
        ::inf_esc_core::init_registry::__stop_inf_esc_init_list;

    // Invoke each entry in link order. Null entries (the anchor) are
    // skipped — they exist only to keep the section non-empty on
    // degenerate builds with zero backends.
    for (const ::inf_esc_core::init_registry::init_fn_t* p = begin;
         p < end; ++p) {
        if (*p) {
            (*p)();
        }
    }
}

// Empty-section anchor. When NO backend in the link graph uses
// INF_ESC_REGISTER_INIT, the linker would leave __start_/__stop_
// undefined and the link fails. Emit one null entry here so the
// section is never empty. The iterator skips null entries —
// harmless at runtime, but it keeps the link working in degenerate
// test builds (e.g. a host-only CI run that pulls Core but no
// backends).
//
// `extern "C"` for the same reason INF_ESC_REGISTER_INIT uses it:
// keep the symbol name unmangled so the audit can grep
// `_inf_esc_init_registry_anchor` directly.
extern "C" const ::inf_esc_core::init_registry::init_fn_t
    _inf_esc_init_registry_anchor
    __attribute__((used, section("inf_esc_init_list"))) = nullptr;
