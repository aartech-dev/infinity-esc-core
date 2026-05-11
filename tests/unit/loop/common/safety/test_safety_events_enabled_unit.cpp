/**
 * @file test_safety_events_enabled_unit.cpp
 * @brief Unit tests for the enabled safety backend (Core).
 *
 * Backend: safety_events_enabled (SPSC ring + SeqLock latch).
 * Covers: ABI invariants, init baseline, publish/pop happy-path, ring full
 * drop-newest semantics, latch state transitions (info/warning/critical/
 * fatal), inner_action mapping, NULL-guards on every extern "C" entry, and
 * the rev_1 link-pin.
 *
 * Concurrency: enforced single-producer/single-consumer; tests do not spawn
 * threads — they exercise sequential producer/consumer interleaving.
 *
 * [placeholder-version: test_safety_events_enabled_unit.cpp v1]
 */

#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/api_safety_events.hpp>
#include <support/inf_test_runner.hpp>

#include <type_traits>

namespace s = inf_esc_core::loop::common::safety::api;

#if defined(INF_ESC_TEST_SAFETY_BACKEND_ENABLED)

namespace {

    void abi_layout_is_locked() {
        INF_TEST_CASE("abi_layout_is_locked");
        INF_TEST_REQUIRE_EQ(sizeof(s::SafetyEvent), 12u);
        INF_TEST_REQUIRE_EQ(alignof(s::SafetyEvent), 4u);
        INF_TEST_REQUIRE_EQ(sizeof(s::SafetyState), 12u);
        INF_TEST_REQUIRE_EQ(alignof(s::SafetyState), 4u);
        static_assert(std::is_trivially_copyable_v<s::SafetyEvent>,
            "SafetyEvent must remain trivially copyable for ring-buffer use");
        static_assert(std::is_standard_layout_v<s::SafetyEvent>,
            "SafetyEvent must remain standard layout for extern \"C\" interop");
        static_assert(std::is_trivially_copyable_v<s::SafetyState>,
            "SafetyState must remain trivially copyable");
    }

    void backend_is_enabled() {
        INF_TEST_CASE("backend_is_enabled");
        INF_TEST_REQUIRE_EQ(s::events_enabled(), 1u);
    }

    void init_produces_clean_baseline() {
        INF_TEST_CASE("init_produces_clean_baseline");
        s::init();

        s::SafetyEvent dummy{};
        INF_TEST_REQUIRE_EQ(s::pop_event(dummy), 0u);

        s::SafetyState st{};
        s::get_state(st);
        INF_TEST_REQUIRE_EQ(st.active_faults, 0u);
        INF_TEST_REQUIRE_EQ(static_cast<unsigned>(st.mode),
                            static_cast<unsigned>(s::SafetyMode::ok));
        INF_TEST_REQUIRE_EQ(st.last_severity,
                            static_cast<unsigned>(s::Severity::info));
        INF_TEST_REQUIRE_EQ(st.last_code, 0u);
        INF_TEST_REQUIRE_EQ(st.last_timestamp, 0u);

        INF_TEST_REQUIRE(s::inner_action() == s::SafetyAction::allow);
    }

    void publish_and_pop_round_trip() {
        INF_TEST_CASE("publish_and_pop_round_trip");
        s::init();

        s::SafetyEvent e{};
        e.code = 0x1234;
        e.severity = s::Severity::warning;
        e.source = s::EventSource::motor;
        e.timestamp = 0xCAFEBABEu;
        e.context = 0xDEADBEEFu;
        s::publish(e);

        s::SafetyEvent out{};
        INF_TEST_REQUIRE_EQ(s::pop_event(out), 1u);
        INF_TEST_REQUIRE_EQ(out.code, 0x1234u);
        INF_TEST_REQUIRE(out.severity == s::Severity::warning);
        INF_TEST_REQUIRE(out.source == s::EventSource::motor);
        INF_TEST_REQUIRE_EQ(out.timestamp, 0xCAFEBABEu);
        INF_TEST_REQUIRE_EQ(out.context, 0xDEADBEEFu);

        // Latch must reflect the warning.
        s::SafetyState st{};
        s::get_state(st);
        INF_TEST_REQUIRE_EQ(st.last_code, 0x1234u);
        INF_TEST_REQUIRE_EQ(st.last_severity,
                            static_cast<unsigned>(s::Severity::warning));
        INF_TEST_REQUIRE_EQ(st.last_timestamp, 0xCAFEBABEu);
        // Warning alone must not escalate the mode out of ok.
        INF_TEST_REQUIRE(st.mode == s::SafetyMode::ok);
    }

