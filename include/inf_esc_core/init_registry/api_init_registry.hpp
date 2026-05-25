#pragma once
/**
 * @file api_init_registry.hpp
 * @brief Linker-section-based init / capability / introspection registry.
 *
 * The registry is the single backstop ("perälauta") that links every
 * TU-level subsystem (Core, Engine, Board) into one self-describing
 * list. If a subsystem does not register itself, it does not exist
 * from the system's point of view: its init is never called and the
 * runtime cannot query its capability.
 *
 * ## Inner-loop safety contract — DRONE-CRITICAL
 *
 * **The inner-loop tick MUST NOT depend on, call into, or be blocked
 * by this registry.** A hung or slow registry walk would freeze the
 * motor pipeline. Read this contract before adding any caller:
 *
 *   - `inf_esc_core_run_init_registry_v2()` runs ONCE in
 *     `inner_orchestrator_init()` before any tick fires. If init hangs,
 *     the system never reaches `inner_orchestrator_tick()` — motor
 *     stays in safe state (PWM disabled, board uninitialised). This
 *     is the failure mode: a broken board needs human intervention.
 *
 *   - `inf_esc_core_for_each_init_entry()`,
 *     `inf_esc_core_find_init_entry_by_hash()`,
 *     `inf_esc_core_capability_active()`,
 *     `inf_esc_core_dump_registry()` are OUTER-LOOP / API / diagnostic
 *     only. NEVER call them from the inner-loop hot path. The
 *     orchestrator and host-API helpers are the intended callers.
 *
 *   - Per-tick feature dispatch lives in a SEPARATE Engine-side
 *     section (`inf_esc_engine_feature_list`, Phase 4 of v2.1.0 ABI
 *     migration) with a different schema — pure function pointers,
 *     no callbacks, linear walk. That section is bounded, fast, and
 *     safe to iterate at 96 kHz. This file's registry does not
 *     participate in the per-tick path.
 *
 *   - If a v2 init returns a non-`kOk` / non-`kAccepted` status, the
 *     orchestrator sets a sticky `g_boot_fault` flag. The inner-tick
 *     reads this flag at the very top and early-returns with a
 *     floating actuation frame. The tick LOOP still runs (so the
 *     watchdog stays petted), but no PWM output is produced.
 *
 * ## Three guarantees the registry enforces
 *
 *   1. **Init coverage** — every registered entry's `init_fn` is
 *      called exactly once at boot by `inf_esc_core_run_init_registry`.
 *      The 2026-05-21 audit found multiple TUs whose init was dead
 *      code (orchestrator forgot to call it manually). The registry
 *      inverts the dependency: TU declares "I'm here", the boot path
 *      walks the section and invokes everyone.
 *
 *   2. **Init status** — every init returns an `InitStatus` value
 *      modelled on HTTP-style codes (200 ok, 202 accepted-deferred,
 *      404 not-found, 500 hw-fault, 501 ABI mismatch, 502 misconfig,
 *      503 feature disabled). The iterator aggregates the results;
 *      if any non-ok / non-accepted return surfaces, the orchestrator
 *      enters a fail-safe state (motor disabled) instead of ticking
 *      on a half-initialised system.
 *
 *   3. **Self-introspection** — every entry carries a 16-bit symbol
 *      hash, a capability atom binding, and an opaque `data_ptr` that
 *      points at TU-owned data (config, state, runtime metrics,
 *      schema revision). The registry walker can enumerate entries
 *      by hash or by capability so tests, diagnostic tools, and
 *      capability gates do not need to know each TU by name.
 *
 * v2.1.0 ABI evolution (Phase 1 — additive):
 *   The original ABI (`init_fn_t = void(*)() noexcept`,
 *   `INF_ESC_REGISTER_INIT` writing a single function-pointer entry
 *   into `inf_esc_init_list`) remains untouched. The new ABI lives
 *   alongside under a v2 section (`inf_esc_init_list_v2`) so existing
 *   registrations continue to work. Migration is one TU at a time
 *   via `INF_ESC_REGISTER_INIT_V2(...)`. When the migration completes
 *   the old API is removed (see `MIGRATION` task list).
 *
 * Concurrency:
 *   The iterator runs once on the single-threaded boot path. Backends
 *   register at static-init time (link-time, no runtime cost). The
 *   iterator itself touches only constant data plus the
 *   function-pointer call — no shared mutable state.
 *
 * Section layout:
 *   v1: `inf_esc_init_list`     — array of `init_fn_t` (function ptr only).
 *   v2: `inf_esc_init_list_v2`  — array of `InitEntry` (16 B / entry on M4).
 *
 * Section naming (no leading dot): required so GCC/ld auto-generate
 * the `__start_*` / `__stop_*` linker symbols the iterator dereferences.
 * Section is preserved across `--gc-sections` because the orchestrator
 * references its bounds.
 *
 * [placeholder-version: api_init_registry.hpp v3]
 */

