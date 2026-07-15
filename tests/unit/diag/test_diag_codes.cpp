/*
 * @file test_diag_codes.cpp
 *
 * Verifies the canonical diagnostic code table:
 *   - kDiagOk is 0x0000.
 *   - the resolver names known boot + firmware codes.
 *   - unmapped codes resolve to "unknown" (never null).
 *   - boot vs firmware domain classification matches the band layout.
 *   - no two table entries share a code value (the wire contract).
 *   - the weak extension hook default returns null.
 *
 * Includes the resolver TU directly so the test is self-contained.
 *
 * [placeholder-version: test_diag_codes.cpp v1]
 */

#include "../../../src/diag/diag_codes.cpp"
#include <inf_esc_core/diag/api_diag_codes.hpp>

#include <cstdio>
#include <cstring>

namespace diag = inf_esc_core::diag;

int main() {
    // kDiagOk is the general-band zero code.
    if (diag::kDiagOk != 0x0000u) {
        std::fprintf(stderr, "[diag] kDiagOk != 0\n");
        return 1;
    }

    // Known codes resolve to their text.
    if (std::strcmp(inf_esc_core_diag_code_name(diag::kDiagBootloaderImageAbsent),
                    "bootloader: no application image") != 0) {
        std::fprintf(stderr, "[diag] bootloader image-absent name wrong\n");
        return 2;
    }
    if (std::strcmp(inf_esc_core_diag_code_name(diag::kDiagSafetyOverCurrent),
                    "safety: over-current") != 0) {
        std::fprintf(stderr, "[diag] safety over-current name wrong\n");
        return 3;
    }

    // Unmapped code -> "unknown", never null (band 0x2B has no entries).
    const char* unk = inf_esc_core_diag_code_name(0x2BADu);
    if (unk == nullptr || std::strcmp(unk, "unknown") != 0) {
        std::fprintf(stderr, "[diag] unmapped code did not resolve to unknown\n");
        return 4;
    }

    // Boot domain classification.
    if (inf_esc_core_diag_code_is_boot(diag::kDiagBootloaderImageCrcBad) != 1u) {
        std::fprintf(stderr, "[diag] bootloader code not classified as boot\n");
        return 5;
    }
    if (inf_esc_core_diag_code_is_boot(diag::kDiagSafetyOverCurrent) != 0u) {
        std::fprintf(stderr, "[diag] safety code wrongly classified as boot\n");
        return 6;
    }
    if (!diag::code_is_firmware(diag::kDiagSafetyOverCurrent)) {
        std::fprintf(stderr, "[diag] safety code not classified as firmware\n");
        return 7;
    }

    // Band byte extraction.
    if (inf_esc_core_diag_code_band(diag::kDiagSafetyOverCurrent) != diag::kBandSafety) {
        std::fprintf(stderr, "[diag] band byte mismatch\n");
        return 8;
    }

    // No duplicate code values in the table.
    for (unsigned i = 0; i < kTableCount; ++i) {
        for (unsigned j = i + 1; j < kTableCount; ++j) {
            if (kTable[i].code == kTable[j].code) {
                std::fprintf(stderr, "[diag] duplicate code 0x%04X at %u/%u\n",
                             kTable[i].code, i, j);
                return 9;
            }
        }
    }

    // Weak extension default returns null (no overlay linked here).
    if (inf_esc_core_diag_code_name_extension(0x5001u) != nullptr) {
        std::fprintf(stderr, "[diag] weak extension default not null\n");
        return 10;
    }

    std::fprintf(stderr, "[diag] OK (%u codes, name+band+domain+dedup)\n", kTableCount);
    return 0;
}
