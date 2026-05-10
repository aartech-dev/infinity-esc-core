# Motor modulation (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/modulation/CMakeLists.txt v2]

add_library(inf_esc_core_motor_modulation_obj OBJECT)

target_include_directories(inf_esc_core_motor_modulation_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_motor_modulation_obj PRIVATE
        modulation_pwm.cpp
)

# When ON, drive-mode modulation preserves the ActuationFrame extension
# (blend_q15, duty_abc, and the matching flag bits) for a downstream
# commutation provider. When OFF (default, pure-Core build), drive mode
# clears the extension so apply_actuation never sees stale per-phase data.
# A higher-level build that ships an external commutation provider should
# set this option to ON before adding this subdirectory.
option(INF_ESC_CORE_MODULATION_EXTERNAL_EXTENSION
        "Preserve ActuationFrame extension in drive mode for an external commutation provider"
        OFF)

if (INF_ESC_CORE_MODULATION_EXTERNAL_EXTENSION)
    target_compile_definitions(inf_esc_core_motor_modulation_obj PRIVATE
            INF_ESC_CORE_MODULATION_EXTERNAL_EXTENSION=1)
endif ()
