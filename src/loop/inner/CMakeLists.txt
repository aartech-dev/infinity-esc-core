# Inner loop composition (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/CMakeLists.txt v3]

add_library(inf_esc_core_inner_loop_obj OBJECT)

target_include_directories(inf_esc_core_inner_loop_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_inner_loop_obj PRIVATE
        inner_orchestrator.cpp
)

# Host builds must not require board/MCU repos.
# Provide a stub implementation of the board apply ABI only for host builds.
if (NOT INFINITY_BUILD_MCU)
    target_sources(inf_esc_core_inner_loop_obj PRIVATE
            board_apply_actuation_host_stub.cpp
    )
endif ()
