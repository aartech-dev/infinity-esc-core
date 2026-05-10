#pragma once
/**
 * @file api_unified_state.hpp
 * @brief UnifiedState record contract for the outer-loop / outer-ring
 *        watchdog sinks (Core).
 *
 * Core standardizes watchdog-originated safety data into fixed-size
 * records before handing them to the selected sink TU. External
 * providers may extend the stream with new record kinds (kind values
 * >= external_extension) later, but the Core-owned header and the
 * existing Core record kinds must remain stable.
 *
 * Concurrency: records flow through a single-producer / single-consumer
 * pipe between the outer-loop watchdog and its sink. Make-helpers below
 * are stateless and may be called from any producer.
 *
 * Wire layout is locked by the static_asserts at the bottom of each
 * struct definition.
 *
 * [placeholder-version: api_unified_state.hpp v3]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace inf_esc_core::loop::outer::watchdog::unified_state::api {

    using base::u8;
    using base::u16;
    using base::u32;
    namespace safety_api = inf_esc_core::loop::common::safety::api;
    namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

    static constexpr u8 kUnifiedStateAbiRev = 1;
    static constexpr u32 kUnifiedStateFlagNone = 0u;
    static constexpr u32 kUnifiedStateFlagLatchedSnapshot = static_cast<u32>(1u << 0);

    enum class RecordKind : u8 {
        safety_event = 1,
        safety_state = 2,
        motor_trace = 3,
        // Values >= external_extension are reserved for downstream
        // providers extending the stream. Core never emits these.
        external_extension = 128
    };

    enum class RecordOrigin : u8 {
        core_watchdog = 1,
        core_motor_trace = 2,
        // Origin values >= external_extension identify records produced
        // outside the Core source tree. Core never sets these.
        external_extension = 128
    };

    struct UnifiedStateHeader {
        u8 abi_rev = kUnifiedStateAbiRev;
        RecordKind kind = RecordKind::safety_event;
        RecordOrigin origin = RecordOrigin::core_watchdog;
        u8 reserved0 = 0;
        u16 payload_size = 0;
        u16 reserved1 = 0;
        u32 sequence = 0;
        u32 timestamp = 0;
        u32 flags = kUnifiedStateFlagNone;
    };

    static_assert(sizeof(UnifiedStateHeader) == 20,
        "UnifiedStateHeader ABI size must be 20 bytes; bump rev symbol on intentional change");
    static_assert(alignof(UnifiedStateHeader) == 4,
        "UnifiedStateHeader must be 4-byte aligned to match wire layout");

    static constexpr u16 kUnifiedStateCorePayloadBytes =
        sizeof(safety_api::SafetyEvent) >= sizeof(safety_api::SafetyState)
            ? static_cast<u16>(sizeof(safety_api::SafetyEvent))
            : static_cast<u16>(sizeof(safety_api::SafetyState));

    static constexpr u16 kUnifiedStatePayloadBytes = 64u;

    union UnifiedStatePayload {
        safety_api::SafetyEvent safety_event;
        safety_api::SafetyState safety_state;
        trace_api::MotorTraceSample motor_trace;
        u8 raw[kUnifiedStatePayloadBytes];
    };

    static_assert(sizeof(UnifiedStatePayload) == kUnifiedStatePayloadBytes,
        "UnifiedStatePayload union must be exactly kUnifiedStatePayloadBytes; bump rev symbol on intentional change");
    static_assert(alignof(UnifiedStatePayload) == 4,
        "UnifiedStatePayload must be 4-byte aligned to match wire layout");

    struct UnifiedStateRecord {
        UnifiedStateHeader header{};
        UnifiedStatePayload payload{};
    };

    static_assert(sizeof(UnifiedStateRecord) == 84,
        "UnifiedStateRecord ABI size must be 84 bytes (20-byte header + 64-byte payload); bump rev symbol on intentional change");
    static_assert(alignof(UnifiedStateRecord) == 4,
        "UnifiedStateRecord must be 4-byte aligned to match wire layout");

    static_assert(kUnifiedStateCorePayloadBytes <= kUnifiedStatePayloadBytes,
                  "UnifiedState payload must reserve at least the Core safety envelope.");
    static_assert(sizeof(safety_api::SafetyEvent) <= kUnifiedStatePayloadBytes,
                  "UnifiedState payload must fit SafetyEvent.");
    static_assert(sizeof(safety_api::SafetyState) <= kUnifiedStatePayloadBytes,
                  "UnifiedState payload must fit SafetyState.");
    static_assert(sizeof(trace_api::MotorTraceSample) <= kUnifiedStatePayloadBytes,
                  "UnifiedState payload must fit MotorTraceSample.");

    inline UnifiedStateRecord make_safety_event_record(
        const safety_api::SafetyEvent& event,
        u32 sequence) noexcept {

        UnifiedStateRecord record{};
        record.header.abi_rev = kUnifiedStateAbiRev;
        record.header.kind = RecordKind::safety_event;
        record.header.origin = RecordOrigin::core_watchdog;
        record.header.payload_size = static_cast<u16>(sizeof(safety_api::SafetyEvent));
        record.header.sequence = sequence;
        record.header.timestamp = event.timestamp;
        record.header.flags = kUnifiedStateFlagNone;
        record.payload.safety_event = event;
        return record;
    }

    inline UnifiedStateRecord make_safety_state_record(
        const safety_api::SafetyState& state,
        u32 sequence) noexcept {

        UnifiedStateRecord record{};
        record.header.abi_rev = kUnifiedStateAbiRev;
        record.header.kind = RecordKind::safety_state;
        record.header.origin = RecordOrigin::core_watchdog;
        record.header.payload_size = static_cast<u16>(sizeof(safety_api::SafetyState));
        record.header.sequence = sequence;
        record.header.timestamp = state.last_timestamp;
        record.header.flags = kUnifiedStateFlagLatchedSnapshot;
        record.payload.safety_state = state;
        return record;
    }

    inline UnifiedStateRecord make_motor_trace_record(
        const trace_api::MotorTraceSample& sample,
        u32 sequence) noexcept {

        UnifiedStateRecord record{};
        record.header.abi_rev = kUnifiedStateAbiRev;
        record.header.kind = RecordKind::motor_trace;
        record.header.origin = RecordOrigin::core_motor_trace;
        record.header.payload_size = static_cast<u16>(sizeof(trace_api::MotorTraceSample));
        record.header.sequence = sequence;
        record.header.timestamp = sample.apply_tick;
        record.header.flags = kUnifiedStateFlagNone;
        record.payload.motor_trace = sample;
        return record;
    }

    inline bool decode_motor_trace_record(
        const UnifiedStateRecord& record,
        trace_api::MotorTraceSample& out_sample) noexcept {
        if (record.header.kind != RecordKind::motor_trace) {
            return false;
        }
        if (record.header.payload_size != sizeof(trace_api::MotorTraceSample)) {
            return false;
        }
        out_sample = record.payload.motor_trace;
        return true;
    }

} // namespace inf_esc_core::loop::outer::watchdog::unified_state::api
