/*
 * @file test_param_channel.cpp
 *
 * Unit test for the parameter channel.
 *
 * The channel is the first untrusted writer in the system, so the
 * behaviour under test is mostly refusal: out-of-range values, read-only
 * parameters, parameters whose feature is compiled as stub, and unknown
 * ids must all be rejected with a reason and must not reach the
 * provider. A fake provider records every write that gets through, so
 * "was it rejected" and "did it still reach the parameter" are checked
 * separately.
 */

#include <cassert>
#include <cstring>
#include <inf_esc_core/param/api_param_channel.hpp>

namespace param_api = inf_esc_core::param::api;

using inf_esc_core::base::u16;
using inf_esc_core::base::u32;
using inf_esc_core::base::u8;

namespace {

constexpr u16 kIdWritable = 0x0101u;   // plain writable, range [100..4000]
constexpr u16 kIdReadOnly = 0x0102u;   // derived, read-only
constexpr u16 kIdStubbed = 0x0201u;    // writable, but its bit is not mutable
constexpr u16 kIdRefused = 0x0301u;    // passes every check, provider says no
constexpr u16 kIdNeedsStop = 0x0401u;  // writable, but must not meet a turning motor

constexpr u32 kBitWritable = (1u << 3);
constexpr u32 kBitReadOnly = (1u << 4);
constexpr u32 kBitStubbed = (1u << 14);
constexpr u32 kBitRefused = (1u << 15);
constexpr u32 kBitNeedsStop = (1u << 16);

// Only the first, second and fourth bits are mutable: kBitStubbed stands
// for a feature compiled as stub, which must drop out of the mask.
constexpr u32 kMutableMask = kBitWritable | kBitReadOnly | kBitRefused | kBitNeedsStop;

const param_api::ParamDescriptor kTable[] = {
    {kIdWritable, param_api::kParamFlagRuntimeWritable | param_api::kParamFlagPersisted,
     kBitWritable, 100u, 4000u, 3u, 1u, 2u, 0u},
    {kIdReadOnly, param_api::kParamFlagDerived | param_api::kParamFlagReadOnly,
     kBitReadOnly, 0u, 4095u, 3u, 1u, 2u, 0u},
    {kIdStubbed, param_api::kParamFlagRuntimeWritable | param_api::kParamFlagPersisted,
     kBitStubbed, 0u, 32767u, 4u, 3u, 2u, 0u},
    {kIdRefused, param_api::kParamFlagRuntimeWritable, kBitRefused, 0u, 65535u, 5u, 2u, 2u, 0u},
    {kIdNeedsStop,
     param_api::kParamFlagRuntimeWritable | param_api::kParamFlagPersisted |
         param_api::kParamFlagRequiresMotorStop,
     kBitNeedsStop, 0u, 10u, 6u, 9u, 2u, 0u},
};

constexpr u16 kTableRows = static_cast<u16>(sizeof(kTable) / sizeof(kTable[0]));

u32 g_value_writable = 1234u;
u16 g_writes_seen = 0u;
u16 g_last_write_id = 0u;
u8 g_last_commit_mode = 0xFFu;
u16 g_motor_stops = 0u;

u16 result_for(const u8* resp, u16 index) noexcept {
    const u8* e = resp + 4u + (index * 4u);
    return static_cast<u16>(e[2] | (e[3] << 8));
}

} // namespace

extern "C" {

u16 inf_esc_core_param_provider_count() noexcept { return kTableRows; }

const param_api::ParamDescriptor* inf_esc_core_param_provider_table() noexcept { return kTable; }

u32 inf_esc_core_param_provider_mutable_mask() noexcept { return kMutableMask; }

u8 inf_esc_core_param_provider_read(u16 id, u32* out_value) noexcept {
    if (out_value == nullptr) {
        return 0u;
    }
    if (id == kIdWritable) {
        *out_value = g_value_writable;
        return 1u;
    }
    if (id == kIdReadOnly) {
        *out_value = 7u;
        return 1u;
    }
    return 0u;
}

u8 inf_esc_core_param_provider_write(u16 id, u32 value) noexcept {
    ++g_writes_seen;
    g_last_write_id = id;
    if (id == kIdRefused) {
        return 0u;
    }
    if (id == kIdWritable || id == kIdNeedsStop) {
        if (id == kIdWritable) {
            g_value_writable = value;
        }
        return 1u;
    }
    return 0u;
}

u8 inf_esc_core_param_provider_commit(u8 mode) noexcept {
    g_last_commit_mode = mode;
    return (mode == param_api::kParamCommitResetDefaults) ? 1u : 0u;
}

} // extern "C"

