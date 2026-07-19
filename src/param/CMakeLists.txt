# Transport-agnostic parameter channel TU (OBJECT library).
# All comments are in English (per project rules).
#
# Serves the descriptor self-report and the read/write/commit verbs for
# whichever image links it. Dependency-light so the boot unit can link it
# standalone. The parameters themselves come from a provider through the
# weak inf_esc_core_param_provider_* hooks; a build with no provider gets
# the weak defaults and reports an empty table.
#
# [placeholder-version: src/param/CMakeLists.txt v1]

add_library(inf_esc_core_param_obj OBJECT)

target_include_directories(inf_esc_core_param_obj
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_param_obj PRIVATE
    param_channel.cpp
    param_store.cpp
)
