# Inner loop composition (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/CMakeLists.txt v7]

add_library(inf_esc_core_inner_loop_obj OBJECT)

target_include_directories(inf_esc_core_inner_loop_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_inner_loop_obj PRIVATE
        inner_orchestrator.cpp
)

if (INF_ESC_CORE_OUTER_WATCHDOG)
    target_compile_definitions(inf_esc_core_inner_loop_obj PRIVATE
            INF_ESC_CORE_ENABLE_OUTER_WATCHDOG=1
            INF_ESC_CORE_OUTER_WATCHDOG_MAX_EVENTS=${INF_ESC_CORE_OUTER_WATCHDOG_MAX_EVENTS}
    )
else ()
    target_compile_definitions(inf_esc_core_inner_loop_obj PRIVATE
            INF_ESC_CORE_ENABLE_OUTER_WATCHDOG=0
    )
endif ()

if (INF_ESC_CORE_MOTOR_TRACE)
    target_compile_definitions(inf_esc_core_inner_loop_obj PRIVATE
            INF_ESC_CORE_ENABLE_MOTOR_TRACE=1
    )
else ()
    target_compile_definitions(inf_esc_core_inner_loop_obj PRIVATE
            INF_ESC_CORE_ENABLE_MOTOR_TRACE=0
    )
endif ()

# Safety wiring flags (resolved by INF_ESC_CORE_SAFETY_PROFILE at the
# project root — see Coren root CMakeLists.txt). Local task here is only
# to propagate the resolved values into the inner-loop object's compile
# definitions so inner_orchestrator.cpp can see them.
if (INF_ESC_CORE_ENABLE_SAFETY)
    target_compile_definitions(inf_esc_core_inner_loop_obj PRIVATE
            INF_ESC_CORE_ENABLE_SAFETY=1)
else ()
    target_compile_definitions(inf_esc_core_inner_loop_obj PRIVATE
            INF_ESC_CORE_ENABLE_SAFETY=0)
endif ()

if (INF_ESC_CORE_ENABLE_SAFETY_DETECTORS)
    target_compile_definitions(inf_esc_core_inner_loop_obj PRIVATE
            INF_ESC_CORE_ENABLE_SAFETY_DETECTORS=1)
else ()
    target_compile_definitions(inf_esc_core_inner_loop_obj PRIVATE
            INF_ESC_CORE_ENABLE_SAFETY_DETECTORS=0)
endif ()

# Optional extension hook for external repos.
# If provided, it may add extra inner loop sources and compile definitions.
if (COMMAND inf_esc_extend_inner_loop_selection)
    inf_esc_extend_inner_loop_selection(inf_esc_core_inner_loop_obj)
endif ()
