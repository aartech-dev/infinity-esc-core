# Observability ring TU (OBJECT library).
# All comments are in English (per project rules).
#
# Builds the unified observability ring per ADR 0008. Receives the
# active log:compile_ceiling / log:slot_size / log:ram_bytes from the
# atom-driven cmake bridge under cmake/observability_gate.cmake.
#
# [placeholder-version: src/observability/CMakeLists.txt v1]

add_library(inf_esc_core_observability_obj OBJECT)

target_include_directories(inf_esc_core_observability_obj
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_observability_obj PRIVATE
    log_ring.cpp
    inner_tick_budget_detector.cpp
    diag_event.cpp
)

# Apply the cmake bridge that maps log:* atoms to numeric defines.
include(${PROJECT_SOURCE_DIR}/cmake/observability_gate.cmake)
inf_esc_core_observability_apply(inf_esc_core_observability_obj)
