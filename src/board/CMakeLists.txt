# Board backend selection (OBJECT library).
# All comments are in English (per project rules).
#
# Three-way selection model (priority order, first match wins):
#  1. INF_ESC_CORE_BOARD_OVERRIDE=ON
#       Core selects nothing; the higher-level build is fully responsible
#       for linking exactly one board backend TU that exports the unified
#       inf_esc_core_hal_board_* C symbols required by board_api.hpp.
#  2. INF_ESC_CORE_BOARD_ENTRY=<path/to/file.cmake>
#       Path to an external board repo's CMake entrypoint. The entrypoint
#       is included verbatim and must:
#         - register an extension hook named inf_esc_extend_board_selection
#           that adds the board's own TUs into inf_esc_core_board_obj, AND
#         - set INF_ESC_CORE_BOARD_SELECTED=ON
#       This path lets a board repo ship multiple TUs (driver + identity
#       provider + variant tables) without modifying Core.
#  3. Default Core-owned backend
#       Falls back to INF_ESC_CORE_BOARD_BACKEND={platform|host_stub} and
#       links exactly one of board_backend_platform.cpp /
#       board_backend_host_stub.cpp.
#
# [placeholder-version: src/board/CMakeLists.txt v4]

add_library(inf_esc_core_board_obj OBJECT)

target_include_directories(inf_esc_core_board_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# (1) Override mode:
# When ON, Core will not select any backend TU here. An external repo
# (or higher-level build) must link exactly one TU that exports the
# unified board C symbols required by board_api.hpp.
option(INF_ESC_CORE_BOARD_OVERRIDE "Override Core board backend selection" OFF)

# (2) Optional board repo entrypoint.
# Tracks whether some path above this point has already claimed the slot.
# Set by the board entrypoint or by the extension hook below.
set(INF_ESC_CORE_BOARD_SELECTED OFF)
if (DEFINED INF_ESC_CORE_BOARD_ENTRY AND NOT INF_ESC_CORE_BOARD_ENTRY STREQUAL "")
    if (NOT EXISTS "${INF_ESC_CORE_BOARD_ENTRY}")
        message(FATAL_ERROR "INF_ESC_CORE_BOARD_ENTRY not found: ${INF_ESC_CORE_BOARD_ENTRY}")
    endif ()
    include("${INF_ESC_CORE_BOARD_ENTRY}")
endif ()

# Optional extension hook for external repos.
# If provided (and the entrypoint above did not already claim the slot),
# it must select one or more TUs into inf_esc_core_board_obj and set
# INF_ESC_CORE_BOARD_SELECTED=ON.
if (COMMAND inf_esc_extend_board_selection AND NOT INF_ESC_CORE_BOARD_SELECTED)
    inf_esc_extend_board_selection(inf_esc_core_board_obj)
endif ()

# When an entrypoint was provided but override is OFF, the entrypoint MUST
# follow through and select something via the extension hook. Reject any
# half-configured external repo at configure time.
if (DEFINED INF_ESC_CORE_BOARD_ENTRY
        AND NOT INF_ESC_CORE_BOARD_ENTRY STREQUAL ""
        AND NOT INF_ESC_CORE_BOARD_OVERRIDE)
    inf_esc_core_require_extension_selection(
        inf_esc_extend_board_selection
        INF_ESC_CORE_BOARD_SELECTED
        "board backend"
    )
endif ()

if (DEFINED INF_ESC_CORE_BOARD_ENTRY
        AND NOT INF_ESC_CORE_BOARD_ENTRY STREQUAL ""
        AND NOT INF_ESC_CORE_BOARD_SELECTED
        AND NOT INF_ESC_CORE_BOARD_OVERRIDE)
    message(FATAL_ERROR
            "INF_ESC_CORE_BOARD_ENTRY was provided but no board backend TU selected. "
            "The entrypoint must add a TU and set INF_ESC_CORE_BOARD_SELECTED=ON, "
            "or INF_ESC_CORE_BOARD_OVERRIDE must be enabled.")
endif ()

# (3) Default Core-owned backend.
# Reached only when no override is requested AND no entrypoint already
# claimed the slot via the extension hook above.
if (NOT INF_ESC_CORE_BOARD_OVERRIDE
        AND NOT INF_ESC_CORE_BOARD_SELECTED
        AND (NOT DEFINED INF_ESC_CORE_BOARD_ENTRY OR INF_ESC_CORE_BOARD_ENTRY STREQUAL ""))

    if (INF_ESC_CORE_BOARD_BACKEND STREQUAL "platform")
        target_sources(inf_esc_core_board_obj PRIVATE
                board_backend_platform.cpp
        )
    elseif (INF_ESC_CORE_BOARD_BACKEND STREQUAL "host_stub")
        target_sources(inf_esc_core_board_obj PRIVATE
                board_backend_host_stub.cpp
        )
    else ()
        message(FATAL_ERROR "Unsupported INF_ESC_CORE_BOARD_BACKEND: ${INF_ESC_CORE_BOARD_BACKEND} (allowed: platform, host_stub)")
    endif ()

endif ()

# Safety check:
# - In Core-default mode (no entrypoint, no extension hook claim), exactly
#   one backend TU must be present.
# - When an entrypoint or extension hook claimed the slot, multiple
#   board-owned TUs are allowed (the external repo may ship driver +
#   identity provider + variant tables together).
# - In override mode, the inf_esc_core_board_obj target may legitimately
#   stay empty here because the symbols come from outside this CMake.
if (NOT INF_ESC_CORE_BOARD_OVERRIDE)
    get_target_property(_inf_esc_board_sources inf_esc_core_board_obj SOURCES)
    if (NOT _inf_esc_board_sources)
        message(FATAL_ERROR "No board backend TU was selected for inf_esc_core_board_obj.")
    endif ()
    if (NOT INF_ESC_CORE_BOARD_SELECTED
            AND (NOT DEFINED INF_ESC_CORE_BOARD_ENTRY OR INF_ESC_CORE_BOARD_ENTRY STREQUAL ""))
        list(LENGTH _inf_esc_board_sources _inf_esc_board_sources_len)
        if (_inf_esc_board_sources_len GREATER 1)
            message(FATAL_ERROR "Multiple board backend TUs selected for inf_esc_core_board_obj: ${_inf_esc_board_sources}")
        endif ()
        unset(_inf_esc_board_sources_len)
    endif ()
    unset(_inf_esc_board_sources)
endif ()
