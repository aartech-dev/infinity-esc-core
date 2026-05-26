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

#include <cstddef>

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/board/board_api.hpp>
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
        board_identity = 4,  ///< boot-time identity digest (Task #35)
        // Values >= external_extension are reserved for downstream
        // providers extending the stream. Core never emits these.
        external_extension = 128
    };

    /**
     * @brief Fixed-size, serialisable board identity digest carried as
     * the payload for `RecordKind::board_identity`. Published once at
     * boot by `board_identity_publisher` so the diagnostic capture ring
     * always carries enough information to identify the firmware host.
     *
     * Strings are inline char arrays (NOT pointers): the record is
     * memcpy'd into the ring and read by host tooling that has no way
     * to follow a device-side pointer. The board backend's BoardStaticInfo
     * carries const char* descriptors; the factory `make_board_identity_record`
     * truncates+null-pads them into the inline buffers. 15+1 char names
     * fit "REMORA Performance v12" trimmed and "AT32F421" comfortably.
     *
     * Layout pinned at 64 bytes to exactly fill UnifiedStatePayload.
     */
    struct BoardIdentityDigest {
        u32  board_id;
        u32  board_variant_id;
        u32  mcu_id;
        u32  board_version_major;
        u32  board_version_minor;
        u32  board_version_patch;
        u32  flags;
        u32  deadtime_ns;
        char board_name[16];
        char mcu_family[16];
    };

    static_assert(sizeof(BoardIdentityDigest) == 64,
        "BoardIdentityDigest ABI size must be exactly 64 bytes "
        "(fills UnifiedStatePayload); bump rev symbol on intentional change");
    static_assert(alignof(BoardIdentityDigest) == 4,
        "BoardIdentityDigest must be 4-byte aligned to match wire layout");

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
        BoardIdentityDigest board_identity;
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
    static_assert(sizeof(BoardIdentityDigest) <= kUnifiedStatePayloadBytes,
                  "UnifiedState payload must fit BoardIdentityDigest.");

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

    namespace board_api = inf_esc_core::board::api;

    /**
     * @brief Copy a const-char source into a fixed-length inline char
     * buffer with truncation + null padding. Used by
     * `make_board_identity_record` to lift `const char*` descriptors
     * from BoardStaticInfo into the serialisable digest. Host tooling
     * sees a null-terminated string in the last byte of every buffer.
     */
    inline void copy_identity_string(
        char* dst,
        std::size_t dst_len,
        const char* src) noexcept {
        if (dst_len == 0u) {
            return;
        }
        std::size_t i = 0u;
        if (src != nullptr) {
            for (; i < dst_len - 1u && src[i] != '\0'; ++i) {
                dst[i] = src[i];
            }
        }
        for (; i < dst_len; ++i) {
            dst[i] = '\0';
        }
    }

    inline UnifiedStateRecord make_board_identity_record(
        const board_api::BoardStaticInfo& info,
        u32 sequence) noexcept {

        BoardIdentityDigest digest{};
        digest.board_id            = info.board_id;
        digest.board_variant_id    = info.board_variant_id;
        digest.mcu_id              = info.mcu_id;
        digest.board_version_major = info.board_version_major;
        digest.board_version_minor = info.board_version_minor;
        digest.board_version_patch = info.board_version_patch;
        digest.flags               = info.flags;
        digest.deadtime_ns         = info.deadtime_ns;
        copy_identity_string(
            digest.board_name, sizeof(digest.board_name), info.board_name);
        copy_identity_string(
            digest.mcu_family, sizeof(digest.mcu_family), info.mcu_family);

        UnifiedStateRecord record{};
        record.header.abi_rev = kUnifiedStateAbiRev;
        record.header.kind = RecordKind::board_identity;
        record.header.origin = RecordOrigin::core_watchdog;
        record.header.payload_size = static_cast<u16>(sizeof(BoardIdentityDigest));
        record.header.sequence = sequence;
        record.header.timestamp = 0u;
        record.header.flags = kUnifiedStateFlagLatchedSnapshot;
        record.payload.board_identity = digest;
        return record;
    }

    inline bool decode_board_identity_record(
        const UnifiedStateRecord& record,
        BoardIdentityDigest& out_digest) noexcept {
        if (record.header.kind != RecordKind::board_identity) {
            return false;
        }
        if (record.header.payload_size != sizeof(BoardIdentityDigest)) {
            return false;
        }
        out_digest = record.payload.board_identity;
        return true;
    }

} // namespace inf_esc_core::loop::outer::watchdog::unified_state::api
