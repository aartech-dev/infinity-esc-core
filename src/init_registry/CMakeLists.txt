# Init-registry iterator. Always part of the Core library —
# no opt-in flag, no backend selection. Backends register
# themselves into the inf_esc_init_list section via the macro
# in <inf_esc_core/init_registry/api_init_registry.hpp>.
#
# [placeholder-version: src/init_registry/CMakeLists.txt v1]

target_sources(inf_esc_core PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/init_registry.cpp
)
