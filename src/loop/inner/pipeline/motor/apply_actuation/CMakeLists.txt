# Motor apply-actuation selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/apply_actuation/CMakeLists.txt v1]

add_library(inf_esc_core_motor_apply_actuation_obj OBJECT)

target_include_directories(inf_esc_core_motor_apply_actuation_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_motor_apply_actuation_obj
# and then set INF_ESC_CORE_MOTOR_APPLY_ACTUATION_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_MOTOR_APPLY_ACTUATION_SELECTED OFF)

if (COMMAND inf_esc_extend_motor_apply_actuation_selection)
    inf_esc_extend_motor_apply_actuation_selection(inf_esc_core_motor_apply_actuation_obj)
endif ()

if (NOT INF_ESC_CORE_MOTOR_APPLY_ACTUATION_SELECTED)
    if (INFINITY_BUILD_MCU)
        target_sources(inf_esc_core_motor_apply_actuation_obj PRIVATE
                apply_actuation_platform.cpp
        )
    else ()
        target_sources(inf_esc_core_motor_apply_actuation_obj PRIVATE
                apply_actuation_host_stub.cpp
        )
    endif ()
endif ()

get_target_property(_inf_esc_motor_apply_actuation_sources inf_esc_core_motor_apply_actuation_obj SOURCES)
if (NOT _inf_esc_motor_apply_actuation_sources)
    message(FATAL_ERROR
            "No apply-actuation backend TU was selected for inf_esc_core_motor_apply_actuation_obj.")
endif ()
list(LENGTH _inf_esc_motor_apply_actuation_sources _inf_esc_motor_apply_actuation_sources_len)
if (_inf_esc_motor_apply_actuation_sources_len GREATER 1)
    message(FATAL_ERROR
            "Multiple apply-actuation backend TUs selected for inf_esc_core_motor_apply_actuation_obj: "
            "${_inf_esc_motor_apply_actuation_sources}")
endif ()
unset(_inf_esc_motor_apply_actuation_sources)
unset(_inf_esc_motor_apply_actuation_sources_len)
