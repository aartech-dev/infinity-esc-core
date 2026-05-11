/**
 * @file test_motor_trace_unit.cpp
 * @brief Unit + edge tests for the motor determinism trace wrapper (Core).
 *
 * Self-contained binary: links motor_trace.cpp (the loop-facing wrapper)
 * directly together with the recordable test sink, so neither the local,
 * null nor unified_state production sinks contaminate the build. The
 * test exercises the wrapper's contract:
 *   - rev_1 link-pin propagates from the loop layer to the sink layer
 *   - init() forwards exactly once per call
 *   - on_sample() forwards a non-null sample once per call
 *   - on_sample(nullptr) is a no-op (no sink call)
 *   - sample fields round-trip without truncation
 *   - MotorTraceSample ABI layout is locked
 *
 * [placeholder-version: test_motor_trace_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_motor_trace_sink.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

extern "C" {
    // Forward-declarations of the loop-facing symbols that motor_trace.cpp
    // provides. Keeping this local to the test avoids any namespace alias
    // games for the unit-level assertions.
    void inf_esc_core_motor_trace_init() noexcept;
    void inf_esc_core_motor_trace_on_sample(const trace_api::MotorTraceSample* sample) noexcept;
}

namespace {

void abi_layout_is_locked() {
    INF_TEST_CASE("abi_layout_is_locked");
    // MotorTraceSample: 4*u32 (16) + 7*u16 (14) + 4*u8 (4) = 34 bytes,
    // padded to 36 bytes by the trailing u8 group sitting on a 4-byte
    // alignment boundary. Lock both size and alignment so any accidental
    // field reorder is caught at compile/test time.
    INF_TEST_REQUIRE_EQ(sizeof(trace_api::MotorTraceSample), 36u);
    INF_TEST_REQUIRE_EQ(alignof(trace_api::MotorTraceSample), 4u);
}

void rev_1_symbol_is_link_pinned() {
    INF_TEST_CASE("rev_1_symbol_is_link_pinned");
    // Direct call ensures the symbol must exist at link time. Any future
    // ABI bump would replace this with a rev_2 invocation in motor_trace.cpp
    // and the corresponding mock; the test would fail at link rather than
    // at runtime.
    trace_api::detail::inf_esc_core_motor_trace_sink_api_rev_1();
    INF_TEST_REQUIRE(true);
}

void init_forwards_once_per_call() {
    INF_TEST_CASE("init_forwards_once_per_call");
    inf_test::mock_motor_trace_sink::reset();
    inf_esc_core_motor_trace_init();
    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::init_count(), 1u);
    // motor_trace.cpp::init() also pins the rev_1 symbol via direct call.
    INF_TEST_REQUIRE(inf_test::mock_motor_trace_sink::rev_call_count() >= 1u);

    // Calling init twice forwards twice (no idempotency layer in the wrapper).
    inf_esc_core_motor_trace_init();
    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::init_count(), 2u);
}

void on_sample_forwards_non_null() {
    INF_TEST_CASE("on_sample_forwards_non_null");
    inf_test::mock_motor_trace_sink::reset();

    trace_api::MotorTraceSample s{};
    s.tick_seq = 0xDEADBEEFu;
    s.input_sample_tick = 100u;
    s.adc_sample_tick = 101u;
    s.apply_tick = 102u;
    s.input_latency_ticks = 2u;
    s.adc_latency_ticks = 1u;
    s.input_command_q15 = 12345u;
    s.input_flags = 0x00ABu;
    s.adc_vbus_raw = 2000u;
    s.adc_itotal_raw = 333u;
    s.duty_q15 = 16384u;
    s.requested_action = 1u;
    s.applied_action = 1u;
    s.startup_active = 0u;
    s.trace_flags = trace_api::kMotorTraceFlagAdcSnapshotPresent
                  | trace_api::kMotorTraceFlagActuationApplied;

    inf_esc_core_motor_trace_on_sample(&s);

    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::sample_count(), 1u);
    const auto& last = inf_test::mock_motor_trace_sink::last_sample();
    INF_TEST_REQUIRE_EQ(last.tick_seq, 0xDEADBEEFu);
    INF_TEST_REQUIRE_EQ(last.input_sample_tick, 100u);
    INF_TEST_REQUIRE_EQ(last.adc_sample_tick, 101u);
    INF_TEST_REQUIRE_EQ(last.apply_tick, 102u);
    INF_TEST_REQUIRE_EQ(last.input_latency_ticks, 2u);
    INF_TEST_REQUIRE_EQ(last.adc_latency_ticks, 1u);
    INF_TEST_REQUIRE_EQ(last.input_command_q15, 12345u);
    INF_TEST_REQUIRE_EQ(last.input_flags, 0x00ABu);
    INF_TEST_REQUIRE_EQ(last.adc_vbus_raw, 2000u);
    INF_TEST_REQUIRE_EQ(last.adc_itotal_raw, 333u);
    INF_TEST_REQUIRE_EQ(last.duty_q15, 16384u);
    INF_TEST_REQUIRE_EQ(last.requested_action, 1u);
    INF_TEST_REQUIRE_EQ(last.applied_action, 1u);
    INF_TEST_REQUIRE_EQ(last.startup_active, 0u);
    INF_TEST_REQUIRE_EQ(last.trace_flags,
        static_cast<inf_esc_core::base::u8>(
            trace_api::kMotorTraceFlagAdcSnapshotPresent
          | trace_api::kMotorTraceFlagActuationApplied));
}

void on_sample_null_is_safe() {
    INF_TEST_CASE("on_sample_null_is_safe");
    inf_test::mock_motor_trace_sink::reset();
    inf_esc_core_motor_trace_on_sample(nullptr);
    // motor_trace.cpp short-circuits on nullptr; sink is not called at all.
    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::sample_count(), 0u);
    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::null_sample_count(), 0u);
}

void edge_repeat_on_sample_no_state_carryover() {
    INF_TEST_CASE("edge_repeat_on_sample_no_state_carryover");
    inf_test::mock_motor_trace_sink::reset();

    for (inf_esc_core::base::u32 i = 0u; i < 64u; ++i) {
        trace_api::MotorTraceSample s{};
        s.tick_seq = i;
        s.input_command_q15 = static_cast<inf_esc_core::base::u16>(i & 0x7FFFu);
        inf_esc_core_motor_trace_on_sample(&s);
        // last_sample must reflect the value from this iteration only.
        INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::last_sample().tick_seq, i);
        INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::last_sample().input_command_q15,
                            static_cast<inf_esc_core::base::u16>(i & 0x7FFFu));
    }
    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::sample_count(), 64u);
}

void edge_init_then_sample_then_init_again() {
    INF_TEST_CASE("edge_init_then_sample_then_init_again");
    inf_test::mock_motor_trace_sink::reset();
    inf_esc_core_motor_trace_init();
    trace_api::MotorTraceSample s{};
    s.tick_seq = 7u;
    inf_esc_core_motor_trace_on_sample(&s);
    inf_esc_core_motor_trace_init(); // re-init must not lose the prior sample count
    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::sample_count(), 1u);
    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::init_count(), 2u);
}

} // namespace

int main() {
    abi_layout_is_locked();
    rev_1_symbol_is_link_pinned();
    init_forwards_once_per_call();
    on_sample_forwards_non_null();
    on_sample_null_is_safe();
    edge_repeat_on_sample_no_state_carryover();
    edge_init_then_sample_then_init_again();
    INF_TEST_MAIN_RETURN();
}