    void critical_promotes_to_derate_then_fatal_to_cutoff_sticky() {
        INF_TEST_CASE("critical_promotes_to_derate_then_fatal_to_cutoff_sticky");
        s::init();

        s::publish_event(0x10, s::Severity::critical, s::EventSource::adc, 1u, 0u);
        s::SafetyState st{};
        s::get_state(st);
        INF_TEST_REQUIRE(st.mode == s::SafetyMode::derate);
        INF_TEST_REQUIRE(s::inner_action() == s::SafetyAction::derate);

        s::publish_event(0x11, s::Severity::fatal, s::EventSource::adc, 2u, 0u);
        s::get_state(st);
        INF_TEST_REQUIRE(st.mode == s::SafetyMode::cutoff);
        INF_TEST_REQUIRE(s::inner_action() == s::SafetyAction::cutoff);

        // Latch is sticky: a subsequent warning must NOT downgrade cutoff.
        s::publish_event(0x12, s::Severity::warning, s::EventSource::system, 3u, 0u);
        s::get_state(st);
        INF_TEST_REQUIRE(st.mode == s::SafetyMode::cutoff);
        INF_TEST_REQUIRE(s::inner_action() == s::SafetyAction::cutoff);

        // Even another critical must NOT downgrade cutoff back to derate.
        s::publish_event(0x13, s::Severity::critical, s::EventSource::motor, 4u, 0u);
        s::get_state(st);
        INF_TEST_REQUIRE(st.mode == s::SafetyMode::cutoff);
    }

    void info_does_not_change_mode() {
        INF_TEST_CASE("info_does_not_change_mode");
        s::init();
        s::publish_event(0x20, s::Severity::info, s::EventSource::system, 100u, 0u);
        s::SafetyState st{};
        s::get_state(st);
        INF_TEST_REQUIRE(st.mode == s::SafetyMode::ok);
        // last_* fields update even for info, since info is still an event.
        INF_TEST_REQUIRE_EQ(st.last_code, 0x20u);
        INF_TEST_REQUIRE_EQ(st.last_timestamp, 100u);
    }

    void ring_drop_newest_when_full() {
        INF_TEST_CASE("ring_drop_newest_when_full");
        s::init();
        // Capacity is INF_ESC_SAFETY_EVENT_QUEUE_CAPACITY (default 64).
        // Usable slots = capacity - 1 (one slot is sentinel for full/empty).
        constexpr unsigned kCapHint = 64u; // matches header default
        unsigned accepted = 0;
        for (unsigned i = 0; i < kCapHint + 16u; ++i) {
            s::publish_event(static_cast<s::u16>(i),
                             s::Severity::info,
                             s::EventSource::system,
                             i,
                             0u);
            ++accepted; // attempted publishes; actual stored count bounded by ring
        }

        unsigned popped = 0;
        s::SafetyEvent out{};
        while (s::pop_event(out) == 1u) {
            // Strictly increasing codes — drop-newest preserves oldest.
            INF_TEST_REQUIRE(out.code == static_cast<s::u16>(popped));
            ++popped;
        }
        // We must have popped strictly fewer than we attempted (ring is bounded).
        INF_TEST_REQUIRE(popped > 0u);
        INF_TEST_REQUIRE(popped < accepted);
        // And the popped count must be at most kCapHint - 1.
        INF_TEST_REQUIRE(popped <= kCapHint - 1u);
    }

    void null_guards_do_not_crash() {
        INF_TEST_CASE("null_guards_do_not_crash");
        s::init();
        // Each extern "C" entry that takes a pointer must NULL-guard.
        s::detail::inf_esc_core_safety_publish(nullptr);
        INF_TEST_REQUIRE_EQ(s::detail::inf_esc_core_safety_pop_event(nullptr), 0u);
        s::detail::inf_esc_core_safety_get_state(nullptr);
        // Reaching here means none of the above SIGSEGV'd.
        INF_TEST_REQUIRE(true);
    }

