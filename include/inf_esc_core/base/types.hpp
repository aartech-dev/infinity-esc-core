#pragma once
/**
 * @file types.hpp
 * @brief Minimal fixed-width and core types for inf_esc_core.
 *
 * Foundation header for the entire Core code base. Defines the fixed-
 * width integer aliases (u8..u64, i8..i64), the float aliases (f32, f64),
 * a standard-library-free size type (usize) and a couple of normalisation
 * constants. Wire-layout sizes are pinned by the static_asserts below so
 * an unexpected toolchain change fails configuration rather than ABI.
 *
 * Toolchain strategy:
 *  - Preferred path uses the GCC/Clang `__UINT*_TYPE__` / `__INT*_TYPE__`
 *    builtins, which always match the matching `<cstdint>` aliases without
 *    needing the standard library.
 *  - Fallback path uses commonly-embedded assumptions about
 *    unsigned/signed char/short/int/long long widths and verifies them
 *    via the same static_asserts.
 *
 * Intentionally avoids every standard library include.
 *
 * [placeholder-version: types.hpp v2]
 */

namespace inf_esc_core::base {

    // ---- Fixed-width integer aliases -------------------------------------
#if defined(__UINT8_TYPE__) && defined(__UINT16_TYPE__) && defined(__UINT32_TYPE__) && defined(__UINT64_TYPE__) && \
defined(__INT8_TYPE__)  && defined(__INT16_TYPE__)  && defined(__INT32_TYPE__)  && defined(__INT64_TYPE__)

    using u8  = __UINT8_TYPE__;
    using u16 = __UINT16_TYPE__;
    using u32 = __UINT32_TYPE__;
    using u64 = __UINT64_TYPE__;

    using i8  = __INT8_TYPE__;
    using i16 = __INT16_TYPE__;
    using i32 = __INT32_TYPE__;
    using i64 = __INT64_TYPE__;

#else
    // Fallback: rely on commonly embedded assumptions and verify them via
    // the static_asserts below.
    using u8  = unsigned char;
    using u16 = unsigned short;
    using u32 = unsigned int;
    using u64 = unsigned long long;

    using i8  = signed char;
    using i16 = signed short;
    using i32 = signed int;
    using i64 = signed long long;
#endif

    static_assert(sizeof(u8)  == 1, "u8 must be 1 byte");
    static_assert(sizeof(u16) == 2, "u16 must be 2 bytes");
    static_assert(sizeof(u32) == 4, "u32 must be 4 bytes");
    static_assert(sizeof(u64) == 8, "u64 must be 8 bytes");

    static_assert(sizeof(i8)  == 1, "i8 must be 1 byte");
    static_assert(sizeof(i16) == 2, "i16 must be 2 bytes");
    static_assert(sizeof(i32) == 4, "i32 must be 4 bytes");
    static_assert(sizeof(i64) == 8, "i64 must be 8 bytes");

    // ---- Floating-point aliases ------------------------------------------
    using f32 = float;
    using f64 = double;

    static_assert(sizeof(f32) == 4, "f32 must be 4 bytes");
    static_assert(sizeof(f64) == 8, "f64 must be 8 bytes");

    // ---- Size type (size_t without <cstddef>) ----------------------------
    // Reserved as a Core-owned size alias for future API additions; not
    // pulled in via <cstddef> so this header stays standard-library-free.
    using usize = decltype(sizeof(0));

    // ---- Common limits for normalization and scaling ---------------------
    // Reserved convenience constants for f32 normalisation paths. Emit no
    // runtime cost when unused.
    inline constexpr f32 f32_zero = 0.0F;
    inline constexpr f32 f32_one  = 1.0F;

} // namespace inf_esc_core::base
