# Motor startup selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/startup/CMakeLists.txt v2]

add_library(inf_esc_core_motor_startup_obj OBJECT)

target_include_directories(inf_esc_core_motor_startup_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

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
