# Motor modulation (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/modulation/CMakeLists.txt v1]

add_library(inf_esc_core_motor_modulation_obj OBJECT)

target_include_directories(inf_esc_core_motor_modulation_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_motor_modulation_obj PRIVATE
        modulation_pwm.cpp
)
