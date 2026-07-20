#pragma once
/**
 * @file api_param_channel.hpp
 * @brief Host-facing parameter channel: descriptor self-report, read,
 *        write, and commit.
 *
 * The channel is transport-agnostic. It decodes a request payload and
 * encodes a response payload; carrying those bytes over a UART, a
 * WiFi bridge, or anything else is the caller's business. The same TU
 * therefore serves both the boot image and the application image.
 *
 * ## What the device publishes
 *
 * A table of `ParamDescriptor` rows — numbers only. There are no
 * parameter name strings on the device and no text is parsed here. The
 * host keys its own vocabulary table on `id`; see ADR 0009.
 *
 * ## Where the parameters actually live
 *
 * Core owns the channel but not the parameters. A provider supplies
 * them through the weak `inf_esc_core_param_provider_*` ABI below. A
 * build with no provider links the weak defaults, reports an empty
 * table, and rejects every read and write — which is the correct
 * behaviour for a board that exposes no tunables.
 *
 * ## Enforcement lives here
 *
 * The channel is the first untrusted writer. Every write is checked
 * against the published descriptor — identity, writability, current
 * mutability, and bounds — before the provider sees it. A rejected
 * write is reported with a reason rather than silently clamped, so the
 * host can tell the difference between "applied" and "applied as
 * something else".
 *
 * [placeholder-version: api_param_channel.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::param::api {

using base::u16;
using base::u32;
using base::u8;

/** Wire revision of the channel payload encoding. */
static constexpr u16 kParamChannelRevision = 1u;

/**
 * @brief One published parameter description.
 *
 * Layout is wire-visible. The provider hands these rows straight
 * through, so its own descriptor must match this one byte for byte;
 * the provider side is what pins that with static assertions.
 *
 * `flags` is the static intent. Whether a parameter is writable *right
 * now* is `update_bit & inf_esc_core_param_provider_mutable_mask()`.
 *
 * Defaults are deliberately absent: for profile-driven parameters the
 * effective default follows the active profile and is runtime state, not
 * a table constant.
 */
struct ParamDescriptor {
    u16 id;
    u16 flags;
    u32 update_bit;
    u32 min_value;
    u32 max_value;
    u8 group;
    u8 unit;
    u8 storage_bytes;
    u8 _reserved0;
};

static_assert(sizeof(ParamDescriptor) == 20,
    "ParamDescriptor is published on the wire; size change is an ABI change");
static_assert(alignof(ParamDescriptor) == 4,
    "ParamDescriptor must be 4-byte aligned to match wire layout");

/** Static intent flags carried by `ParamDescriptor::flags`. */
enum : u16 {
    kParamFlagRuntimeWritable = (1u << 0),
    kParamFlagPersisted = (1u << 1),
    kParamFlagRequiresMotorStop = (1u << 2),
    kParamFlagDerived = (1u << 3),
    kParamFlagReadOnly = (1u << 4)
};

/** Channel command bytes. These extend the native protocol dispatch. */
enum : u8 {
    kParamCmdDescriptorTable = 0x30u,
    kParamCmdRead = 0x31u,
    kParamCmdWrite = 0x32u,
    kParamCmdCommit = 0x33u
};

/** Per-entry outcome. Zero means the entry was accepted. */
enum : u16 {
    kParamResultOk = 0u,
    kParamResultUnknownId = 1u,
    kParamResultReadOnly = 2u,
    kParamResultNotMutable = 3u,
    kParamResultBelowMin = 4u,
    kParamResultAboveMax = 5u,
    kParamResultProviderRejected = 6u
};

/** `kParamCmdCommit` modes. */
enum : u8 {
    kParamCommitPersist = 0u,
    kParamCommitResetDefaults = 1u
};

/** Negative returns from `inf_esc_core_param_channel_handle`. */
enum : int {
    kParamChannelErrUnknownCommand = -1,
    kParamChannelErrMalformedRequest = -2,
    kParamChannelErrResponseTooSmall = -3
};

} // namespace inf_esc_core::param::api

extern "C" {

// ---------------------------------------------------------------------
// Provider ABI. Weak defaults describe a board with no tunables.
// ---------------------------------------------------------------------

/** @return Number of rows in the descriptor table. Weak default: 0. */
inf_esc_core::base::u16 inf_esc_core_param_provider_count() noexcept;

/** @return Borrowed descriptor table, or null when empty. Weak default: null. */
const inf_esc_core::param::api::ParamDescriptor*
inf_esc_core_param_provider_table() noexcept;

/**
 * @brief Update bits that are mutable right now.
 *
 * A feature compiled as stub drops its bit; a locked selector drops its
 * bit. Weak default: 0 — nothing is mutable.
 */
inf_esc_core::base::u32 inf_esc_core_param_provider_mutable_mask() noexcept;

/**
 * @brief Read one parameter by id.
 * @return 1 on success, 0 if the id is unknown to the provider.
 */
inf_esc_core::base::u8 inf_esc_core_param_provider_read(
    inf_esc_core::base::u16 id, inf_esc_core::base::u32* out_value) noexcept;

/**
 * @brief Write one parameter by id.
 *
 * The channel has already checked identity, writability and bounds, so
 * a provider rejection here means the underlying apply refused it.
 *
 * @return 1 on success, 0 on rejection.
 */
inf_esc_core::base::u8 inf_esc_core_param_provider_write(
    inf_esc_core::base::u16 id, inf_esc_core::base::u32 value) noexcept;

/**
 * @brief Persist the current values, or restore compile-time defaults.
 * @return 1 on success, 0 if unsupported or failed.
 */
inf_esc_core::base::u8 inf_esc_core_param_provider_commit(
    inf_esc_core::base::u8 mode) noexcept;

// ---------------------------------------------------------------------
// Channel
// ---------------------------------------------------------------------

/**
 * @brief Check one value and write it through the provider.
 *
 * The single enforcement path. Both the wire handler and the store
 * loader go through it, so a value restored from flash is checked
 * exactly as a value arriving from a host — a store written by a more
 * permissive build cannot reintroduce an out-of-range setting.
 *
 * @return `kParamResultOk`, or the reason the write did not happen.
 */
inf_esc_core::base::u16 inf_esc_core_param_channel_apply_one(
    inf_esc_core::base::u16 id, inf_esc_core::base::u32 value) noexcept;

/**
 * @brief Decode one channel request and encode its response.
 *
 * @param command  One of `kParamCmd*`.
 * @param request  Request payload; may be null when `request_bytes` is 0.
 * @param request_bytes Length of @p request.
 * @param response Caller-owned response buffer.
 * @param response_capacity Bytes available in @p response.
 *
 * @return Number of bytes written to @p response, or a negative
 *         `kParamChannelErr*` value. Never writes past the capacity.
 *
 * Cold path. The descriptor table is served in chunks so it fits
 * whatever transfer size the transport allows.
 */
int inf_esc_core_param_channel_handle(
    inf_esc_core::base::u8 command,
    const inf_esc_core::base::u8* request,
    inf_esc_core::base::u16 request_bytes,
    inf_esc_core::base::u8* response,
    inf_esc_core::base::u16 response_capacity) noexcept;

} // extern "C"
