# Motor control selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/control/CMakeLists.txt v2]

add_library(inf_esc_core_motor_control_obj OBJECT)

target_include_directories(inf_esc_core_motor_control_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

option(INF_ESC_CORE_REQUIRE_ENGINE_MOTOR_CONTROL
        "Fail configure if an external motor control hook is not selected."
        OFF)

# Optional extension hook for external repos.
# If provided, it must add external control TUs into inf_esc_core_motor_control_obj
# and set INF_ESC_CORE_MOTOR_CONTROL_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_MOTOR_CONTROL_SELECTED OFF)

if (COMMAND inf_esc_extend_motor_control_selection)
    inf_esc_extend_motor_control_selection(inf_esc_core_motor_control_obj)
endif ()

if (INF_ESC_CORE_REQUIRE_ENGINE_MOTOR_CONTROL AND NOT INF_ESC_CORE_MOTOR_CONTROL_SELECTED)
    message(FATAL_ERROR
            "INF_ESC_CORE_REQUIRE_ENGINE_MOTOR_CONTROL=ON but no external motor control hook was selected.")
endif ()

# Core fallback: keep ABI linkable when no external control hook is loaded.
if (NOT INF_ESC_CORE_MOTOR_CONTROL_SELECTED)
    target_sources(inf_esc_core_motor_control_obj PRIVATE
            control_stub.cpp
    )
endif ()

get_target_property(_inf_esc_motor_control_sources inf_esc_core_motor_control_obj SOURCES)
if (NOT _inf_esc_motor_control_sources)
    message(FATAL_ERROR "No motor control TU was selected for inf_esc_core_motor_control_obj.")
endif ()
unset(_inf_esc_motor_control_sources)
