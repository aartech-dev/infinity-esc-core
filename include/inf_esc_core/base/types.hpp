#pragma once
/*
 * @file types.hpp
 * @brief Minimal fixed-width and core types for inf_esc_core.
 *
 * This header avoids it a standard library includes on purpose.
 * It provides fixed-width integer aliases with compile-time size checks.
 *
 * [placeholder-version: types.hpp v1]
 */

namespace inf_esc_core::base {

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
    // Fallback: rely on commonly embedded assumptions and verify them.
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

    using f32 = float;
    using f64 = double;

    // size_t without <cstddef>
    using usize = decltype(sizeof(0));

    // Common limits for normalization and scaling.
    inline constexpr f32 f32_zero = 0.0F;
    inline constexpr f32 f32_one  = 1.0F;

} // namespace inf_esc_core::base
