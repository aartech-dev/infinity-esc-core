# Motor pipeline sensors selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/sensors/CMakeLists.txt v4]

add_library(inf_esc_core_motor_sensors_obj OBJECT)

target_include_directories(inf_esc_core_motor_sensors_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Override mode (engine-agnostic):
# When ON, Core will not select any sensors TU here.
# An external repo (or higher-level build) must link exactly one TU that exports
# the unified motor sensors C symbols required by api_sensors.hpp.
option(INF_ESC_CORE_MOTOR_SENSORS_OVERRIDE "Override Core motor sensors selection" OFF)

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_motor_sensors_obj
# and then set INF_ESC_CORE_MOTOR_SENSORS_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_MOTOR_SENSORS_SELECTED OFF)

if (COMMAND inf_esc_extend_motor_sensors_selection)
    inf_esc_extend_motor_sensors_selection(inf_esc_core_motor_sensors_obj)
endif ()

if (INF_ESC_CORE_MOTOR_SENSORS_OVERRIDE)
    inf_esc_core_require_extension_selection(
        inf_esc_extend_motor_sensors_selection
        INF_ESC_CORE_MOTOR_SENSORS_SELECTED
        "motor sensor backend"
    )
endif ()

if (NOT INF_ESC_CORE_MOTOR_SENSORS_OVERRIDE)

    if (NOT INF_ESC_CORE_MOTOR_SENSORS_SELECTED)
        if (INF_ESC_CORE_SENSORS_BACKEND STREQUAL "hall")
            target_sources(inf_esc_core_motor_sensors_obj PRIVATE
                    sensors_hall.cpp
            )
        elseif (INF_ESC_CORE_SENSORS_BACKEND STREQUAL "observer")
            target_sources(inf_esc_core_motor_sensors_obj PRIVATE
                    sensors_observer.cpp
            )
        elseif (INF_ESC_CORE_SENSORS_BACKEND STREQUAL "observer_libm")
            target_sources(inf_esc_core_motor_sensors_obj PRIVATE
                    sensors_observer.cpp
            )
        elseif (INF_ESC_CORE_SENSORS_BACKEND STREQUAL "observer_stub")
            target_sources(inf_esc_core_motor_sensors_obj PRIVATE
                    sensors_observer_stub.cpp
            )
        else ()
            message(FATAL_ERROR "Unsupported INF_ESC_CORE_SENSORS_BACKEND: ${INF_ESC_CORE_SENSORS_BACKEND} (allowed: hall, observer, observer_libm, observer_stub)")
        endif ()
    endif ()

endif ()

# Safety check: if override is OFF, exactly one TU must be selected.
# If override is ON, we allow zero sources here because selection is external.
if (NOT INF_ESC_CORE_MOTOR_SENSORS_OVERRIDE)
    get_target_property(_inf_esc_motor_sensors_sources inf_esc_core_motor_sensors_obj SOURCES)
    if (NOT _inf_esc_motor_sensors_sources)
        message(FATAL_ERROR "No motor sensors backend TU was selected for inf_esc_core_motor_sensors_obj.")
    endif ()
    list(LENGTH _inf_esc_motor_sensors_sources _inf_esc_motor_sensors_sources_len)
    if (_inf_esc_motor_sensors_sources_len GREATER 1)
        message(FATAL_ERROR "Multiple motor sensors backend TUs selected for inf_esc_core_motor_sensors_obj: ${_inf_esc_motor_sensors_sources}")
    endif ()
    unset(_inf_esc_motor_sensors_sources)
    unset(_inf_esc_motor_sensors_sources_len)
endif ()
