# Watchdog selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/outer/watchdog/CMakeLists.txt v3]

add_library(inf_esc_core_watchdog_obj OBJECT)

target_include_directories(inf_esc_core_watchdog_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Always include watchdog loop engine.
target_sources(inf_esc_core_watchdog_obj PRIVATE
        watchdog_loop.cpp
)

# Override mode (engine-agnostic):
# When ON, Core will not select any sink TU here.
# An external repo (or higher-level build) must link exactly one sink TU that exports
# the unified watchdog sink C symbols required by api_watchdog.hpp.
option(INF_ESC_CORE_WATCHDOG_SINK_OVERRIDE "Override Core watchdog sink selection" OFF)

# Optional extension hook for external repos.
# If provided, it must select exactly one sink TU into inf_esc_core_watchdog_obj
# and then set INF_ESC_CORE_WATCHDOG_SINK_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_WATCHDOG_SINK_SELECTED OFF)

if (COMMAND inf_esc_extend_watchdog_sink_selection)
    inf_esc_extend_watchdog_sink_selection(inf_esc_core_watchdog_obj)
endif ()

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
        else ()
            message(FATAL_ERROR "Unsupported INF_ESC_CORE_WATCHDOG_SINK: ${INF_ESC_CORE_WATCHDOG_SINK} (allowed: local, null)")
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