#include <inf_esc_core/base/types.hpp>

#include <cstdint>

namespace inf_esc_core::init_registry {

// =====================================================================
// v1 (legacy): function-pointer-only entry. Kept until every existing
// registration is migrated to v2. Do NOT add new uses of v1.
// =====================================================================

using init_fn_t = void (*)() noexcept;

/**
 * @brief Walk the inf_esc_init_list section once and call every
 *        registered v1 init function in link order.
 *
 * Called from `inner_orchestrator_init()` after the explicit board
 * / HAL / safety prereqs run, so every ABI surface that publishes a
 * latch or arms a peripheral runs before the first inner-loop tick.
 * Null entries are skipped (the anchor in init_registry.cpp has
 * fn=nullptr to keep the section non-empty even on degenerate
 * builds with no backends).
 *
 * v1 returns void — callers cannot tell whether any init failed.
 * Migrate to v2 (`inf_esc_core_run_init_registry_v2`) for the
 * status-checking iterator.
 */
extern "C" void inf_esc_core_run_init_registry() noexcept;

extern "C" {
extern const init_fn_t __start_inf_esc_init_list[];
extern const init_fn_t __stop_inf_esc_init_list[];
}

// =====================================================================
// v2 (Phase 1): status-returning init + data pointer + capability +
// introspection. New code uses INF_ESC_REGISTER_INIT_V2.
// =====================================================================

/**
 * @brief Status code returned by a v2 init function.
 *
 * Modelled on HTTP. 2xx = success (boot may proceed); 4xx / 5xx =
 * failure (orchestrator must fail-safe). The aggregate iterator
 * counts per-category and exposes the first failure for diagnostics.
 */
enum class InitStatus : std::uint16_t {
    kOk                  = 200,  ///< synchronous success
    kAccepted            = 202,  ///< accepted, will complete asynchronously
    kNotFound            = 404,  ///< ABI declared but not implemented on this board
    kHardwareFault       = 500,  ///< peripheral did not respond / register stayed undefined
    kAbiMismatch         = 501,  ///< revision gate compared and rejected
    kBoardMisconfigured  = 502,  ///< capability atoms inconsistent / contradictory
    kFeatureDisabled     = 503,  ///< feature compiled-in but runtime-disabled
};

/**
 * @brief Coarse kind tag for introspection / audit. The registry
 * walker can filter (e.g. "list all board inits") without parsing
 * symbol names.
 */
enum class EntryKind : std::uint8_t {
    kCoreInit   = 0,  ///< Core-side init (Core owns the symbol)
    kEngineInit = 1,  ///< Engine-side init
    kBoardInit  = 2,  ///< Board-side init (HW config)
    kFeatureGate = 3, ///< Per-tick feature (Engine feature_list parallel)
    kOther      = 4,  ///< reserved
};

/**
 * @brief v2 registry entry. Linker emits these into
 * `inf_esc_init_list_v2`; one entry per registered TU.
 *
 * Layout is wire-stable; `schema_rev` lets readers detect old
 * binaries when the layout evolves.
 */
struct InitEntry {
    InitStatus (*init_fn)() noexcept;   ///< boot init; runs once
    void* data_ptr;                      ///< TU-specific opaque (config/state/rev/metric)
    std::uint16_t symbol_hash;           ///< CRC16 of symbol_id literal
    std::uint16_t capability_atom_id;    ///< 0 = no atom binding
    EntryKind kind;                      ///< Core / Engine / Board / Feature
    std::uint8_t schema_rev;             ///< InitEntry layout revision (current = 2)
    std::uint8_t exec_priority;          ///< boot dispatch order: 0 first, 255 last
    std::uint8_t reserved[1];            ///< natural-alignment padding
};
// Size is naturally aligned to the platform pointer width:
//   Cortex-M (32-bit): 4 + 4 + 2 + 2 + 1 + 1 + 1 + 1 = 16 B
//   Host x86-64:       8 + 8 + 2 + 2 + 1 + 1 + 1 + 1 = 24 B (padded to 8-byte align)
// Either is fine: each binary compiles its own struct and the section
// stride matches. Lock both shapes so a future field addition can't
// accidentally drift without a schema_rev bump.
static_assert(sizeof(void*) != 4 || sizeof(InitEntry) == 16,
    "InitEntry must be 16 B on 32-bit targets (Cortex-M); bump schema_rev on intentional layout change");
static_assert(sizeof(void*) != 8 || sizeof(InitEntry) == 24,
    "InitEntry must be 24 B on 64-bit hosts; bump schema_rev on intentional layout change");

static constexpr std::uint8_t kInitEntrySchemaRevV1 = 1u;
static constexpr std::uint8_t kInitEntrySchemaRevV2 = 2u;

// Default boot priority for entries that have no specific ordering
// dependency. The compatibility macro
// `INF_ESC_REGISTER_INIT_V2(symbol_id, init_fn, data_ptr, kind, atom)`
// uses this; bump to a specific value with the explicit-priority
// macro `INF_ESC_REGISTER_INIT_V2_PRIO` for entries that must run
// before / after others. Recommended bands:
//   10 outer-loop infra (watchdog) — runs first
//   20-30 safety + simple stubs
//   50 default (most subsystems, no ordering constraint)
//   60-70 dependents of watchdog (runtime_config_publish, observability)
//   80-90 board HAL inits, late finalisers
static constexpr std::uint8_t kInitDefaultPriority = 50u;

/**
 * @brief Maximum number of registered init entries per build. The
 * boot iterator sorts the section into a small RAM dispatch array
 * sized at this; if registrations exceed it, overflow entries are
 * still init-called in section order at the END of the run (after
 * all priority-sorted entries) and a kBoardMisconfigured warning is
 * logged. 32 is generous for current builds (~19 entries in v2.1.0).
 */
static constexpr std::uint8_t kInitDispatchTableMax = 32u;

/**
 * @brief Aggregate result of one registry walk. Returned by the v2
 * iterator so the orchestrator can decide whether to enter the
 * runtime tick path or hold the motor in fail-safe.
 */
struct RegistryRunResult {
    std::uint32_t total_entries;
    std::uint32_t ok_count;             ///< kOk
    std::uint32_t accepted_count;       ///< kAccepted (deferred)
    std::uint32_t failed_count;         ///< 4xx + 5xx
    InitStatus    first_failure;        ///< undefined if failed_count == 0
    std::uint16_t first_failure_index;  ///< undefined if failed_count == 0
};

/**
 * @brief Walk the v2 section and call every registered init_fn in
 * link order. Returns aggregate counts + first failure for the
 * orchestrator's gate logic.
 *
 * The v1 iterator is invoked separately by callers that have not
 * yet migrated. During Phase 1 the orchestrator may call both.
 */
extern "C" RegistryRunResult inf_esc_core_run_init_registry_v2() noexcept;

extern "C" {
extern const InitEntry __start_inf_esc_init_list_v2[];
extern const InitEntry __stop_inf_esc_init_list_v2[];
}

/**
 * @brief Visit every v2 entry in link order. The visitor receives a
 * pointer to the constant entry plus the caller-supplied context.
 * Use for boot-diagnostic dumps, host-test introspection, capability
 * enumeration.
 */
extern "C" void inf_esc_core_for_each_init_entry(
    void (*visitor)(const InitEntry*, void* ctx) noexcept,
    void* ctx) noexcept;

/**
 * @brief Look up a v2 entry by `symbol_hash`. Returns nullptr if no
 * match. Hash collisions are not handled — `symbol_id` literals
 * across the workspace are required to hash distinctly (host-test
 * audit enforces this at build time when Phase 2 lands).
 */
extern "C" const InitEntry* inf_esc_core_find_init_entry_by_hash(
    std::uint16_t symbol_hash) noexcept;

/**
 * @brief Query: is the capability atom present in the registry AND
 * did the binding entry's init return kOk or kAccepted?
 *
 * **Outer-loop / API only — DO NOT call from the inner tick.** The
 * lookup is a linear walk over the boot-time status cache; bounded
 * (cache cap = 64 slots) but not designed for 96 kHz polling.
 *
 * Returns false for unknown atoms, for atoms whose init failed, and
 * for atom_id == 0 (sentinel "no binding"). Returns false if called
 * before `inf_esc_core_run_init_registry_v2()` has run (the cache
 * is primed by the iterator, not by this lookup).
 */
extern "C" bool inf_esc_core_capability_active(
    std::uint16_t capability_atom_id) noexcept;

/**
 * @brief Self-introspection dump. Walks every registered entry and
 * calls `emit_fn` once per entry with the entry pointer + the entry's
 * boot-time `InitStatus` (cached during `run_init_registry_v2()`).
 *
 * Intended for diagnostic dumps published over the ESC trace REST
 * API and for host-side post-boot validation. The emit callback is
 * responsible for serialising the record — the registry does not
 * own the wire format.
 *
 * **Outer-loop / API only — DO NOT call from the inner tick.**
 *
 * If the iterator has not yet run, `last_status` is reported as
 * `kNotFound` for every entry. Anchor entries (init_fn == nullptr)
 * are skipped.
 */
struct DumpRecord {
    const InitEntry* entry;
    InitStatus       last_status;     ///< result from the most recent boot iteration
    std::uint16_t    index_in_section;///< position in the linker section
};

extern "C" void inf_esc_core_dump_registry(
    void (*emit_fn)(const DumpRecord*, void* ctx) noexcept,
    void* ctx) noexcept;

/**
 * @brief Compile-time CRC16/CCITT-FALSE of a string literal. Used to
 * derive the `symbol_hash` field of an InitEntry from the symbol_id
 * passed to the macro. Polynomial 0x1021, init 0xFFFF, no reflection.
 *
 * Exposed in the public header so tests can call it to look up
 * entries without re-implementing the hash.
 */
constexpr std::uint16_t crc16_ccitt(const char* s) noexcept {
    std::uint16_t crc = 0xFFFFu;
    while (*s) {
        crc ^= static_cast<std::uint16_t>(static_cast<unsigned char>(*s)) << 8;
        for (int i = 0; i < 8; ++i) {
            crc = (crc & 0x8000u) ? static_cast<std::uint16_t>((crc << 1) ^ 0x1021u)
                                  : static_cast<std::uint16_t>(crc << 1);
        }
        ++s;
    }
    return crc;
}

}  // namespace inf_esc_core::init_registry

