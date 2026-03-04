# Motor control selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/control/CMakeLists.txt v1]

add_library(inf_esc_core_motor_control_obj OBJECT)

target_include_directories(inf_esc_core_motor_control_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Optional extension hook for external repos.
# If provided, it must add Engine-owned control TUs into inf_esc_core_motor_control_obj
# and set INF_ESC_CORE_MOTOR_CONTROL_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_MOTOR_CONTROL_SELECTED OFF)

if (COMMAND inf_esc_extend_motor_control_selection)
    inf_esc_extend_motor_control_selection(inf_esc_core_motor_control_obj)
endif ()

# Core fallback: keep ABI linkable when Engine control hook is not loaded.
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
