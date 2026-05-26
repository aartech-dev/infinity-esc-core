# Watchdog selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/outer/watchdog/CMakeLists.txt v5]

add_library(inf_esc_core_watchdog_obj OBJECT)

target_include_directories(inf_esc_core_watchdog_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Always include watchdog loop, capture ring, validation adapter, and
# the board-identity publisher (Task #35 — keeps the board identity
# bridge live in the firmware ELF by publishing a BoardIdentityDigest
# UnifiedState record at boot).
target_sources(inf_esc_core_watchdog_obj PRIVATE
        watchdog_loop.cpp
        watchdog_capture.cpp
        watchdog_validation.cpp
        board_identity_publisher.cpp
)

if (CMAKE_CONFIGURATION_TYPES)
    set(_inf_esc_validation_build_profile "MultiConfig")
elseif (CMAKE_BUILD_TYPE)
    set(_inf_esc_validation_build_profile "${CMAKE_BUILD_TYPE}")
else ()
    set(_inf_esc_validation_build_profile "Unknown")
endif ()

if (INF_ESC_CORE_WATCHDOG_SINK STREQUAL "capture")
    set(_inf_esc_watchdog_capture_active 1)
else ()
    set(_inf_esc_watchdog_capture_active 0)
endif ()

target_compile_definitions(inf_esc_core_watchdog_obj PRIVATE
        INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY=${INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY}
        INF_ESC_CORE_VALIDATION_BUILD_PROFILE_NAME="${_inf_esc_validation_build_profile}"
        INF_ESC_CORE_WATCHDOG_CAPTURE_ACTIVE=${_inf_esc_watchdog_capture_active}
)

# Task #35 / #37: board_identity_publisher.cpp is its own .o inside
# the inf_esc_core_watchdog_obj aggregation. The TU only registers a
# v2 init entry — no other symbol is referenced from the orchestrator,
# so ld would leave the .o in libinf_esc_core.a without pulling it,
# and the board-identity bridge would gc-section away again.
#
# The fix is per-target, NOT lib-level: each board's APPLICATION
# firmware target ADDs `-Wl,-u,_inf_esc_init_entry_v2_board_identity_publisher_core`
# to its own link options. Bootloader targets DO NOT add it — they
# don't need the publisher (EBOOT image budget is 8 KiB; pulling the
# publisher and the bridge it pulls would blow the slot).
#
# See per-board examples/firmware/CMakeLists.txt for the application
# of `-Wl,-u,_inf_esc_init_entry_v2_board_identity_publisher_core`
# behind a role != "bootloader" gate.

# Override mode:
# When ON, Core will not select any sink TU here. An external repo (or
# higher-level build) must link exactly one sink TU that exports the
# unified watchdog sink C symbols required by api_watchdog.hpp.
option(INF_ESC_CORE_WATCHDOG_SINK_OVERRIDE "Override Core watchdog sink selection" OFF)

# Optional extension hook for external repos.
# If provided, it must select exactly one sink TU into inf_esc_core_watchdog_obj
# and then set INF_ESC_CORE_WATCHDOG_SINK_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_WATCHDOG_SINK_SELECTED OFF)

if (COMMAND inf_esc_extend_watchdog_sink_selection)
    inf_esc_extend_watchdog_sink_selection(inf_esc_core_watchdog_obj)
endif ()

if (INF_ESC_CORE_WATCHDOG_SINK_OVERRIDE)
    inf_esc_core_require_extension_selection(
        inf_esc_extend_watchdog_sink_selection
        INF_ESC_CORE_WATCHDOG_SINK_SELECTED
        "watchdog sink"
    )
endif ()

unset(_inf_esc_validation_build_profile)
unset(_inf_esc_watchdog_capture_active)

if (NOT INF_ESC_CORE_WATCHDOG_SINK_OVERRIDE)

    if (NOT INF_ESC_CORE_WATCHDOG_SINK_SELECTED)
        if (INF_ESC_CORE_WATCHDOG_SINK STREQUAL "local")
            target_sources(inf_esc_core_watchdog_obj PRIVATE
                    watchdog_sink_local.cpp
            )
        elseif (INF_ESC_CORE_WATCHDOG_SINK STREQUAL "null")
            target_sources(inf_esc_core_watchdog_obj PRIVATE
                    watchdog_sink_null.cpp
            )
        elseif (INF_ESC_CORE_WATCHDOG_SINK STREQUAL "capture")
            target_sources(inf_esc_core_watchdog_obj PRIVATE
                    watchdog_sink_capture.cpp
            )
        else ()
            message(FATAL_ERROR "Unsupported INF_ESC_CORE_WATCHDOG_SINK: ${INF_ESC_CORE_WATCHDOG_SINK} (allowed: local, null, capture)")
        endif ()
    endif ()

endif ()

# Safety check: if override is OFF, exactly one sink TU must be selected (plus watchdog_loop.cpp).
# If override is ON, we allow only watchdog_loop.cpp here and expect sink symbols externally.
if (NOT INF_ESC_CORE_WATCHDOG_SINK_OVERRIDE)
    get_target_property(_inf_esc_watchdog_sources inf_esc_core_watchdog_obj SOURCES)
    if (NOT _inf_esc_watchdog_sources)
        message(FATAL_ERROR "No watchdog sources found for inf_esc_core_watchdog_obj.")
    endif ()

    # Count sink candidates by filename convention.
    set(_inf_esc_watchdog_sink_count 0)
    foreach(_src IN LISTS _inf_esc_watchdog_sources)
        if (_src MATCHES "watchdog_sink_.*\\.cpp$")
            math(EXPR _inf_esc_watchdog_sink_count "${_inf_esc_watchdog_sink_count}+1")
        endif ()
    endforeach ()

    if (_inf_esc_watchdog_sink_count LESS 1)
        message(FATAL_ERROR "No watchdog sink TU was selected for inf_esc_core_watchdog_obj.")
    endif ()
    if (_inf_esc_watchdog_sink_count GREATER 1)
        message(FATAL_ERROR "Multiple watchdog sink TUs selected for inf_esc_core_watchdog_obj: ${_inf_esc_watchdog_sources}")
    endif ()

    unset(_inf_esc_watchdog_sources)
    unset(_inf_esc_watchdog_sink_count)
endif ()
