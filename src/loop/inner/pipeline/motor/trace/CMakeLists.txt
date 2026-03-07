# Motor determinism trace sink selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/trace/CMakeLists.txt v2]

add_library(inf_esc_core_motor_trace_obj OBJECT)

target_include_directories(inf_esc_core_motor_trace_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_motor_trace_obj PRIVATE
        motor_trace.cpp
)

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
