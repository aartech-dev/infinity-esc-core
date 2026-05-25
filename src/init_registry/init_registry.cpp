/*
 * @file init_registry.cpp
 * @brief Init-registry iterator. Walks both the legacy v1 section
 *        (`inf_esc_init_list`, function pointers only) and the v2
 *        section (`inf_esc_init_list_v2`, structured entries with
 *        status return + data ptr + capability binding).
 *
 * See `<inf_esc_core/init_registry/api_init_registry.hpp>` for the
 * registration macros, the inner-loop safety contract, and the
 * architectural rationale.
 *
 * Concurrency: single-threaded boot path. Backends register at
 * static-init time so the section content is fixed before any code
 * runs. The capability/status caches in this TU are populated ONCE
 * during boot iteration and then become read-only.
 *
 * Hot vs cold: this TU is COLD — `run_init_registry_v2()` runs once
 * per boot, the introspection helpers run from outer-loop / API
 * only. The inner tick MUST NOT call into this file (see header).
 *
 * [placeholder-version: init_registry.cpp v3]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>

#include <cstddef>

namespace registry_ns = ::inf_esc_core::init_registry;

// ----------------------------------------------------------------------
// v1 (legacy) iterator: function pointers only, no status return.
// Kept until every existing registration is migrated to v2 (Phase 2-3
// of the v2.1.0 ABI migration).
// ----------------------------------------------------------------------

extern "C" void inf_esc_core_run_init_registry() noexcept {
    const registry_ns::init_fn_t* const begin =
        registry_ns::__start_inf_esc_init_list;
    const registry_ns::init_fn_t* const end =
        registry_ns::__stop_inf_esc_init_list;

    // Invoke each entry in link order. Null entries (the anchor) are
    // skipped — they exist only to keep the section non-empty on
    // degenerate builds with zero backends.
    for (const registry_ns::init_fn_t* p = begin; p < end; ++p) {
        if (*p) {
            (*p)();
        }
    }
}

// Empty-section anchor for v1.
extern "C" const registry_ns::init_fn_t
    _inf_esc_init_registry_anchor
    __attribute__((used, section("inf_esc_init_list"))) = nullptr;

// ----------------------------------------------------------------------
// v2 iterator + caches. Single ownership rule: the iterator is the
// ONLY producer of cache content. Caches are populated once on the
// boot-time run and then read-only across the runtime. Introspection
// helpers (dump, capability_active, for_each, find_by_hash) only read.
//
// This isolation is the inner-loop safety contract from the header:
// no per-tick caller mutates registry state, so any per-tick path
// can safely ignore us.
// ----------------------------------------------------------------------

namespace {

constexpr std::size_t kStatusCacheCap     = 64u;
constexpr std::size_t kCapabilityCacheCap = 64u;

struct StatusCacheSlot {
    const registry_ns::InitEntry* entry;
    registry_ns::InitStatus       status;
};

struct CapabilityCacheSlot {
    std::uint16_t atom_id;
    bool          active;
};

// Boot-time caches. Populated by `inf_esc_core_run_init_registry_v2`,
// read by `dump_registry`, `capability_active`, and other helpers.
StatusCacheSlot     g_status_cache[kStatusCacheCap]{};
std::size_t         g_status_cache_size = 0u;
bool                g_status_cache_primed = false;

CapabilityCacheSlot g_capability_cache[kCapabilityCacheCap]{};
std::size_t         g_capability_cache_size = 0u;

void record_status(const registry_ns::InitEntry* entry,
                   registry_ns::InitStatus status) noexcept {
    if (g_status_cache_size < kStatusCacheCap) {
        g_status_cache[g_status_cache_size] =
            StatusCacheSlot{entry, status};
        ++g_status_cache_size;
    }
    if (entry->capability_atom_id != 0u &&
        g_capability_cache_size < kCapabilityCacheCap) {
        const bool active =
            (status == registry_ns::InitStatus::kOk) ||
            (status == registry_ns::InitStatus::kAccepted);
        g_capability_cache[g_capability_cache_size] =
            CapabilityCacheSlot{entry->capability_atom_id, active};
        ++g_capability_cache_size;
    }
}

registry_ns::InitStatus status_for(const registry_ns::InitEntry* entry) noexcept {
    for (std::size_t i = 0u; i < g_status_cache_size; ++i) {
        if (g_status_cache[i].entry == entry) {
            return g_status_cache[i].status;
        }
    }
    return registry_ns::InitStatus::kNotFound;
}

}  // namespace

extern "C" registry_ns::RegistryRunResult
inf_esc_core_run_init_registry_v2() noexcept {
    using registry_ns::InitEntry;
    using registry_ns::InitStatus;

    registry_ns::RegistryRunResult result{};
    result.first_failure = InitStatus::kOk;

    // Reset caches so a re-run (fault recovery, host-test reuse) sees
    // a clean slate. Single-threaded boot path — no synchronisation.
    g_status_cache_size      = 0u;
    g_capability_cache_size  = 0u;
    g_status_cache_primed    = false;

    const InitEntry* const begin = registry_ns::__start_inf_esc_init_list_v2;
    const InitEntry* const end   = registry_ns::__stop_inf_esc_init_list_v2;

    // v2.1.0 Phase 3.B-tail: collect non-anchor entries into a small
    // RAM array, sort by (exec_priority ASC, symbol_hash ASC), then
    // dispatch. Without sorting, init order = section order = link
    // order, which is brittle (e.g. runtime_config_publish_init
    // depends on watchdog_init being done first). The sort uses
    // insertion sort because n is small (~20 today, max
    // kInitDispatchTableMax = 32) and the algorithm is stable, so
    // a priority-tie order is deterministic from build to build.
    const InitEntry* dispatch[registry_ns::kInitDispatchTableMax];
    std::uint8_t dispatch_count = 0u;
    std::uint8_t overflow_count = 0u;

    for (const InitEntry* p = begin; p < end; ++p) {
        if (p->init_fn == nullptr) {
            continue;  // anchor or tick-only entry
        }
        if (dispatch_count >= registry_ns::kInitDispatchTableMax) {
            ++overflow_count;
            continue;
        }
        // Insertion sort by (exec_priority ASC, symbol_hash ASC).
        std::uint8_t pos = dispatch_count;
        while (pos > 0u) {
            const InitEntry* prev = dispatch[pos - 1u];
            const bool prev_outranks =
                (prev->exec_priority < p->exec_priority) ||
                (prev->exec_priority == p->exec_priority &&
                 prev->symbol_hash <= p->symbol_hash);
            if (prev_outranks) {
                break;
            }
            dispatch[pos] = prev;
            --pos;
        }
        dispatch[pos] = p;
        ++dispatch_count;
    }

    std::uint16_t index = 0u;
    for (std::uint8_t i = 0u; i < dispatch_count; ++i, ++index) {
        const InitEntry* p = dispatch[i];
        ++result.total_entries;

        const InitStatus status = p->init_fn();
        record_status(p, status);

        switch (status) {
            case InitStatus::kOk:
                ++result.ok_count;
                break;
            case InitStatus::kAccepted:
                ++result.accepted_count;
                break;
            default:
                ++result.failed_count;
                if (result.failed_count == 1u) {
                    result.first_failure = status;
                    result.first_failure_index = index;
                }
                break;
        }
    }

    // Overflow path: if a build registered more than
    // kInitDispatchTableMax entries, the excess ran nothing. Latch a
    // boot-fault so the orchestrator refuses to drive the motor —
    // silently skipping init is exactly the failure mode the registry
    // exists to prevent. Bump kInitDispatchTableMax when this trips.
    if (overflow_count > 0u) {
        result.failed_count += overflow_count;
        if (result.first_failure == InitStatus::kOk) {
            result.first_failure = InitStatus::kBoardMisconfigured;
            result.first_failure_index = index;
        }
    }

    g_status_cache_primed = true;
    return result;
}

extern "C" void inf_esc_core_for_each_init_entry(
    void (*visitor)(const registry_ns::InitEntry*, void*) noexcept,
    void* ctx) noexcept {
    if (visitor == nullptr) {
        return;
    }
    const registry_ns::InitEntry* const begin =
        registry_ns::__start_inf_esc_init_list_v2;
    const registry_ns::InitEntry* const end =
        registry_ns::__stop_inf_esc_init_list_v2;
    for (const registry_ns::InitEntry* p = begin; p < end; ++p) {
        if (p->init_fn == nullptr) {
            continue;  // anchor
        }
        visitor(p, ctx);
    }
}

extern "C" const registry_ns::InitEntry*
inf_esc_core_find_init_entry_by_hash(std::uint16_t symbol_hash) noexcept {
    const registry_ns::InitEntry* const begin =
        registry_ns::__start_inf_esc_init_list_v2;
    const registry_ns::InitEntry* const end =
        registry_ns::__stop_inf_esc_init_list_v2;
    for (const registry_ns::InitEntry* p = begin; p < end; ++p) {
        if (p->init_fn != nullptr && p->symbol_hash == symbol_hash) {
            return p;
        }
    }
    return nullptr;
}

extern "C" bool inf_esc_core_capability_active(
    std::uint16_t capability_atom_id) noexcept {
    if (capability_atom_id == 0u) {
        return false;
    }
    // Pure cache lookup. The cache is populated by the boot iterator;
    // querying before the iterator has run returns "not active" (the
    // safe default). DO NOT lazy-prime here — re-running init_fn for
    // its side effects would violate the boot-once contract.
    if (!g_status_cache_primed) {
        return false;
    }
    for (std::size_t i = 0u; i < g_capability_cache_size; ++i) {
        if (g_capability_cache[i].atom_id == capability_atom_id) {
            return g_capability_cache[i].active;
        }
    }
    return false;
}

extern "C" void inf_esc_core_dump_registry(
    void (*emit_fn)(const registry_ns::DumpRecord*, void*) noexcept,
    void* ctx) noexcept {
    if (emit_fn == nullptr) {
        return;
    }
    const registry_ns::InitEntry* const begin =
        registry_ns::__start_inf_esc_init_list_v2;
    const registry_ns::InitEntry* const end =
        registry_ns::__stop_inf_esc_init_list_v2;

    std::uint16_t index = 0u;
    for (const registry_ns::InitEntry* p = begin; p < end; ++p, ++index) {
        if (p->init_fn == nullptr) {
            continue;  // anchor
        }
        registry_ns::DumpRecord rec{
            /* entry            */ p,
            /* last_status      */ status_for(p),
            /* index_in_section */ index,
        };
        emit_fn(&rec, ctx);
    }
}

