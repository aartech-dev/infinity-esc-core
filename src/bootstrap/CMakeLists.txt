# Generic bootstrap contract selection (OBJECT library).
# All comments are in English (per project rules).
#
# Selection model (priority order, first match wins):
#  1. INF_ESC_CORE_BOOTSTRAP_OVERRIDE=ON
#       Core selects nothing; the higher-level build is fully responsible
#       for linking exactly one TU that exports the unified bootstrap C
#       symbols required by api_bootstrap.hpp.
#  2. INF_ESC_CORE_BOOTSTRAP_BACKEND=board (extension hook claims the slot)
#       The board repo registers an extension hook named
#       inf_esc_extend_bootstrap_selection that adds its own TU(s) into
#       inf_esc_core_bootstrap_obj. Validated by
#       inf_esc_core_require_extension_selection.
#  3. INF_ESC_CORE_BOOTSTRAP_BACKEND=stub (default)
#       The Core bootstrap_stub.cpp publishes a generic contract record
#       with placeholder addresses; concrete board adapters fill it
#       through the extension hook above.
#
# Helper functions:
#  - inf_esc_core_bootstrap_select(<src>...) appends backend TU(s) into
#    inf_esc_core_bootstrap_obj. Called by the stub branch below and
#    available to extension-hook implementations.
#  - inf_esc_core_bootstrap_validate() runs the post-selection one-of
#    check. Intended to be called once from the parent CMakeLists after
#    the extension hook has had a chance to register its TUs.
#
# [placeholder-version: src/bootstrap/CMakeLists.txt v2]

add_library(inf_esc_core_bootstrap_obj OBJECT)

target_include_directories(inf_esc_core_bootstrap_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

option(INF_ESC_CORE_BOOTSTRAP_OVERRIDE "Override Core bootstrap contract selection" OFF)
set(INF_ESC_CORE_BOOTSTRAP_BACKEND "stub" CACHE STRING "Bootstrap contract backend (stub|board)")
set_property(CACHE INF_ESC_CORE_BOOTSTRAP_BACKEND PROPERTY STRINGS stub board)
set(INF_ESC_CORE_BOOTSTRAP_SELECTED OFF)

if (INF_ESC_CORE_BOOTSTRAP_BACKEND STREQUAL "board")
    if (COMMAND inf_esc_extend_bootstrap_selection)
        inf_esc_extend_bootstrap_selection(inf_esc_core_bootstrap_obj)
    endif ()
endif ()

if (NOT INF_ESC_CORE_BOOTSTRAP_OVERRIDE AND INF_ESC_CORE_BOOTSTRAP_BACKEND STREQUAL "board")
    inf_esc_core_require_extension_selection(
        inf_esc_extend_bootstrap_selection
        INF_ESC_CORE_BOOTSTRAP_SELECTED
        "bootstrap backend"
    )
endif ()

function(inf_esc_core_bootstrap_select)
    foreach(_src IN LISTS ARGN)
        target_sources(inf_esc_core_bootstrap_obj PRIVATE ${_src})
    endforeach()
endfunction()

function(inf_esc_core_bootstrap_validate)
    if (INF_ESC_CORE_BOOTSTRAP_OVERRIDE)
        return()
    endif ()

    get_target_property(_inf_esc_bootstrap_sources inf_esc_core_bootstrap_obj SOURCES)
    if (NOT _inf_esc_bootstrap_sources)
        message(FATAL_ERROR "No bootstrap contract TU was selected for inf_esc_core_bootstrap_obj.")
    endif ()
    list(LENGTH _inf_esc_bootstrap_sources _inf_esc_bootstrap_sources_len)
    if (_inf_esc_bootstrap_sources_len GREATER 1)
        message(FATAL_ERROR "Multiple bootstrap contract TUs selected for inf_esc_core_bootstrap_obj: ${_inf_esc_bootstrap_sources}")
    endif ()
    unset(_inf_esc_bootstrap_sources)
    unset(_inf_esc_bootstrap_sources_len)
endfunction()

if (NOT INF_ESC_CORE_BOOTSTRAP_OVERRIDE)
    if (INF_ESC_CORE_BOOTSTRAP_BACKEND STREQUAL "stub")
        inf_esc_core_bootstrap_select(bootstrap_stub.cpp)
    elseif (INF_ESC_CORE_BOOTSTRAP_BACKEND STREQUAL "board")
        # Board repo must select exactly one TU into inf_esc_core_bootstrap_obj.
    else ()
        message(FATAL_ERROR "Unsupported INF_ESC_CORE_BOOTSTRAP_BACKEND: ${INF_ESC_CORE_BOOTSTRAP_BACKEND} (allowed: stub, board)")
    endif ()
endif ()
