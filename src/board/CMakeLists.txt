# Board backend selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/board/CMakeLists.txt v3]

add_library(inf_esc_core_board_obj OBJECT)

target_include_directories(inf_esc_core_board_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Override mode: Core does not select any backend TU.
option(INF_ESC_CORE_BOARD_OVERRIDE "Override Core board backend selection" OFF)

# Optional board repo entrypoint.
set(INF_ESC_CORE_BOARD_SELECTED OFF)
if (DEFINED INF_ESC_CORE_BOARD_ENTRY AND NOT INF_ESC_CORE_BOARD_ENTRY STREQUAL "")
    if (NOT EXISTS "${INF_ESC_CORE_BOARD_ENTRY}")
        message(FATAL_ERROR "INF_ESC_CORE_BOARD_ENTRY not found: ${INF_ESC_CORE_BOARD_ENTRY}")
    endif ()
    include("${INF_ESC_CORE_BOARD_ENTRY}")
endif ()

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_board_obj
# and then set INF_ESC_CORE_BOARD_SELECTED=ON.
if (COMMAND inf_esc_extend_board_selection AND NOT INF_ESC_CORE_BOARD_SELECTED)
    inf_esc_extend_board_selection(inf_esc_core_board_obj)
endif ()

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
    message(FATAL_ERROR "INF_ESC_CORE_BOARD_ENTRY was provided but no board backend TU selected. The entrypoint must add a TU and set INF_ESC_CORE_BOARD_SELECTED=ON or enable INF_ESC_CORE_BOARD_OVERRIDE.")
endif ()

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
# - default Core-owned board backend selection must resolve to exactly one TU
# - external board-entrypoint selection may contribute multiple board-owned TUs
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
