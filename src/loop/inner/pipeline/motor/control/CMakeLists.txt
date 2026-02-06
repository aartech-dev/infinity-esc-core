# Motor control (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/control/CMakeLists.txt v2]

add_library(inf_esc_core_motor_control_obj OBJECT)

target_include_directories(inf_esc_core_motor_control_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_motor_control_obj PRIVATE
        brake_intent_core.cpp
        poweroff_brake_core.cpp
        torque_shape_core.cpp
)