// Weak default for the Engine feature-registry boot iterator. Builds
// without Engine (Core host tests, hypothetical Public Remora Core-
// only firmware) keep this default and the orchestrator's call is
// a no-op. Engine builds ship a STRONG override in
// esc.engine/src/feature_registry/feature_registry.cpp; ld extracts
// that .o because the Engine board cmake hook adds
// `-Wl,-u,inf_esc_engine_run_features_init` to the firmware link
// line, forcing the symbol to be searched in archives even when a
// weak default already satisfies the reference. Without the `-u`
// flag ld would pick the weak default and skip the archive pull.
extern "C" __attribute__((weak)) registry_ns::RegistryRunResult
inf_esc_engine_run_features_init() noexcept {
    registry_ns::RegistryRunResult empty{};
    empty.first_failure = registry_ns::InitStatus::kOk;
    return empty;
}

// Empty-section anchor for v2. Same alignment override as the
// INF_ESC_REGISTER_INIT_V2 macro — without it the linker pads this
// entry to 16 bytes on x86-64 and the section stride drifts off
// sizeof(InitEntry).
extern "C" const registry_ns::InitEntry
    _inf_esc_init_registry_v2_anchor
    __attribute__((used,
                   section("inf_esc_init_list_v2"),
                   aligned(alignof(registry_ns::InitEntry)))) = {
        /* init_fn            */ nullptr,
        /* data_ptr           */ nullptr,
        /* symbol_hash        */ 0u,
        /* capability_atom_id */ 0u,
        /* kind               */ registry_ns::EntryKind::kOther,
        /* schema_rev         */ registry_ns::kInitEntrySchemaRevV2,
        /* exec_priority      */ 0u,
        /* reserved           */ {0}
    };
