# cmake/board_overlay.cmake
# Resolve and include a board-specific overlay CMake file.
# This keeps the root CMakeLists.txt stable while allowing per-board tweaks.

# Legacy mapping for older flags/values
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

# Map to overlay path
if(ESC_BOARD STREQUAL "remora_v10")
    set(_BOARD_OVERLAY "${CMAKE_SOURCE_DIR}/boards/remora/v10/overlay.cmake")
elseif(ESC_BOARD STREQUAL "remora_v12")
    set(_BOARD_OVERLAY "${CMAKE_SOURCE_DIR}/boards/remora/v12/overlay.cmake")
elseif(ESC_BOARD STREQUAL "remora_v20")
    set(_BOARD_OVERLAY "${CMAKE_SOURCE_DIR}/boards/remora/v20/overlay.cmake")
else()
    # Custom boards can drop overlay.cmake under boards/<vendor>/<model>/overlay.cmake
    # or point here via -DBOARD_OVERLAY=/abs/path/to/overlay.cmake
    if(DEFINED BOARD_OVERLAY)
        set(_BOARD_OVERLAY "${BOARD_OVERLAY}")
    else()
        message(FATAL_ERROR "Unknown ESC_BOARD='${ESC_BOARD}'. Provide -DBOARD_OVERLAY=<file> to your custom overlay.")
    endif()
endif()

if(NOT EXISTS "${_BOARD_OVERLAY}")
    message(FATAL_ERROR "Board overlay not found: ${_BOARD_OVERLAY}")
endif()

include("${_BOARD_OVERLAY}")
message(STATUS "[Infinity-ESC] Board overlay loaded: ${_BOARD_OVERLAY}")