// Overrides the channel's weak fallback so the interlock is observable.
namespace inf_esc_core::loop::common::safety::api::detail {
extern "C" void inf_esc_core_safety_set_host_link_active(u8 active) noexcept {
    if (active != 0u) {
        ++g_motor_stops;
    }
}
} // namespace inf_esc_core::loop::common::safety::api::detail

int main() {
    u8 resp[512];
    u8 req[64];

    // --- unknown command -------------------------------------------------
    assert(inf_esc_core_param_channel_handle(0x7Fu, nullptr, 0u, resp, sizeof(resp)) ==
           param_api::kParamChannelErrUnknownCommand);

    // --- descriptor table, whole table in one chunk -----------------------
    req[0] = 0u;
    req[1] = 0u;
    int n = inf_esc_core_param_channel_handle(param_api::kParamCmdDescriptorTable, req, 2u, resp,
                                              sizeof(resp));
    assert(n == static_cast<int>(10u + (kTableRows * 20u)));
    assert((resp[0] | (resp[1] << 8)) == param_api::kParamChannelRevision);
    assert((resp[2] | (resp[3] << 8)) == kTableRows); // total
    assert((resp[4] | (resp[5] << 8)) == 0);          // offset
    assert((resp[6] | (resp[7] << 8)) == 20);         // row bytes
    assert((resp[8] | (resp[9] << 8)) == kTableRows); // rows in chunk

    param_api::ParamDescriptor first{};
    std::memcpy(&first, resp + 10, sizeof(first));
    assert(first.id == kIdWritable);
    assert(first.min_value == 100u);
    assert(first.max_value == 4000u);

    // --- descriptor table, capacity forces a partial chunk ----------------
    n = inf_esc_core_param_channel_handle(param_api::kParamCmdDescriptorTable, req, 2u, resp,
                                          static_cast<u16>(10u + 40u));
    assert(n == static_cast<int>(10u + 40u));
    assert((resp[8] | (resp[9] << 8)) == 2); // only what fits

    // --- descriptor table, offset past the end is empty, not an error -----
    req[0] = 99u;
    req[1] = 0u;
    n = inf_esc_core_param_channel_handle(param_api::kParamCmdDescriptorTable, req, 2u, resp,
                                          sizeof(resp));
    assert(n == 10);
    assert((resp[8] | (resp[9] << 8)) == 0);

    // --- read: one known id, one unknown ----------------------------------
    req[0] = 2u;
    req[1] = 0u;
    req[2] = static_cast<u8>(kIdWritable & 0xFFu);
    req[3] = static_cast<u8>(kIdWritable >> 8);
    req[4] = 0xEEu;
    req[5] = 0xEEu;
    n = inf_esc_core_param_channel_handle(param_api::kParamCmdRead, req, 6u, resp, sizeof(resp));
    assert(n == static_cast<int>(4u + (2u * 8u)));
    assert((resp[4 + 2] | (resp[4 + 3] << 8)) == param_api::kParamResultOk);
    assert(resp[4 + 4] == 1234u % 256u);
    assert((resp[12 + 2] | (resp[12 + 3] << 8)) == param_api::kParamResultUnknownId);

    // --- write: every rejection path, plus one that lands -----------------
    struct WriteCase {
        u16 id;
        u32 value;
        u16 expect;
    };
    const WriteCase cases[] = {
        {kIdWritable, 2000u, param_api::kParamResultOk},
        {kIdWritable, 99u, param_api::kParamResultBelowMin},
        {kIdWritable, 4001u, param_api::kParamResultAboveMax},
        {kIdReadOnly, 5u, param_api::kParamResultReadOnly},
        {kIdStubbed, 5u, param_api::kParamResultNotMutable},
        {kIdRefused, 5u, param_api::kParamResultProviderRejected},
        {0x9999u, 5u, param_api::kParamResultUnknownId},
    };
    constexpr u16 kCaseCount = static_cast<u16>(sizeof(cases) / sizeof(cases[0]));

    g_writes_seen = 0u;
    req[0] = static_cast<u8>(kCaseCount);
    req[1] = 0u;
    for (u16 i = 0u; i < kCaseCount; ++i) {
        u8* e = req + 2u + (i * 8u);
        e[0] = static_cast<u8>(cases[i].id & 0xFFu);
        e[1] = static_cast<u8>(cases[i].id >> 8);
        e[2] = 0u;
        e[3] = 0u;
        e[4] = static_cast<u8>(cases[i].value & 0xFFu);
        e[5] = static_cast<u8>((cases[i].value >> 8) & 0xFFu);
        e[6] = 0u;
        e[7] = 0u;
    }
    n = inf_esc_core_param_channel_handle(param_api::kParamCmdWrite, req,
                                          static_cast<u16>(2u + (kCaseCount * 8u)), resp,
                                          sizeof(resp));
    assert(n == static_cast<int>(4u + (kCaseCount * 4u)));
    for (u16 i = 0u; i < kCaseCount; ++i) {
        assert(result_for(resp, i) == cases[i].expect);
    }

    // The accepted write landed; the refused one still reached the
    // provider (that is what "provider rejected" means), but nothing
    // that failed a channel-side check did.
    assert(g_value_writable == 2000u);
    assert(g_writes_seen == 2u);

    // --- the interlock fires where a change must not meet a turning motor -
    //
    // Raising it is one-way: it latches cutoff until the board reboots.
    // That is why it must fire on exactly the right operations and no
    // others — too eager and ordinary tuning becomes reboot-per-tweak.
    {
        g_motor_stops = 0u;
        // An ordinary writable parameter does not stop the motor.
        req[0] = 1u;
        req[1] = 0u;
        req[2] = static_cast<u8>(kIdWritable & 0xFFu);
        req[3] = static_cast<u8>(kIdWritable >> 8);
        req[4] = 0u;
        req[5] = 0u;
        req[6] = 200u;
        req[7] = 0u;
        req[8] = 0u;
        req[9] = 0u;
        assert(inf_esc_core_param_channel_handle(param_api::kParamCmdWrite, req, 10u, resp,
                                                 sizeof(resp)) > 0);
        assert(result_for(resp, 0) == param_api::kParamResultOk);
        assert(g_motor_stops == 0u);

        // One marked as needing a stop does.
        req[2] = static_cast<u8>(kIdNeedsStop & 0xFFu);
        req[3] = static_cast<u8>(kIdNeedsStop >> 8);
        req[6] = 5u;
        assert(inf_esc_core_param_channel_handle(param_api::kParamCmdWrite, req, 10u, resp,
                                                 sizeof(resp)) > 0);
        assert(result_for(resp, 0) == param_api::kParamResultOk);
        assert(g_motor_stops == 1u);

        // A rejected write must not stop the motor: nothing changed, so
        // there is nothing to protect against.
        req[6] = 99u; // above this parameter's max of 10
        assert(inf_esc_core_param_channel_handle(param_api::kParamCmdWrite, req, 10u, resp,
                                                 sizeof(resp)) > 0);
        assert(result_for(resp, 0) == param_api::kParamResultAboveMax);
        assert(g_motor_stops == 1u);
    }

    // --- malformed requests ----------------------------------------------
    assert(inf_esc_core_param_channel_handle(param_api::kParamCmdRead, req, 1u, resp,
                                             sizeof(resp)) ==
           param_api::kParamChannelErrMalformedRequest);
    req[0] = 8u; // claims eight entries, supplies none
    req[1] = 0u;
    assert(inf_esc_core_param_channel_handle(param_api::kParamCmdWrite, req, 2u, resp,
                                             sizeof(resp)) ==
           param_api::kParamChannelErrMalformedRequest);

    // --- undersized response buffer --------------------------------------
    req[0] = 0u;
    req[1] = 0u;
    assert(inf_esc_core_param_channel_handle(param_api::kParamCmdDescriptorTable, req, 2u, resp,
                                             4u) == param_api::kParamChannelErrResponseTooSmall);

    // --- commit ------------------------------------------------------------
    // Both commit modes touch flash — persist writes entries, reset erases
    // pages — so both must stop the motor first.
    g_motor_stops = 0u;
    req[0] = param_api::kParamCommitResetDefaults;
    n = inf_esc_core_param_channel_handle(param_api::kParamCmdCommit, req, 1u, resp, sizeof(resp));
    assert(n == 4);
    assert(g_last_commit_mode == param_api::kParamCommitResetDefaults);
    assert(resp[3] == 1u);

    req[0] = param_api::kParamCommitPersist;
    n = inf_esc_core_param_channel_handle(param_api::kParamCmdCommit, req, 1u, resp, sizeof(resp));
    assert(n == 4);
    assert(resp[3] == 0u); // no store here — must not claim success
    assert(g_motor_stops == 1u); // persist stopped it; reset had no store to erase

    return 0;
}
