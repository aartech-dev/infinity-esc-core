/**
 * @file test_board_api.cpp
 * @brief Unit tests for the board API consumer surface (Core).
 *
 * Exercises the inline wrapper layer of board_api.hpp against whichever
 * backend the build selected (host_stub on host runs). Verifies that:
 *  - init() pins the rev_1 symbol at link time and runs without crashing
 *  - name() / mcu_family() return non-null pointers (the backend
 *    contract requires static-storage strings)
 *  - info() returns a valid BoardStaticInfo with non-null descriptors
 *    and a non-negative pwm_freq_hz
 *  - register_hw_init() accepts both a real hook and nullptr
 *
 * [placeholder-version: test_board_api.cpp v3]
 */

#include <inf_esc_core/board/board_api.hpp>
#include <support/inf_test_runner.hpp>

namespace board_api = inf_esc_core::board::api;

namespace {

void init_pins_rev_and_runs() {
    INF_TEST_CASE("init_pins_rev_and_runs");
    // init() pins inf_esc_core_hal_board_api_rev_1 at link time and
    // forwards to the backend init. The link itself proves the rev
    // symbol exists; running the call proves no crash.
    board_api::init();
    INF_TEST_REQUIRE(true);
}

void identity_strings_are_non_null() {
    INF_TEST_CASE("identity_strings_are_non_null");
    const char* n = board_api::name();
    const char* mcu = board_api::mcu_family();
    INF_TEST_REQUIRE(n != nullptr);
    INF_TEST_REQUIRE(mcu != nullptr);
}

void info_is_well_formed() {
    INF_TEST_CASE("info_is_well_formed");
    const auto bi = board_api::info();
    // Numeric fields must respect the documented contract (>= 0 for the
    // float, sentinel 0 allowed for the IDs when unknown).
    INF_TEST_REQUIRE(bi.pwm_freq_hz >= 0.0F);
    // Every descriptor pointer is contracted as non-null static storage.
    INF_TEST_REQUIRE(bi.board_name != nullptr);
    INF_TEST_REQUIRE(bi.board_variant != nullptr);
    INF_TEST_REQUIRE(bi.board_version != nullptr);
    INF_TEST_REQUIRE(bi.mcu_family != nullptr);
    INF_TEST_REQUIRE(bi.fet_output_name != nullptr);
    INF_TEST_REQUIRE(bi.fet_reverse_name != nullptr);
}

inf_esc_core::base::u32 g_hook_calls = 0u;
void test_hook() { ++g_hook_calls; }

void register_hw_init_accepts_hook_and_null() {
    INF_TEST_CASE("register_hw_init_accepts_hook_and_null");
    g_hook_calls = 0u;
    board_api::register_hw_init(&test_hook);
    board_api::init();
    INF_TEST_REQUIRE_EQ(g_hook_calls, 1u);

    // Replacing with nullptr must be safe; subsequent init() must not
    // crash and must not call the previous hook either.
    board_api::register_hw_init(nullptr);
    board_api::init();
    INF_TEST_REQUIRE_EQ(g_hook_calls, 1u);
}

void abi_alignment_is_pointer_aligned() {
    INF_TEST_CASE("abi_alignment_is_pointer_aligned");
    // BoardStaticInfo carries pointers, so its alignment must match a
    // pointer on the target ABI. sizeof() varies between 32- and 64-bit
    // targets and is intentionally not pinned here.
    INF_TEST_REQUIRE_EQ(alignof(board_api::BoardStaticInfo), alignof(const char*));
}

} // namespace

int main() {
    init_pins_rev_and_runs();
    identity_strings_are_non_null();
    info_is_well_formed();
    register_hw_init_accepts_hook_and_null();
    abi_alignment_is_pointer_aligned();
    INF_TEST_MAIN_RETURN();
}
