/**
 * @file test_adc_input_unit.cpp
 * @brief Unit tests for inf_esc_core::loop::common::adc::input (host_stub backend).
 *
 * Exercises the public API surface (init, make_snapshot, AdcInputSnapshot)
 * and the documented invariants: ABI size and alignment, default-zero
 * snapshot, idempotent init, NULL-safe extern "C" entry points, and
 * reserved-flag-bit policy.
 *
 * Backend assumed by these tests: host_stub (zero-fill semantics). The
 * platform backend would require a mock HAL TU which is covered separately.
 *
 * [placeholder-version: test_adc_input_unit.cpp v1]
 */

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <support/inf_test_runner.hpp>

#include <cstring>
#include <type_traits>

namespace adc = inf_esc_core::loop::common::adc::input::api;

namespace {

    void abi_layout_is_locked() {
        INF_TEST_CASE("abi_layout_is_locked");
        // sizeof/alignof are also static_asserted in the header; mirror the
        // contract here so the runtime side picks up any future field
        // reordering even if a static_assert would have already caught it.
        INF_TEST_REQUIRE_EQ(sizeof(adc::AdcInputSnapshot), 8u);
        INF_TEST_REQUIRE_EQ(alignof(adc::AdcInputSnapshot), 2u);
        static_assert(std::is_trivially_copyable_v<adc::AdcInputSnapshot>,
            "AdcInputSnapshot must remain trivially copyable for ABI/wire use");
        static_assert(std::is_standard_layout_v<adc::AdcInputSnapshot>,
            "AdcInputSnapshot must remain standard layout for extern \"C\" interop");
    }

    void default_construction_is_zeroed() {
        INF_TEST_CASE("default_construction_is_zeroed");
        adc::AdcInputSnapshot s{};
        INF_TEST_REQUIRE_EQ(s.vbus_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.itotal_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.tmos_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.flags, 0u);
    }

    void host_stub_make_snapshot_returns_zeros() {
        INF_TEST_CASE("host_stub_make_snapshot_returns_zeros");
        adc::AdcInputSnapshot s;
        // Pre-fill with non-zero, so we detect that the backend overwrites
        // the entire struct, not merely some fields.
        s.vbus_raw = 0xAAAA;
        s.itotal_raw = 0xBBBB;
        s.tmos_raw = 0xCCCC;
        s.flags = 0xDDDD;

        adc::init();
        adc::make_snapshot(s);

        INF_TEST_REQUIRE_EQ(s.vbus_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.itotal_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.tmos_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.flags, 0u);
    }

    void make_snapshot_is_idempotent() {
        INF_TEST_CASE("make_snapshot_is_idempotent");
        adc::init();
        adc::AdcInputSnapshot a{};
        adc::AdcInputSnapshot b{};
        adc::make_snapshot(a);
        adc::make_snapshot(b);
        INF_TEST_REQUIRE_EQ(std::memcmp(&a, &b, sizeof(a)), 0);
    }

    void init_is_idempotent() {
        INF_TEST_CASE("init_is_idempotent");
        // No observable state on host_stub, but multi-init must remain safe
        // because callers may re-init when reconfiguring or recovering.
        for (int i = 0; i < 16; ++i) {
            adc::init();
        }
        adc::AdcInputSnapshot s{};
        adc::make_snapshot(s);
        INF_TEST_REQUIRE_EQ(s.vbus_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.itotal_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.tmos_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.flags, 0u);
    }

    void extern_c_make_snapshot_handles_null() {
        INF_TEST_CASE("extern_c_make_snapshot_handles_null");
        // The C++ wrapper takes a reference and cannot accept null. The C ABI
        // entry point can; both backends document a NULL-guard. Verify that
        // calling it does not crash and does not write anywhere observable.
        adc::detail::inf_esc_core_adc_input_make_snapshot(nullptr);
        // If we reach this line, no SIGSEGV / UB occurred — the guard works.
        INF_TEST_REQUIRE(true);
    }

    void rev_symbol_is_link_pinned() {
        INF_TEST_CASE("rev_symbol_is_link_pinned");
        // init() invokes inf_esc_core_adc_input_api_rev_1() unconditionally.
        // If this binary is linked at all, the symbol exists; we add an explicit
        // call here so the test fails to link (rather than silently passing)
        // if a future refactor weakens the gate.
        adc::detail::inf_esc_core_adc_input_api_rev_1();
        INF_TEST_REQUIRE(true);
    }

