#pragma once
/**
 * @file api_control.hpp
 * @brief Control-law output contract for the motor pipeline (Core).
 *
 * Control prepares drive/brake magnitudes and constraint flags for the
 * motor scheme; parameter commits happen at the inner loop commit point.
 *
 * Status: this header is currently a reserved placeholder. The
 * ControlLawOutput POD below is not consumed by any in-tree TU yet; it is
 * kept as a stable extension point for an external control provider that
 * needs to expose a lightweight, snapshot-only output contract separate
 * from the in-pipeline ControlSnapshot used today. Removing the header
 * would break that extension surface.
 *
 * Design intent:
 *  - POD-like, no standard library.
 *  - Wire layout locked by the static_assert below; any field change is
 *    an ABI break and requires a revision bump.
 *  - Lives in the api::control sub-namespace to keep the future external
 *    contract obvious at the call site.
 *
 * [placeholder-version: api_control.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::control {

    struct ControlLawOutput {
        base::u16 drive_q15 = 0; // [0..32767]
        base::u16 brake_q15 = 0; // [0..32767]

        // Reserved bitmask for future control-law signalling (e.g. saturation,
        // constraint-active markers). Bits 0..31 MUST be left zero by
        // producers until a higher revision symbol assigns them.
        base::u32 flags     = 0;
    };

    static_assert(sizeof(ControlLawOutput) == 8,
        "ControlLawOutput ABI size must be 8 bytes; bump rev symbol on intentional change");
    static_assert(alignof(ControlLawOutput) == 4,
        "ControlLawOutput must be 4-byte aligned to match wire layout");

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::control
