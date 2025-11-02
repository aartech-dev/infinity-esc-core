# boards/remora/v12/overlay.cmake
# Remora v1.2 (AT32F421) overlay: compact image, twelve-step default.
# NOTE:
# - Same AT32F421 constraints as v1.0 unless your board uses a larger part.
# - Do NOT redefine MCU macros here; they come from the top-level CMake.

# ----------------------------
# Memory budget (for maps/logs)
# ----------------------------
set(ESC_FLASH_KB 64)
set(ESC_RAM_KB   16)
set(ESC_SLOT_A_KB 26)
set(ESC_SLOT_B_KB 26)
add_link_options(-Wl,--defsym,ESC_SLOT_A_MAX=${ESC_SLOT_A_KB}*1024)

# ---------------------------------
# Keep binary small and deterministic
# ---------------------------------
target_compile_options(infinity_esc_core PUBLIC
        -Os -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti)
target_link_options(infinity_esc_core PUBLIC
        -Wl,--gc-sections --specs=nano.specs --specs=nosys.specs)
include(CheckIPOSupported)
check_ipo_supported(RESULT _ipo_v12)
if(_ipo_v12)
    set_property(TARGET infinity_esc_core PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
endif()

# -------------------------
# Feature gating for v1.2
# -------------------------
target_compile_definitions(infinity_esc_core PUBLIC
        ESC_BOARD_REMORA_V12
        ESC_COMM_TWELVE_STEP=1
        ESC_FEATURE_TLM_V1=1
        ESC_FEATURE_TLM_V2=0
        ESC_FEATURE_CMD_BUS=0
        ESC_HAVE_ESCAPE32_LOG=0
)

# -------------------------------
# Header indexing for IDEs only
# -------------------------------
target_sources(infinity_esc_core PRIVATE
        ${CMAKE_SOURCE_DIR}/boards/board_common.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/v12/board_remora_v12.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/board_current_sense_defaults.hpp
)
set_source_files_properties(
        ${CMAKE_SOURCE_DIR}/boards/board_common.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/v12/board_remora_v12.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/board_current_sense_defaults.hpp
        PROPERTIES HEADER_FILE_ONLY TRUE
)

message(STATUS "[Infinity-ESC] Remora v1.2 overlay: twelve-step, minimal features, flash=${ESC_FLASH_KB}k")