// =====================================================================
// v1 macro (legacy). Phase 1 keeps this functional so the rest of the
// workspace builds unchanged. New code should use v2.
// =====================================================================

#ifdef INF_ESC_REGISTRY_DISABLE
/* Test-only escape hatch (see comment block in v2 below). Affects
 * both v1 and v2 macros. */
#define INF_ESC_REGISTER_INIT(symbol_id, init_fn)                             \
    static_assert(true, "INF_ESC_REGISTER_INIT requires trailing semicolon")
#else
#define INF_ESC_REGISTER_INIT(symbol_id, init_fn)                             \
    extern "C" const ::inf_esc_core::init_registry::init_fn_t                 \
        _inf_esc_init_entry_##symbol_id                                       \
        __attribute__((used, section("inf_esc_init_list"))) = (init_fn);      \
    static_assert(true, "INF_ESC_REGISTER_INIT requires trailing semicolon")
#endif

// =====================================================================
// v2 macro. Single source of truth for new registrations.
//
// Usage in a backend TU:
//
//     static InitStatus my_backend_init() noexcept {
//         if (!hw_responds()) return InitStatus::kHardwareFault;
//         publish_latch();
//         return InitStatus::kOk;
//     }
//     INF_ESC_REGISTER_INIT_V2(
//         my_backend,                 // symbol_id (C identifier)
//         &my_backend_init,            // init_fn (InitStatus(*)() noexcept)
//         &g_my_backend_data,          // data_ptr (or nullptr if no data)
//         ::inf_esc_core::init_registry::EntryKind::kBoardInit,
//         0                            // capability_atom_id (0 = none)
//     );
//
// The macro builds an `InitEntry` at file scope and emits it into
// `inf_esc_init_list_v2`. `symbol_id` becomes the suffix of the
// entry's link symbol so multiple registrations across TUs do not
// collide; the audit tool can find each entry by name.
//
// `data_ptr` may be nullptr if the TU has no introspectable data.
// Common contents: a const config block, a runtime state struct, a
// version record, a metric pointer. The registry walker treats it
// as opaque; the TU + its callers agree what it points to.
//
// `capability_atom_id`: 0 = no capability binding; non-zero links
// the entry to a capability so runtime queries can resolve
// `is capability X active?` without a name-string lookup.
// =====================================================================

