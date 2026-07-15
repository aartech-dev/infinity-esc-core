/*
 * @file diag_codes.cpp
 * @brief Resolver implementation for the canonical diagnostic code table.
 *
 * Builds the code->text lookup straight from INF_ESC_DIAG_CODE_LIST so the
 * enum and the string table can never drift. The boot + Core bands resolve
 * here; codes outside them fall through to the weak Engine extension hook.
 *
 * This TU is dependency-light on purpose: the boot unit links it to name its
 * own codes without pulling in any firmware module.
 *
 * [placeholder-version: diag_codes.cpp v1]
 */

#include <inf_esc_core/diag/api_diag_codes.hpp>

namespace {

using inf_esc_core::base::u16;

struct DiagCodeName {
    u16 code;
    const char* text;
};

// One row per code, expanded from the single list.
constexpr DiagCodeName kTable[] = {
#define INF_ESC_DIAG_X(name, value, text) { value, text },
    INF_ESC_DIAG_CODE_LIST(INF_ESC_DIAG_X)
#undef INF_ESC_DIAG_X
};

constexpr unsigned kTableCount = sizeof(kTable) / sizeof(kTable[0]);

} // namespace

extern "C" {

void inf_esc_core_diag_codes_rev_1() noexcept {}

// Weak default: overlays that own higher bands (Engine) override this.
[[gnu::weak]]
const char* inf_esc_core_diag_code_name_extension(u16 /*code*/) noexcept {
    return nullptr;
}

const char* inf_esc_core_diag_code_name(u16 code) noexcept {
    for (unsigned i = 0; i < kTableCount; ++i) {
        if (kTable[i].code == code) {
            return kTable[i].text;
        }
    }
    const char* ext = inf_esc_core_diag_code_name_extension(code);
    return (ext != nullptr) ? ext : "unknown";
}

inf_esc_core::base::u8 inf_esc_core_diag_code_band(u16 code) noexcept {
    return inf_esc_core::diag::code_band(code);
}

inf_esc_core::base::u8 inf_esc_core_diag_code_is_boot(u16 code) noexcept {
    return inf_esc_core::diag::code_is_boot(code) ? 1u : 0u;
}

} // extern "C"
