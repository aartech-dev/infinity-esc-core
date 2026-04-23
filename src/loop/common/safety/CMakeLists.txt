# Safety selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/common/safety/CMakeLists.txt v4]

add_library(inf_esc_core_safety_obj OBJECT)

target_include_directories(inf_esc_core_safety_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Safety detectors are shared utility logic and always compiled with safety object.
target_sources(inf_esc_core_safety_obj PRIVATE
        safety_detectors.cpp
)

# Override mode (engine-agnostic):
# When ON, Core will not select any safety TU here.
# An external repo (or higher-level build) must link exactly one TU that exports
# the unified safety C symbols required by api_safety.hpp.
option(INF_ESC_CORE_SAFETY_OVERRIDE "Override Core safety selection" OFF)

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_safety_obj
# and then set INF_ESC_CORE_SAFETY_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_SAFETY_SELECTED OFF)

if (COMMAND inf_esc_extend_safety_selection)
    inf_esc_extend_safety_selection(inf_esc_core_safety_obj)
endif ()

if (INF_ESC_CORE_SAFETY_OVERRIDE)
    inf_esc_core_require_extension_selection(
        inf_esc_extend_safety_selection
        INF_ESC_CORE_SAFETY_SELECTED
        "safety backend"
    )
endif ()

if (NOT INF_ESC_CORE_SAFETY_OVERRIDE)

    if (NOT INF_ESC_CORE_SAFETY_SELECTED)
        if (INF_ESC_CORE_SAFETY_BACKEND STREQUAL "enabled")
            target_sources(inf_esc_core_safety_obj PRIVATE
                    safety_events_enabled.cpp
            )
        elseif (INF_ESC_CORE_SAFETY_BACKEND STREQUAL "noop")
            target_sources(inf_esc_core_safety_obj PRIVATE
                    safety_events_noop.cpp
            )
        else ()
            message(FATAL_ERROR "Unsupported INF_ESC_CORE_SAFETY_BACKEND: ${INF_ESC_CORE_SAFETY_BACKEND} (allowed: enabled, noop)")
        endif ()
    endif ()

endif ()

# Safety check: if override is OFF, exactly one TU must be selected.
# If override is ON, we allow zero sources here because selection is external.
if (NOT INF_ESC_CORE_SAFETY_OVERRIDE)
    get_target_property(_inf_esc_safety_sources inf_esc_core_safety_obj SOURCES)
    if (NOT _inf_esc_safety_sources)
        message(FATAL_ERROR "No safety TU was selected for inf_esc_core_safety_obj.")
    endif ()

    # Count only backend selection TUs; shared helpers (for example safety_detectors.cpp)
    # are allowed in addition to one backend TU.
    set(_inf_esc_safety_backend_count 0)
    foreach(_src IN LISTS _inf_esc_safety_sources)
        if (_src MATCHES "safety_events_.*\\.cpp$")
            math(EXPR _inf_esc_safety_backend_count "${_inf_esc_safety_backend_count}+1")
        endif ()
    endforeach ()

    if (_inf_esc_safety_backend_count LESS 1)
        message(FATAL_ERROR "No safety backend TU was selected for inf_esc_core_safety_obj.")
    endif ()
    if (_inf_esc_safety_backend_count GREATER 1)
        message(FATAL_ERROR "Multiple safety backend TUs selected for inf_esc_core_safety_obj: ${_inf_esc_safety_sources}")
    endif ()

    unset(_inf_esc_safety_sources)
    unset(_inf_esc_safety_backend_count)
endif ()
