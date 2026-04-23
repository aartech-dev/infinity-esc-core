# Motor pipeline input selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/input/CMakeLists.txt v6]

add_library(inf_esc_core_motor_input_obj OBJECT)

target_include_directories(inf_esc_core_motor_input_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Override mode (engine-agnostic):
# When ON, Core will not select any motor input TU here.
# An external repo (or higher-level build) must link exactly one TU that exports
# the unified motor input C symbols required by api_input.hpp.
option(INF_ESC_CORE_MOTOR_INPUT_OVERRIDE "Override Core motor input selection" OFF)

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_motor_input_obj
# and then set INF_ESC_CORE_MOTOR_INPUT_SELECTED=ON (PARENT_SCOPE).
#
# This enables adding new variants (e.g. DShot1200) without modifying Core.
set(INF_ESC_CORE_MOTOR_INPUT_SELECTED OFF)

if (COMMAND inf_esc_extend_motor_input_selection)
    inf_esc_extend_motor_input_selection(inf_esc_core_motor_input_obj)
endif ()

if (INF_ESC_CORE_MOTOR_INPUT_OVERRIDE)
    inf_esc_core_require_extension_selection(
        inf_esc_extend_motor_input_selection
        INF_ESC_CORE_MOTOR_INPUT_SELECTED
        "motor input backend"
    )
endif ()

# If override is enabled, Core intentionally selects nothing here.
# Selection responsibility moves to the external build (fail-fast at link time if missing).
if (NOT INF_ESC_CORE_MOTOR_INPUT_OVERRIDE)

    if (NOT INF_ESC_CORE_MOTOR_INPUT_SELECTED)

        if (INF_ESC_CORE_INPUT_BACKEND STREQUAL "dshot")

            if (INF_ESC_CORE_DSHOT_RATE STREQUAL "600")
                target_sources(inf_esc_core_motor_input_obj PRIVATE
                        input_dshot_rate600.cpp
                )
            elseif (INF_ESC_CORE_DSHOT_RATE STREQUAL "300")
                target_sources(inf_esc_core_motor_input_obj PRIVATE
                        input_dshot_rate300.cpp
                )
            elseif (INF_ESC_CORE_DSHOT_RATE STREQUAL "150")
                target_sources(inf_esc_core_motor_input_obj PRIVATE
                        input_dshot_rate150.cpp
                )
            else ()
                message(FATAL_ERROR "Unsupported INF_ESC_CORE_DSHOT_RATE for dshot backend: ${INF_ESC_CORE_DSHOT_RATE} (allowed: 150, 300, 600)")
            endif ()

        elseif (INF_ESC_CORE_INPUT_BACKEND STREQUAL "host_stub")
            target_sources(inf_esc_core_motor_input_obj PRIVATE
                    input_host_stub.cpp
            )

        elseif (INF_ESC_CORE_INPUT_BACKEND STREQUAL "pwm")
            target_sources(inf_esc_core_motor_input_obj PRIVATE
                    input_pwm.cpp
            )

        elseif (INF_ESC_CORE_INPUT_BACKEND STREQUAL "can")
            target_sources(inf_esc_core_motor_input_obj PRIVATE
                    input_can.cpp
            )

        else ()
            message(FATAL_ERROR "Unsupported INF_ESC_CORE_INPUT_BACKEND: ${INF_ESC_CORE_INPUT_BACKEND} (allowed: dshot, pwm, can, host_stub)")
        endif ()

    endif ()

endif ()

# Safety check: if override is OFF, exactly one TU must be selected.
# If override is ON, we allow zero sources here because selection is external.
if (NOT INF_ESC_CORE_MOTOR_INPUT_OVERRIDE)
    get_target_property(_inf_esc_motor_input_sources inf_esc_core_motor_input_obj SOURCES)
    if (NOT _inf_esc_motor_input_sources)
        message(FATAL_ERROR "No motor input backend TU was selected for inf_esc_core_motor_input_obj.")
    endif ()
    list(LENGTH _inf_esc_motor_input_sources _inf_esc_motor_input_sources_len)
    if (_inf_esc_motor_input_sources_len GREATER 1)
        message(FATAL_ERROR "Multiple motor input backend TUs selected for inf_esc_core_motor_input_obj: ${_inf_esc_motor_input_sources}")
    endif ()
    unset(_inf_esc_motor_input_sources)
    unset(_inf_esc_motor_input_sources_len)
endif ()
