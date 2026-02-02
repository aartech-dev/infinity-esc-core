# Motor pipeline scheme selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/scheme/CMakeLists.txt v2]

add_library(inf_esc_core_motor_scheme_obj OBJECT)

# Keep include visibility minimal: motor scheme should only see public headers.
target_include_directories(inf_esc_core_motor_scheme_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_motor_scheme_obj
# and then set INF_ESC_MOTOR_SCHEME_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_MOTOR_SCHEME_SELECTED OFF)

if (COMMAND inf_esc_extend_motor_scheme_selection)
    inf_esc_extend_motor_scheme_selection(inf_esc_core_motor_scheme_obj)
endif ()

if (NOT INF_ESC_MOTOR_SCHEME_SELECTED)

    if (INF_ESC_MOTOR_SCHEME STREQUAL "6step")
        target_sources(inf_esc_core_motor_scheme_obj PRIVATE
                motor_scheme_6step.cpp
        )
    else ()
        message(FATAL_ERROR "Unsupported INF_ESC_MOTOR_SCHEME in Core: ${INF_ESC_MOTOR_SCHEME} (allowed: 6step)")
    endif ()

endif ()

# Safety check: extension hook must select exactly one TU.
get_target_property(_inf_esc_motor_scheme_sources inf_esc_core_motor_scheme_obj SOURCES)
if (NOT _inf_esc_motor_scheme_sources)
    message(FATAL_ERROR "No motor scheme TU was selected for inf_esc_core_motor_scheme_obj.")
endif ()
list(LENGTH _inf_esc_motor_scheme_sources _inf_esc_motor_scheme_sources_len)
if (_inf_esc_motor_scheme_sources_len GREATER 1)
    message(FATAL_ERROR "Multiple motor scheme TUs selected for inf_esc_core_motor_scheme_obj: ${_inf_esc_motor_scheme_sources}")
endif ()
unset(_inf_esc_motor_scheme_sources)
unset(_inf_esc_motor_scheme_sources_len)
