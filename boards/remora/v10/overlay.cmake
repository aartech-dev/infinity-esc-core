# boards/remora/v10/overlay.cmake
# Remora v1.0 (AT32F421) overlay: minimal footprint, six-step only.
# NOTE:
# - Flash/RAM budget reflects the small AT32F421 part used on v1.0.
# - Do NOT (re)define MCU macros here; those come from top-level CMake.

# ----------------------------
# Memory budget (for maps/logs)
# ----------------------------
set(ESC_FLASH_KB 64)   # total device flash (approx)
set(ESC_RAM_KB   16)
# A/B bank guidance (used by linker if you add a custom script later)
set(ESC_SLOT_A_KB 26)
set(ESC_SLOT_B_KB 26)
add_link_options(-Wl,--defsym,ESC_SLOT_A_MAX=${ESC_SLOT_A_KB}*1024)

# ---------------------------------
# Keep binary small and deterministic
# ---------------------------------
# Common shrink flags (Os, GC-sections, no exceptions/RTTI, nano nosys, LTO)
target_compile_options(infinity_esc_core PUBLIC
        -Os -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti)
target_link_options(infinity_esc_core PUBLIC
        -Wl,--gc-sections --specs=nano.specs --specs=nosys.specs)
# Try IPO/LTO if supported
include(CheckIPOSupported)
check_ipo_supported(RESULT _ipo)
if(_ipo)
    set_property(TARGET infinity_esc_core PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
endif()

# -------------------------
# Feature gating for v1.0
# -------------------------
# Six-step only; keep advanced telemetry/command bus off to save flash.
target_compile_definitions(infinity_esc_core PUBLIC
        ESC_BOARD_REMORA_V10
        ESC_COMM_SIX_STEP=1
        ESC_FEATURE_TLM_V1=1
        ESC_FEATURE_TLM_V2=0
        ESC_FEATURE_CMD_BUS=0
        ESC_HAVE_ESCAPE32_LOG=0
        ESC_TLM_SMOKE_DISABLED=1
)

# -------------------------------
# Header indexing for IDEs only
# -------------------------------
target_sources(infinity_esc_core PRIVATE
        ${CMAKE_SOURCE_DIR}/boards/board_common.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/v10/board_remora_v10.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/board_current_sense_defaults.hpp
)
set_source_files_properties(
        ${CMAKE_SOURCE_DIR}/boards/board_common.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/v10/board_remora_v10.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/board_current_sense_defaults.hpp
        PROPERTIES HEADER_FILE_ONLY TRUE
)

message(STATUS "[Infinity-ESC] Remora v1.0 overlay: six-step, minimal features, flash=${ESC_FLASH_KB}k")