// `aligned(alignof(InitEntry))` overrides GCC's default per-variable
// alignment in a data section. Without it, the linker pads each
// entry to 16 bytes on x86-64 (16-byte cache-line alignment default)
// so the section stride no longer matches sizeof(InitEntry). The
// section-walk iterator advances by sizeof — any drift between
// stride and entry size walks into padding bytes and segfaults on
// the next entry read.
#ifdef INF_ESC_REGISTRY_DISABLE
#define INF_ESC_REGISTER_INIT_V2_PRIO(symbol_id, init_fn, data_ptr_, kind_, atom_, prio_) \
    static_assert(true,                                                                   \
        "INF_ESC_REGISTER_INIT_V2_PRIO requires trailing semicolon")
#define INF_ESC_REGISTER_INIT_V2(symbol_id, init_fn, data_ptr_, kind_, atom_)             \
    static_assert(true,                                                                   \
        "INF_ESC_REGISTER_INIT_V2 requires trailing semicolon")
#else
#define INF_ESC_REGISTER_INIT_V2_PRIO(symbol_id, init_fn, data_ptr_, kind_, atom_, prio_) \
    extern "C" const ::inf_esc_core::init_registry::InitEntry                             \
        _inf_esc_init_entry_v2_##symbol_id                                                \
        __attribute__((used,                                                              \
                       section("inf_esc_init_list_v2"),                                   \
                       aligned(alignof(                                                   \
                           ::inf_esc_core::init_registry::InitEntry)))) = {               \
            /* init_fn            */ (init_fn),                                           \
            /* data_ptr           */ const_cast<void*>(                                   \
                static_cast<const void*>(data_ptr_)),                                     \
            /* symbol_hash        */ ::inf_esc_core::init_registry::                      \
                                       crc16_ccitt(#symbol_id),                           \
            /* capability_atom_id */ static_cast<std::uint16_t>(atom_),                   \
            /* kind               */ (kind_),                                             \
            /* schema_rev         */ ::inf_esc_core::init_registry::                      \
                                       kInitEntrySchemaRevV2,                             \
            /* exec_priority      */ static_cast<std::uint8_t>(prio_),                    \
            /* reserved           */ {0}                                                  \
        };                                                                                \
    static_assert(true,                                                                   \
        "INF_ESC_REGISTER_INIT_V2_PRIO requires trailing semicolon")

// Compatibility wrapper: legacy 5-arg form gets the default priority.
// Existing registrations stay valid without modification.
#define INF_ESC_REGISTER_INIT_V2(symbol_id, init_fn, data_ptr_, kind_, atom_)             \
    INF_ESC_REGISTER_INIT_V2_PRIO(symbol_id, init_fn, data_ptr_, kind_, atom_,            \
        ::inf_esc_core::init_registry::kInitDefaultPriority)
#endif
