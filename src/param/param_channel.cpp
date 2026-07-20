/**
 * @file param_channel.cpp
 * @brief Transport-agnostic parameter channel: decode request, enforce,
 *        encode response.
 *
 * Wire encoding is little-endian throughout. Every response begins with
 * the channel revision so a host can detect an encoding it does not
 * understand without guessing from lengths.
 *
 * This TU is the enforcement point. A write coming in here is untrusted:
 * identity, writability, current mutability and bounds are all checked
 * against the published descriptor before the provider is called. A
 * failing entry is reported with a reason and left unwritten; it is
 * never clamped into range behind the host's back.
 *
 * [placeholder-version: src/param/param_channel.cpp v1]
 */

#include <inf_esc_core/param/api_param_channel.hpp>

#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/param/api_param_store.hpp>

#include <cstring>

// Weak fallback so a build that links no safety module still resolves.
// The strong definition in safety_detectors.cpp wins wherever safety is
// present; a build without it has no motor to stop in the first place.
namespace inf_esc_core::loop::common::safety::api::detail {
extern "C" __attribute__((weak)) void
inf_esc_core_safety_set_host_link_active(inf_esc_core::base::u8 active) noexcept {
    (void)active;
}
} // namespace inf_esc_core::loop::common::safety::api::detail

namespace {

namespace param_api = inf_esc_core::param::api;

using inf_esc_core::base::u16;
using inf_esc_core::base::u32;
using inf_esc_core::base::u8;

constexpr u16 kDescriptorRowBytes = static_cast<u16>(sizeof(param_api::ParamDescriptor));

// --- little-endian helpers -------------------------------------------

inline u16 load_u16(const u8* p) noexcept {
    return static_cast<u16>(static_cast<u16>(p[0]) | (static_cast<u16>(p[1]) << 8));
}

inline u32 load_u32(const u8* p) noexcept {
    return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8) |
           (static_cast<u32>(p[2]) << 16) | (static_cast<u32>(p[3]) << 24);
}

inline void store_u16(u8* p, u16 v) noexcept {
    p[0] = static_cast<u8>(v & 0xFFu);
    p[1] = static_cast<u8>((v >> 8) & 0xFFu);
}

inline void store_u32(u8* p, u32 v) noexcept {
    p[0] = static_cast<u8>(v & 0xFFu);
    p[1] = static_cast<u8>((v >> 8) & 0xFFu);
    p[2] = static_cast<u8>((v >> 16) & 0xFFu);
    p[3] = static_cast<u8>((v >> 24) & 0xFFu);
}

/** Linear lookup. The table is small and this is a cold path. */
const param_api::ParamDescriptor* find_descriptor(u16 id) noexcept {
    const param_api::ParamDescriptor* table = inf_esc_core_param_provider_table();
    const u16 count = inf_esc_core_param_provider_count();
    if (table == nullptr) {
        return nullptr;
    }
    for (u16 i = 0u; i < count; ++i) {
        if (table[i].id == id) {
            return &table[i];
        }
    }
    return nullptr;
}

/**
 * @brief Decide whether one write may proceed.
 * @return `kParamResultOk`, or the reason it may not.
 */
u16 check_write(const param_api::ParamDescriptor* d, u32 value) noexcept {
    if (d == nullptr) {
        return param_api::kParamResultUnknownId;
    }
    if ((d->flags & param_api::kParamFlagReadOnly) != 0u) {
        return param_api::kParamResultReadOnly;
    }
    if ((d->flags & param_api::kParamFlagRuntimeWritable) == 0u) {
        return param_api::kParamResultReadOnly;
    }
    if ((d->update_bit & inf_esc_core_param_provider_mutable_mask()) == 0u) {
        return param_api::kParamResultNotMutable;
    }
    if (value < d->min_value) {
        return param_api::kParamResultBelowMin;
    }
    if (value > d->max_value) {
        return param_api::kParamResultAboveMax;
    }
    return param_api::kParamResultOk;
}

