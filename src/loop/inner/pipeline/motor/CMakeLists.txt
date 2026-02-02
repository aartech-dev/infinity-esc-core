# Motor pipeline composition.
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/motor/CMakeLists.txt v2]

add_library(inf_esc_core_motor_pipeline INTERFACE)

# Propagate include/ to any consumer touching motor pipeline headers.
target_include_directories(inf_esc_core_motor_pipeline
        INTERFACE
        ${PROJECT_SOURCE_DIR}/include
)

add_subdirectory(input)
add_subdirectory(scheme)
