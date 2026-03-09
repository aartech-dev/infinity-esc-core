# Motor pipeline composition.
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/CMakeLists.txt v10]

# Orchestrator TU (OBJECT library).
add_library(inf_esc_core_motor_pipeline_obj OBJECT
        motor_pipeline.cpp
        ../common/pipeline_config_manager.cpp
)

target_include_directories(inf_esc_core_motor_pipeline_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

if (INF_ESC_CORE_MOTOR_TRACE)
    target_compile_definitions(inf_esc_core_motor_pipeline_obj PRIVATE
            INF_ESC_CORE_ENABLE_MOTOR_TRACE=1
    )
else ()
    target_compile_definitions(inf_esc_core_motor_pipeline_obj PRIVATE
            INF_ESC_CORE_ENABLE_MOTOR_TRACE=0
    )
endif ()

# Sub-modules (OBJECT libraries selected by their own CMake one-of logic).
add_subdirectory(input)
add_subdirectory(sensors)
add_subdirectory(commutation)
add_subdirectory(control)
add_subdirectory(modulation)
add_subdirectory(apply_actuation)
add_subdirectory(startup)
if (INF_ESC_CORE_MOTOR_TRACE)
    add_subdirectory(trace)
endif ()

# Composition target: consumers link to this to pull in the full motor pipeline set.
add_library(inf_esc_core_motor_pipeline INTERFACE)

target_include_directories(inf_esc_core_motor_pipeline
        INTERFACE
        ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(inf_esc_core_motor_pipeline
        INTERFACE
        inf_esc_core_motor_pipeline_obj
        inf_esc_core_motor_input_obj
        inf_esc_core_motor_sensors_obj
        inf_esc_core_motor_scheme_obj
        inf_esc_core_motor_control_obj
        inf_esc_core_motor_modulation_obj
        inf_esc_core_motor_apply_actuation_obj
        inf_esc_core_motor_startup_obj
)
