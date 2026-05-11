# Motor startup selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/startup/CMakeLists.txt v3]

add_library(inf_esc_core_motor_startup_obj OBJECT)

target_include_directories(inf_esc_core_motor_startup_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Override mode:
# When ON, Core will not select any motor startup TU here. An external repo
# (or higher-level build) must link exactly one TU that exports the unified
# motor startup C symbols required by api_startup_sensorless.hpp.
option(INF_ESC_CORE_MOTOR_STARTUP_OVERRIDE "Override Core motor startup selection" OFF)

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_motor_startup_obj
# and then set INF_ESC_CORE_MOTOR_STARTUP_SELECTED=ON (PARENT_SCOPE).
#
# This enables shipping an alternative startup strategy (e.g. sensored FOC
# alignment, hybrid encoder + BEMF, calibration-driven open-loop) without
# modifying Core. The flag-driven sensorless / stub fallback below is only
# considered when no extension claims the slot.
set(INF_ESC_CORE_MOTOR_STARTUP_SELECTED OFF)

if (COMMAND inf_esc_extend_motor_startup_selection)
    inf_esc_extend_motor_startup_selection(inf_esc_core_motor_startup_obj)
endif ()

if (INF_ESC_CORE_MOTOR_STARTUP_OVERRIDE)
    inf_esc_core_require_extension_selection(
        inf_esc_extend_motor_startup_selection
        INF_ESC_CORE_MOTOR_STARTUP_SELECTED
        "motor startup backend"
    )
endif ()

# If override is enabled, Core intentionally selects nothing here.
# Selection responsibility moves to the external build (fail-fast at link time if missing).
if (NOT INF_ESC_CORE_MOTOR_STARTUP_OVERRIDE)

    if (NOT INF_ESC_CORE_MOTOR_STARTUP_SELECTED)

        # Built-in feature flag (declared as an option in esc.core/CMakeLists.txt).
        # ON  -> sensorless startup TU
        # OFF -> bare baseline stub TU
        if (INF_ESC_CORE_STARTUP_SENSORLESS)
            target_sources(inf_esc_core_motor_startup_obj PRIVATE
                    sensorless/startup_sensorless.cpp
            )
            target_compile_definitions(inf_esc_core_motor_startup_obj PRIVATE INF_ESC_CORE_STARTUP_SENSORLESS=1)
        else ()
            target_sources(inf_esc_core_motor_startup_obj PRIVATE
                    stub/startup_stub.cpp
            )
        endif ()

    endif ()

endif ()

# Safety check: if override is OFF, exactly one TU must be selected.
# If override is ON, we allow zero sources here because selection is external.
if (NOT INF_ESC_CORE_MOTOR_STARTUP_OVERRIDE)
    get_target_property(_inf_esc_motor_startup_sources inf_esc_core_motor_startup_obj SOURCES)
    if (NOT _inf_esc_motor_startup_sources)
        message(FATAL_ERROR "No motor startup TU was selected for inf_esc_core_motor_startup_obj.")
    endif ()
    list(LENGTH _inf_esc_motor_startup_sources _inf_esc_motor_startup_sources_len)
    if (_inf_esc_motor_startup_sources_len GREATER 1)
        message(FATAL_ERROR "Multiple motor startup TUs selected for inf_esc_core_motor_startup_obj: ${_inf_esc_motor_startup_sources}")
    endif ()
    unset(_inf_esc_motor_startup_sources)
    unset(_inf_esc_motor_startup_sources_len)
endif ()