/**
 * @brief Force the motor to a safe stop before a change takes effect.
 *
 * The host-link interlock is one-way by design: it raises a fatal, which
 * latches cutoff, and nothing lowers it again short of a reboot. That is
 * the right shape for a fatal, and it is why this is not called on every
 * write — only where a change genuinely must not meet a turning motor.
 *
 * Rebooting afterwards is part of the flow rather than a workaround: it
 * is also how an operator sees whether the values actually survived,
 * since a track stop cuts power the same way.
 *
 * Timing: the detector acts on the next inner tick, so the write itself
 * lands within that tick. A stricter version would wait for cutoff to be
 * observed before writing; it is not built here because the same channel
 * serves the boot image, where no inner loop is running and the wait
 * would never end.
 */
void force_motor_stop() noexcept {
    ::inf_esc_core::loop::common::safety::api::detail::
        inf_esc_core_safety_set_host_link_active(1u);
}

// --- dirty tracking ---------------------------------------------------
//
// A commit persists what was changed this session rather than the whole
// table, which is what keeps the store sparse and the boot load cheap.
// The set is a bitmap indexed by descriptor position; a table larger
// than the bitmap simply cannot mark its tail, so the capacity is
// checked rather than assumed.

constexpr u16 kDirtyCapacity = 256u;
u32 g_dirty[kDirtyCapacity / 32u] = {0u};

void mark_dirty(u16 index) noexcept {
    if (index < kDirtyCapacity) {
        g_dirty[index / 32u] |= (1u << (index % 32u));
    }
}

bool is_dirty(u16 index) noexcept {
    return index < kDirtyCapacity && (g_dirty[index / 32u] & (1u << (index % 32u))) != 0u;
}

void clear_dirty() noexcept {
    for (u32& w : g_dirty) {
        w = 0u;
    }
}

/** @return Index of @p id in the table, or 0xFFFF when absent. */
u16 index_of(u16 id) noexcept {
    const param_api::ParamDescriptor* table = inf_esc_core_param_provider_table();
    const u16 count = inf_esc_core_param_provider_count();
    if (table == nullptr) {
        return 0xFFFFu;
    }
    for (u16 i = 0u; i < count; ++i) {
        if (table[i].id == id) {
            return i;
        }
    }
    return 0xFFFFu;
}

/**
 * @brief Write every value changed this session into the store.
 * @return 1 when all of them landed, 0 otherwise.
 */
u8 persist_dirty() noexcept {
    if (inf_esc_core_param_store_available() == 0u) {
        return 0u;
    }
    const param_api::ParamDescriptor* table = inf_esc_core_param_provider_table();
    const u16 count = inf_esc_core_param_provider_count();
    if (table == nullptr) {
        return 0u;
    }

    u8 ok = 1u;
    u16 saved = 0u;
    for (u16 i = 0u; i < count; ++i) {
        if (!is_dirty(i)) {
            continue;
        }
        if ((table[i].flags & param_api::kParamFlagPersisted) == 0u) {
            continue;
        }
        u32 value = 0u;
        if (inf_esc_core_param_provider_read(table[i].id, &value) == 0u) {
            ok = 0u;
            continue;
        }
        if (inf_esc_core_param_store_save_one(table[i].id, value) == 0u) {
            ok = 0u;
            continue;
        }
        ++saved;
    }
    if (ok != 0u && saved != 0u) {
        clear_dirty();
    }
    return ok;
}

// --- command handlers -------------------------------------------------

// Request:  u16 start_index
// Response: u16 revision, u16 total, u16 offset, u16 row_bytes,
//           u16 rows_in_this_chunk, then that many descriptor rows.
int handle_descriptor_table(const u8* req, u16 req_len, u8* resp, u16 cap) noexcept {
    if (req_len < 2u) {
        return param_api::kParamChannelErrMalformedRequest;
    }
    constexpr u16 kHeaderBytes = 10u;
    if (cap < kHeaderBytes) {
        return param_api::kParamChannelErrResponseTooSmall;
    }

    const u16 total = inf_esc_core_param_provider_count();
    const param_api::ParamDescriptor* table = inf_esc_core_param_provider_table();
    const u16 offset = load_u16(req);

    u16 available = 0u;
    if (table != nullptr && offset < total) {
        available = static_cast<u16>(total - offset);
    }

    const u16 room = static_cast<u16>((cap - kHeaderBytes) / kDescriptorRowBytes);
    const u16 rows = (available < room) ? available : room;

    store_u16(resp + 0, param_api::kParamChannelRevision);
    store_u16(resp + 2, total);
    store_u16(resp + 4, offset);
    store_u16(resp + 6, kDescriptorRowBytes);
    store_u16(resp + 8, rows);

    if (rows != 0u) {
        std::memcpy(resp + kHeaderBytes, &table[offset],
                    static_cast<unsigned>(rows) * kDescriptorRowBytes);
    }
    return static_cast<int>(kHeaderBytes + (rows * kDescriptorRowBytes));
}