    void rev_symbol_is_link_pinned() {
        INF_TEST_CASE("rev_symbol_is_link_pinned");
        s::detail::inf_esc_core_safety_api_rev_1();
        INF_TEST_REQUIRE(true);
    }

    // -------------------------------------------------------------------------
    // Edge / break attempts.
    // -------------------------------------------------------------------------
    void edge_repeated_init_idempotent() {
        INF_TEST_CASE("edge_repeated_init_idempotent");
        for (int i = 0; i < 10; ++i) {
            s::init();
        }
        s::SafetyState st{};
        s::get_state(st);
        INF_TEST_REQUIRE(st.mode == s::SafetyMode::ok);
        INF_TEST_REQUIRE_EQ(st.last_code, 0u);
        s::SafetyEvent dummy{};
        INF_TEST_REQUIRE_EQ(s::pop_event(dummy), 0u);
    }

    void edge_pop_from_empty_repeatedly() {
        INF_TEST_CASE("edge_pop_from_empty_repeatedly");
        s::init();
        s::SafetyEvent out{};
        for (int i = 0; i < 100; ++i) {
            INF_TEST_REQUIRE_EQ(s::pop_event(out), 0u);
        }
    }

    void edge_publish_with_extreme_values() {
        INF_TEST_CASE("edge_publish_with_extreme_values");
        s::init();
        // u16 max code, u32 max timestamp/context: backend must round-trip them.
        s::publish_event(0xFFFFu, s::Severity::critical, s::EventSource::sensors,
                         0xFFFFFFFFu, 0xFFFFFFFFu);
        s::SafetyEvent out{};
        INF_TEST_REQUIRE_EQ(s::pop_event(out), 1u);
        INF_TEST_REQUIRE_EQ(out.code, 0xFFFFu);
        INF_TEST_REQUIRE_EQ(out.timestamp, 0xFFFFFFFFu);
        INF_TEST_REQUIRE_EQ(out.context, 0xFFFFFFFFu);
    }

    void edge_out_of_range_severity_does_not_crash() {
        INF_TEST_CASE("edge_out_of_range_severity_does_not_crash");
        s::init();
        // Publisher contract says enum-typed severities only, but the backend
        // must not crash if a u8 is force-cast to Severity beyond the
        // documented range (defensive against C-side ABI misuse).
        s::SafetyEvent e{};
        e.code = 0x77;
        e.severity = static_cast<s::Severity>(static_cast<inf_esc_core::base::u8>(99u));
        e.source = s::EventSource::system;
        e.timestamp = 1u;
        e.context = 0u;
        s::publish(e);

        s::SafetyState st{};
        s::get_state(st);
        // last_severity simply mirrors the input byte; this is documented.
        INF_TEST_REQUIRE_EQ(st.last_severity, 99u);
        // Mode should remain ok because update_latch escalates only on
        // critical/fatal exact comparisons, and 99 is neither.
        INF_TEST_REQUIRE(st.mode == s::SafetyMode::ok);
    }

    void edge_drain_after_full_ring() {
        INF_TEST_CASE("edge_drain_after_full_ring");
        s::init();
        // Fill to overflow then drain everything; subsequent pop must return 0.
        for (unsigned i = 0; i < 200u; ++i) {
            s::publish_event(static_cast<s::u16>(i),
                             s::Severity::info,
                             s::EventSource::system,
                             i, 0u);
        }
        s::SafetyEvent out{};
        while (s::pop_event(out) == 1u) {
            // drain
        }
        INF_TEST_REQUIRE_EQ(s::pop_event(out), 0u);
    }

} // namespace

int main() {
    abi_layout_is_locked();
    backend_is_enabled();
    init_produces_clean_baseline();
    publish_and_pop_round_trip();
    critical_promotes_to_derate_then_fatal_to_cutoff_sticky();
    info_does_not_change_mode();
    ring_drop_newest_when_full();
    null_guards_do_not_crash();
    rev_symbol_is_link_pinned();
    edge_repeated_init_idempotent();
    edge_pop_from_empty_repeatedly();
    edge_publish_with_extreme_values();
    edge_out_of_range_severity_does_not_crash();
    edge_drain_after_full_ring();
    INF_TEST_MAIN_RETURN();
}

#else

int main() {
    // Backend is not "enabled" in this build; the suite self-passes so the
    // same source tree works under INF_ESC_CORE_SAFETY_BACKEND=noop too.
    return 0;
}

#endif
