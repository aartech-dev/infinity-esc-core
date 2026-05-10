# Motor determinism trace sink selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/trace/CMakeLists.txt v3]

add_library(inf_esc_core_motor_trace_obj OBJECT)

target_include_directories(inf_esc_core_motor_trace_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_motor_trace_obj PRIVATE
        motor_trace.cpp
)

# Override mode:
# When ON, Core will not select any sink TU here. An external repo (or
# higher-level build) must link exactly one sink TU that exports the
# unified motor trace sink C symbols required by api_trace.hpp.
option(INF_ESC_CORE_MOTOR_TRACE_SINK_OVERRIDE "Override Core motor trace sink selection" OFF)

# Optional extension hook for external repos.
# If provided, it must select exactly one sink TU into inf_esc_core_motor_trace_obj
# and then set INF_ESC_CORE_MOTOR_TRACE_SINK_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_MOTOR_TRACE_SINK_SELECTED OFF)

if (COMMAND inf_esc_extend_motor_trace_sink_selection)
    inf_esc_extend_motor_trace_sink_selection(inf_esc_core_motor_trace_obj)
endif ()

if (INF_ESC_CORE_MOTOR_TRACE_SINK_OVERRIDE)
    inf_esc_core_require_extension_selection(
        inf_esc_extend_motor_trace_sink_selection
        INF_ESC_CORE_MOTOR_TRACE_SINK_SELECTED
        "motor trace sink"
    )
endif ()

if (NOT INF_ESC_CORE_MOTOR_TRACE_SINK_OVERRIDE)
    if (NOT INF_ESC_CORE_MOTOR_TRACE_SINK_SELECTED)
        if (INF_ESC_CORE_MOTOR_TRACE_SINK STREQUAL "local")
            target_sources(inf_esc_core_motor_trace_obj PRIVATE
                    motor_trace_sink_local.cpp
            )
        elseif (INF_ESC_CORE_MOTOR_TRACE_SINK STREQUAL "null")
            target_sources(inf_esc_core_motor_trace_obj PRIVATE
                    motor_trace_sink_null.cpp
            )
        elseif (INF_ESC_CORE_MOTOR_TRACE_SINK STREQUAL "unified_state")
            target_sources(inf_esc_core_motor_trace_obj PRIVATE
                    motor_trace_sink_unified_state.cpp
            )
        else ()
            message(FATAL_ERROR
                    "Unsupported INF_ESC_CORE_MOTOR_TRACE_SINK: ${INF_ESC_CORE_MOTOR_TRACE_SINK} "
                    "(allowed: local, null, unified_state)")
        endif ()
    endif ()
endif ()

if (NOT INF_ESC_CORE_MOTOR_TRACE_SINK_OVERRIDE)
    get_target_property(_inf_esc_motor_trace_sources inf_esc_core_motor_trace_obj SOURCES)
    if (NOT _inf_esc_motor_trace_sources)
        message(FATAL_ERROR "No motor trace sources found for inf_esc_core_motor_trace_obj.")
    endif ()

    set(_inf_esc_motor_trace_sink_count 0)
    foreach(_src IN LISTS _inf_esc_motor_trace_sources)
        if (_src MATCHES "motor_trace_sink_.*\\.cpp$")
            math(EXPR _inf_esc_motor_trace_sink_count "${_inf_esc_motor_trace_sink_count}+1")
        endif ()
    endforeach ()

    if (_inf_esc_motor_trace_sink_count LESS 1)
        message(FATAL_ERROR "No motor trace sink TU was selected for inf_esc_core_motor_trace_obj.")
    endif ()
    if (_inf_esc_motor_trace_sink_count GREATER 1)
        message(FATAL_ERROR
                "Multiple motor trace sink TUs selected for inf_esc_core_motor_trace_obj: "
                "${_inf_esc_motor_trace_sources}")
    endif ()

    unset(_inf_esc_motor_trace_sources)
    unset(_inf_esc_motor_trace_sink_count)
endif ()