// Request:  u16 count, then count * u16 id
// Response: u16 revision, u16 count, then count * {u16 id, u16 status, u32 value}
int handle_read(const u8* req, u16 req_len, u8* resp, u16 cap) noexcept {
    if (req_len < 2u) {
        return param_api::kParamChannelErrMalformedRequest;
    }
    const u16 count = load_u16(req);
    if (req_len < static_cast<u16>(2u + (count * 2u))) {
        return param_api::kParamChannelErrMalformedRequest;
    }
    constexpr u16 kHeaderBytes = 4u;
    constexpr u16 kEntryBytes = 8u;
    if (cap < static_cast<u16>(kHeaderBytes + (count * kEntryBytes))) {
        return param_api::kParamChannelErrResponseTooSmall;
    }

    store_u16(resp + 0, param_api::kParamChannelRevision);
    store_u16(resp + 2, count);

    for (u16 i = 0u; i < count; ++i) {
        const u16 id = load_u16(req + 2u + (i * 2u));
        u8* entry = resp + kHeaderBytes + (i * kEntryBytes);
        u32 value = 0u;
        u16 status = param_api::kParamResultUnknownId;

        if (find_descriptor(id) != nullptr &&
            inf_esc_core_param_provider_read(id, &value) != 0u) {
            status = param_api::kParamResultOk;
        } else {
            value = 0u;
        }

        store_u16(entry + 0, id);
        store_u16(entry + 2, status);
        store_u32(entry + 4, value);
    }
    return static_cast<int>(kHeaderBytes + (count * kEntryBytes));
}

// Request:  u16 count, then count * {u16 id, u16 reserved, u32 value}
// Response: u16 revision, u16 count, then count * {u16 id, u16 result}
//
// Entries are independent: one rejection does not abort the batch, and
// an accepted entry stays applied. The host sees a result per id.
int handle_write(const u8* req, u16 req_len, u8* resp, u16 cap) noexcept {
    if (req_len < 2u) {
        return param_api::kParamChannelErrMalformedRequest;
    }
    const u16 count = load_u16(req);
    constexpr u16 kRequestEntryBytes = 8u;
    if (req_len < static_cast<u16>(2u + (count * kRequestEntryBytes))) {
        return param_api::kParamChannelErrMalformedRequest;
    }
    constexpr u16 kHeaderBytes = 4u;
    constexpr u16 kEntryBytes = 4u;
    if (cap < static_cast<u16>(kHeaderBytes + (count * kEntryBytes))) {
        return param_api::kParamChannelErrResponseTooSmall;
    }

    store_u16(resp + 0, param_api::kParamChannelRevision);
    store_u16(resp + 2, count);

    for (u16 i = 0u; i < count; ++i) {
        const u8* in = req + 2u + (i * kRequestEntryBytes);
        const u16 id = load_u16(in + 0);
        const u32 value = load_u32(in + 4);

        const u16 result = inf_esc_core_param_channel_apply_one(id, value);

        u8* entry = resp + kHeaderBytes + (i * kEntryBytes);
        store_u16(entry + 0, id);
        store_u16(entry + 2, result);
    }
    return static_cast<int>(kHeaderBytes + (count * kEntryBytes));
}