    void reserved_flag_bits_default_to_zero() {
        INF_TEST_CASE("reserved_flag_bits_default_to_zero");
        // Header documents bits 0..15 as reserved-zero until rev bumps.
        // host_stub must obey this contract.
        adc::init();
        adc::AdcInputSnapshot s;
        s.flags = 0xFFFFu;
        adc::make_snapshot(s);
        INF_TEST_REQUIRE_EQ(s.flags & 0xFFFFu, 0u);
    }

    // -------------------------------------------------------------------------
    // Edge / break attempts — actively try to break the contract.
    // -------------------------------------------------------------------------

    void edge_make_snapshot_does_not_clobber_neighbours() {
        INF_TEST_CASE("edge_make_snapshot_does_not_clobber_neighbours");
        // Sandwich the snapshot between two sentinel u64 values on the stack.
        // If make_snapshot writes outside its 8-byte window, a sentinel will
        // change. This is a stronger guarantee than just trusting sizeof:
        // it would catch e.g. a future TU that mistakenly memsets a larger
        // region.
        struct alignas(8) Layout {
            volatile inf_esc_core::base::u64 sentinel_before;
            adc::AdcInputSnapshot snap;
            volatile inf_esc_core::base::u64 sentinel_after;
        } layout{};
        layout.sentinel_before = 0xDEADBEEFCAFEBABEull;
        layout.sentinel_after  = 0x0123456789ABCDEFull;

        adc::init();
        adc::make_snapshot(layout.snap);

        INF_TEST_REQUIRE_EQ(layout.sentinel_before, 0xDEADBEEFCAFEBABEull);
        INF_TEST_REQUIRE_EQ(layout.sentinel_after,  0x0123456789ABCDEFull);
    }

    void edge_prefilled_buffer_is_fully_overwritten() {
        INF_TEST_CASE("edge_prefilled_buffer_is_fully_overwritten");
        // Pre-fill every byte of the 8-byte buffer with 0xFF, then verify
        // every byte is zero after make_snapshot. Catches any future TU
        // that updates only some fields and leaves stale bytes (a real
        // information-leak class of bug for stack-allocated snapshots).
        adc::AdcInputSnapshot s{};
        unsigned char* raw = reinterpret_cast<unsigned char*>(&s);
        for (unsigned k = 0; k < sizeof(s); ++k) {
            raw[k] = 0xFFu;
        }

        adc::init();
        adc::make_snapshot(s);

        for (unsigned k = 0; k < sizeof(s); ++k) {
            INF_TEST_REQUIRE_EQ(raw[k], 0u);
        }
    }

    void edge_volatile_target_does_not_get_optimized_out() {
        INF_TEST_CASE("edge_volatile_target_does_not_get_optimized_out");
        // The compiler is not allowed to elide a write through a volatile
        // reference. Use a volatile pointer and verify the buffer contents
        // are observable post-call (i.e. the call really happened).
        adc::AdcInputSnapshot s{};
        s.vbus_raw = 0xAAAAu;
        volatile adc::AdcInputSnapshot* p = &s;
        adc::init();
        adc::make_snapshot(*const_cast<adc::AdcInputSnapshot*>(p));
        INF_TEST_REQUIRE_EQ(p->vbus_raw, 0u);
    }

    void edge_burst_no_state_accumulation() {
        INF_TEST_CASE("edge_burst_no_state_accumulation");
        // 100 000 iterations through host_stub must yield identical zero
        // snapshots every time. Any drift would indicate hidden TU-local
        // state (similar to the safety detector debounce-leak we found).
        adc::init();
        adc::AdcInputSnapshot s{};
        for (unsigned i = 0; i < 100000u; ++i) {
            // Pre-corrupt to verify the call overwrites it every iteration.
            s.vbus_raw = 0xBEEFu;
            s.itotal_raw = 0xCAFEu;
            s.tmos_raw = 0xF00Du;
            s.flags = 0xBABEu;
            adc::make_snapshot(s);
            // Cheap probe; full equality at end is enough but per-iter check
            // surfaces the failing iteration.
            if ((i & 0x3FFFu) == 0u) {
                INF_TEST_REQUIRE_EQ(s.vbus_raw, 0u);
                INF_TEST_REQUIRE_EQ(s.flags, 0u);
            }
        }
        INF_TEST_REQUIRE_EQ(s.vbus_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.itotal_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.tmos_raw, 0u);
        INF_TEST_REQUIRE_EQ(s.flags, 0u);
    }

