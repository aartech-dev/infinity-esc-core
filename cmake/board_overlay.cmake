# All comments in English by project convention.

# Resolve and include a board-specific overlay CMake file.
# Keeps the root CMakeLists.txt stable while allowing per-board tweaks.

# ------------------------------------------------------------------------------
# 1) Backward compatible mapping for older flags/values
# ------------------------------------------------------------------------------
if(ESC_BOARD STREQUAL "remora_v1")
    message(WARNING "[Infinity-ESC] Deprecated board ID 'remora_v1' -> mapping to remora_v10")
    set(ESC_BOARD "remora_v10" CACHE STRING "" FORCE)
elseif(ESC_BOARD STREQUAL "remora_v2")
    message(WARNING "[Infinity-ESC] Deprecated board ID 'remora_v2' -> mapping to remora_v12")
    set(ESC_BOARD "remora_v12" CACHE STRING "" FORCE)
endif()

# Default if not given
if(NOT ESC_BOARD)
    set(ESC_BOARD "remora_v10" CACHE STRING "Board model" FORCE)
endif()

# ------------------------------------------------------------------------------
# 2) Map ESC_BOARD -> overlay path (from board family directory, NOT MCU)
#    Example: remora_v12 -> ${SRC}/boards/remora/v12/overlay.cmake
# ------------------------------------------------------------------------------
string(REPLACE "_" ";" _TOKENS "${ESC_BOARD}")
list(LENGTH _TOKENS _TOKS_LEN)
if(NOT _TOKS_LEN EQUAL 2)
    message(FATAL_ERROR "ESC_BOARD='${ESC_BOARD}' must be in form <family>_<version> (e.g. remora_v12)")
endif()
list(GET _TOKENS 0 _BOARD_FAMILY)
list(GET _TOKENS 1 _BOARD_VER)

set(_BOARD_OVERLAY
        "${CMAKE_SOURCE_DIR}/boards/${_BOARD_FAMILY}/${_BOARD_VER}/overlay.cmake")

if(NOT EXISTS "${_BOARD_OVERLAY}")
    message(FATAL_ERROR "Board overlay not found: ${_BOARD_OVERLAY}")
endif()

# ------------------------------------------------------------------------------
# 3) MCU family include path injection
#    We DO NOT keep overlays under /boards/mcu; instead we only include headers.
#    Provide a small mapping from board family -> MCU family.
#    Extend this table as new families/MCUs are added.
# ------------------------------------------------------------------------------
set(_MCU_FAMILY "")

# Current known mappings
if(_BOARD_FAMILY STREQUAL "remora")
    # Remora boards are AT32F421-based in our tree (adjust if v20 differs).
    set(_MCU_FAMILY "at32f421")
endif()

if(NOT _MCU_FAMILY)
    message(STATUS "[Infinity-ESC] No explicit MCU mapping for family '${_BOARD_FAMILY}'. "
            "If needed, add one here to expose boards/mcu/<family>/include.")
else()
    set(_MCU_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/boards/mcu/${_MCU_FAMILY}/include")
    if(EXISTS "${_MCU_INCLUDE_DIR}")
        target_include_directories(infinity_esc_core PUBLIC "${_MCU_INCLUDE_DIR}")
        message(STATUS "[Infinity-ESC] MCU include: ${_MCU_INCLUDE_DIR} (family=${_MCU_FAMILY})")
    else()
        message(WARNING "[Infinity-ESC] Expected MCU include dir not found: ${_MCU_INCLUDE_DIR}")
    endif()
endif()

# ------------------------------------------------------------------------------
# 4) Include the board overlay
# ------------------------------------------------------------------------------
include("${_BOARD_OVERLAY}")
message(STATUS "[Infinity-ESC] Board overlay loaded: ${_BOARD_OVERLAY}")