// Request:  u8 mode
// Response: u16 revision, u8 mode, u8 status
int handle_commit(const u8* req, u16 req_len, u8* resp, u16 cap) noexcept {
    if (req_len < 1u) {
        return param_api::kParamChannelErrMalformedRequest;
    }
    if (cap < 4u) {
        return param_api::kParamChannelErrResponseTooSmall;
    }
    const u8 mode = req[0];
    u8 status = 0u;
    if (mode == param_api::kParamCommitResetDefaults) {
        // Drop the persisted values too. Restoring defaults and then
        // having flash reinstate the old ones on the next boot would be
        // the opposite of what the host asked for.
        //
        // Clearing appends a marker rather than erasing — the stored
        // values are never put at risk to throw them away. It still
        // programs flash, so it takes the same stop as a persist.
        if (inf_esc_core_param_store_available() != 0u) {
            force_motor_stop();
            (void)inf_esc_core_param_store_clear();
        }
        status = inf_esc_core_param_provider_commit(mode);
    } else if (mode == param_api::kParamCommitPersist) {
        // Writing flash stalls instruction fetch on this class of part,
        // which would starve the inner loop mid-stride. Stop the motor
        // first, unconditionally — this is the one operation that can
        // never share the board with a turning rotor.
        force_motor_stop();
        status = persist_dirty();
    }

    store_u16(resp + 0, param_api::kParamChannelRevision);
    resp[2] = mode;
    resp[3] = status;
    return 4;
}

} // namespace

extern "C" {

__attribute__((weak)) inf_esc_core::base::u16
inf_esc_core_param_provider_count() noexcept {
    return 0u;
}

__attribute__((weak)) const inf_esc_core::param::api::ParamDescriptor*
inf_esc_core_param_provider_table() noexcept {
    return nullptr;
}

__attribute__((weak)) inf_esc_core::base::u32
inf_esc_core_param_provider_mutable_mask() noexcept {
    return 0u;
}

__attribute__((weak)) inf_esc_core::base::u8
inf_esc_core_param_provider_read(inf_esc_core::base::u16 id,
                                 inf_esc_core::base::u32* out_value) noexcept {
    (void)id;
    (void)out_value;
    return 0u;
}

__attribute__((weak)) inf_esc_core::base::u8
inf_esc_core_param_provider_write(inf_esc_core::base::u16 id,
                                  inf_esc_core::base::u32 value) noexcept {
    (void)id;
    (void)value;
    return 0u;
}

__attribute__((weak)) inf_esc_core::base::u8
inf_esc_core_param_provider_commit(inf_esc_core::base::u8 mode) noexcept {
    (void)mode;
    return 0u;
}

inf_esc_core::base::u16
inf_esc_core_param_channel_apply_one(inf_esc_core::base::u16 id,
                                     inf_esc_core::base::u32 value) noexcept {
    const param_api::ParamDescriptor* d = find_descriptor(id);
    const u16 verdict = check_write(d, value);
    if (verdict != param_api::kParamResultOk) {
        return verdict;
    }
    // Parameters marked as needing a stopped motor raise the interlock
    // before the value lands, not after.
    if ((d->flags & param_api::kParamFlagRequiresMotorStop) != 0u) {
        force_motor_stop();
    }

    if (inf_esc_core_param_provider_write(id, value) == 0u) {
        return param_api::kParamResultProviderRejected;
    }
    // Only a value that actually landed is worth persisting.
    mark_dirty(index_of(id));
    return param_api::kParamResultOk;
}

int inf_esc_core_param_channel_handle(inf_esc_core::base::u8 command,
                                      const inf_esc_core::base::u8* request,
                                      inf_esc_core::base::u16 request_bytes,
                                      inf_esc_core::base::u8* response,
                                      inf_esc_core::base::u16 response_capacity) noexcept {
    if (response == nullptr) {
        return param_api::kParamChannelErrResponseTooSmall;
    }
    if (request == nullptr && request_bytes != 0u) {
        return param_api::kParamChannelErrMalformedRequest;
    }

    switch (command) {
    case param_api::kParamCmdDescriptorTable:
        return handle_descriptor_table(request, request_bytes, response, response_capacity);
    case param_api::kParamCmdRead:
        return handle_read(request, request_bytes, response, response_capacity);
    case param_api::kParamCmdWrite:
        return handle_write(request, request_bytes, response, response_capacity);
    case param_api::kParamCmdCommit:
        return handle_commit(request, request_bytes, response, response_capacity);
    default:
        return param_api::kParamChannelErrUnknownCommand;
    }
}

} // extern "C"