    void edge_init_make_snapshot_interleaved() {
        INF_TEST_CASE("edge_init_make_snapshot_interleaved");
        // Hammer the init/make_snapshot ordering: re-init mid-stream must
        // not corrupt the output of the next make_snapshot.
        adc::AdcInputSnapshot s{};
        for (unsigned i = 0; i < 256u; ++i) {
            adc::make_snapshot(s);
            adc::init();
            adc::make_snapshot(s);
            adc::init();
            adc::init();
            adc::make_snapshot(s);
            INF_TEST_REQUIRE_EQ(s.vbus_raw, 0u);
            INF_TEST_REQUIRE_EQ(s.flags, 0u);
        }
    }

    void edge_void_ptr_cast_layout_is_stable() {
        INF_TEST_CASE("edge_void_ptr_cast_layout_is_stable");
        // Reach the snapshot via void* (mimicking a foreign-language FFI).
        // The first 2 bytes must be vbus_raw (offset 0), the last 2 must be
        // flags (offset 6). Catches any reordering that breaks ABI silently.
        adc::AdcInputSnapshot s{};
        s.vbus_raw  = 0x1111u;
        s.itotal_raw = 0x2222u;
        s.tmos_raw  = 0x3333u;
        s.flags     = 0x4444u;

        unsigned char* raw = static_cast<unsigned char*>(static_cast<void*>(&s));
        INF_TEST_REQUIRE_EQ(static_cast<unsigned>(raw[0]), 0x11u);
        INF_TEST_REQUIRE_EQ(static_cast<unsigned>(raw[1]), 0x11u);
        INF_TEST_REQUIRE_EQ(static_cast<unsigned>(raw[2]), 0x22u);
        INF_TEST_REQUIRE_EQ(static_cast<unsigned>(raw[3]), 0x22u);
        INF_TEST_REQUIRE_EQ(static_cast<unsigned>(raw[4]), 0x33u);
        INF_TEST_REQUIRE_EQ(static_cast<unsigned>(raw[5]), 0x33u);
        INF_TEST_REQUIRE_EQ(static_cast<unsigned>(raw[6]), 0x44u);
        INF_TEST_REQUIRE_EQ(static_cast<unsigned>(raw[7]), 0x44u);
    }

    void edge_no_hidden_padding_bytes() {
        INF_TEST_CASE("edge_no_hidden_padding_bytes");
        // sizeof must equal sum-of-fields. Hidden padding bytes would be
        // an information-leak vector when the struct is sent over the wire
        // or to a foreign HAL by pointer.
        constexpr inf_esc_core::base::usize sum =
            sizeof(adc::AdcInputSnapshot::vbus_raw) +
            sizeof(adc::AdcInputSnapshot::itotal_raw) +
            sizeof(adc::AdcInputSnapshot::tmos_raw) +
            sizeof(adc::AdcInputSnapshot::flags);
        INF_TEST_REQUIRE_EQ(sizeof(adc::AdcInputSnapshot), sum);
    }

    void edge_extern_c_null_hammered() {
        INF_TEST_CASE("edge_extern_c_null_hammered");
        // The NULL-guard must hold under repeated invocation (no internal
        // state that breaks after the first NULL call).
        for (unsigned i = 0; i < 1024u; ++i) {
            adc::detail::inf_esc_core_adc_input_make_snapshot(nullptr);
        }
        INF_TEST_REQUIRE(true);
    }

} // namespace

int main() {
    abi_layout_is_locked();
    default_construction_is_zeroed();
    host_stub_make_snapshot_returns_zeros();
    make_snapshot_is_idempotent();
    init_is_idempotent();
    extern_c_make_snapshot_handles_null();
    rev_symbol_is_link_pinned();
    reserved_flag_bits_default_to_zero();
    edge_make_snapshot_does_not_clobber_neighbours();
    edge_prefilled_buffer_is_fully_overwritten();
    edge_volatile_target_does_not_get_optimized_out();
    edge_burst_no_state_accumulation();
    edge_init_make_snapshot_interleaved();
    edge_void_ptr_cast_layout_is_stable();
    edge_no_hidden_padding_bytes();
    edge_extern_c_null_hammered();
    INF_TEST_MAIN_RETURN();
}
