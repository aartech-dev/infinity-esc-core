#pragma once
/**
 * @file api_init_registry.hpp
 * @brief Linker-section-based init registry. Each backend TU registers
 *        its own init function pointer into the `inf_esc_init_list`
 *        linker section; the orchestrator iterates that section at
 *        boot and calls every registered init in link order.
 *
 * The 2026-05-21 motor bring-up audit found that
 * `inner_orchestrator_init()` was supposed to invoke every backend's
 * `_init` symbol but in practice the only ones called were the ones
 * the orchestrator's source file remembered to call by hand. New
 * backends silently joined the link graph as dead code, eligible for
 * `--gc-sections` removal, and any latch they needed to publish at
 * boot stayed at its zero default. Concrete symptom: motor refused
 * to spin because the input bridge read a never-published latch.
 *
 * This registry closes that gap by inverting the dependency: backends
 * announce themselves into the `inf_esc_init_list` section with
 * `INF_ESC_REGISTER_INIT(symbol_id, fn)`. The orchestrator calls
 * `inf_esc_core_run_init_registry()` once at boot, which walks
 * `__start_inf_esc_init_list` → `__stop_inf_esc_init_list` and invokes
 * every entry. Adding a new ABI is a one-line registration in the
 * backend TU — the orchestrator file never moves and the audit just
 * checks the section contains the right entries.
 *
 * Concurrency: the iterator runs once on the single-threaded boot
 * path. Backends register at static-init time (link-time, no runtime
 * cost). The iterator itself touches only constant data plus the
 * function-pointer call — no shared mutable state.
 *
 * Section layout: each entry is exactly one `init_fn_t` (function
 * pointer). No struct, no priority sort, no padding. Link order
 * decides invocation order; for boot-critical ordering use the
 * conventional naming scheme below.
 *
 * Naming convention (link order ≈ priority):
 *   inf_esc_init_list.<digit>  — sub-section name. GCC + ld sorts
 *                                sub-sections lexicographically when
 *                                `SORT(*(inf_esc_init_list.*))` is in
 *                                the linker script. Until that ships,
 *                                rely on link order (deterministic
 *                                inside a static archive, ordered by
 *                                CMake target_sources for direct
 *                                source links).
 *
 * Section naming: `inf_esc_init_list` (no leading dot — required so
 * GCC/ld auto-generate the `__start_*` / `__stop_*` linker symbols
 * the iterator dereferences). Section is preserved across
 * `--gc-sections` because the orchestrator references its bounds.
 *
 * [placeholder-version: api_init_registry.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::init_registry {

using init_fn_t = void (*)() noexcept;

/**
 * @brief Walk the inf_esc_init_list section once and call every
 *        registered init function in link order.
 *
 * Called from `inner_orchestrator_init()` after the explicit board
 * / HAL / safety prereqs run, so every ABI surface that publishes a
 * latch or arms a peripheral runs before the first inner-loop tick.
 * Null entries are skipped (the anchor in init_registry.cpp has
 * fn=nullptr to keep the section non-empty even on degenerate
 * builds with no backends).
 */
extern "C" void inf_esc_core_run_init_registry() noexcept;

/**
 * @brief Synthetic linker-provided symbols at the section bounds.
 *        Public for tooling / introspection; the iterator uses them
 *        internally.
 */
extern "C" {
extern const init_fn_t __start_inf_esc_init_list[];
extern const init_fn_t __stop_inf_esc_init_list[];
}

}  // namespace inf_esc_core::init_registry

/**
 * @brief Register a backend's init function in the registry.
 *
 * Usage in a backend TU:
 *
 *     static void my_backend_init() noexcept { ... }
 *     INF_ESC_REGISTER_INIT(my_backend, my_backend_init);
 *
 * `symbol_id` must be a valid C identifier — it becomes the suffix
 * of the entry's link symbol so multiple registrations in different
 * TUs do not collide. `init_fn` is a `void (*)() noexcept`.
 *
 * Implementation notes:
 *  - `extern "C"` so GCC emits the symbol with the literal name
 *    `_inf_esc_init_entry_<symbol_id>` — no Itanium-ABI mangling —
 *    making nm-based audit tooling find it directly. External
 *    linkage with a unique `symbol_id` is safe because board CMake
 *    selects exactly one backend per build per ABI surface.
 *  - `[[gnu::used]]` blocks the compiler from eliding the entry
 *    when no other code in the same TU references it.
 *  - `[[gnu::section("inf_esc_init_list")]]` places the function-
 *    pointer entry in the registry section.
 */
#ifdef INF_ESC_REGISTRY_DISABLE
/* Test-only escape hatch: when a unit/bench TU `#include`s a backend
 * .cpp under a macro rename to A/B two backends in one binary, the
 * registry entry would duplicate the one shipped by the engine library
 * (or collide with the sibling backend's entry). Defining
 * `INF_ESC_REGISTRY_DISABLE` before the `#include` suppresses the
 * registration; the bench/unit TU then drives backend init manually.
 *
 * Production code MUST NOT define this macro. The Engine audit
 * helper verifies the section is non-empty in release ELFs.
 */
#define INF_ESC_REGISTER_INIT(symbol_id, init_fn)                             \
    static_assert(true, "INF_ESC_REGISTER_INIT requires trailing semicolon")
#else
#define INF_ESC_REGISTER_INIT(symbol_id, init_fn)                             \
    extern "C" const ::inf_esc_core::init_registry::init_fn_t                 \
        _inf_esc_init_entry_##symbol_id                                       \
        __attribute__((used, section("inf_esc_init_list"))) = (init_fn);      \
    static_assert(true, "INF_ESC_REGISTER_INIT requires trailing semicolon")
#endif
