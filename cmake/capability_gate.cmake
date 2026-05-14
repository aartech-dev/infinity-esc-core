# Workspace-wide capability list gate (Core side).
#
# Boards declare the capabilities they offer through the cache variable
# INF_ESC_BOARD_CAPABILITIES — a CMake list of atom strings such as
#   hal_pin, register_pin, observer_q, observer_float, crc32_hw, crc32_sw,
#   torque_shape, brake_intent, poweroff_brake, angle_profile_apply,
#   antispin, commutation_6step, commutation_12step_zero, ...
# plus optional license tags of the form license:<free-string>.
#
# Core consumes the list through the helper functions defined here.
# This file stays board-neutral: it never inspects atom string semantics
# beyond list membership and the license:* prefix passthrough. Anything
# more nuanced lives in the capability vocabulary registry under
# apps.schema.project (separate schema artifact), not in code.
#
# Engine ships a symmetric gate; the two share the same atom vocabulary
# but each gate enforces only the requirements of its own layer.
#
# This file is additive in 2.1.0 — it introduces the interface but does
# NOT yet refuse a configure that has an empty board capability list.
# Layers add `inf_esc_core_require_capability(<atom>)` calls when they
# need a specific board surface; before that point the gate is passive.
#
# [placeholder-version: cmake/capability_gate.cmake v1]

include_guard(GLOBAL)

# Board-side declaration. Boards set this in their board.cmake before
# pulling Core hooks in. Empty default means "no capabilities declared yet"
# which keeps gates passive — useful while boards are being migrated to
# the capability model.
set(INF_ESC_BOARD_CAPABILITIES ""
    CACHE STRING
    "Board capability list (semicolon-separated CMake list of atom strings)."
)

# Core-side declaration. Filled by `inf_esc_core_set_own_capabilities`
# calls during configure; consumers can introspect what the workspace
# exposes through Core in this build.
set(INF_ESC_CORE_OWN_CAPABILITIES ""
    CACHE INTERNAL
    "Capabilities Core itself offers in this configuration."
)

# Append one or more atoms to Core's own declaration. Caller decides when
# the capability is actually present in the build (e.g. inside a feature
# CMakeLists when its TU is selected). Duplicates are folded out and the
# list is sorted for stable diff output.
function(inf_esc_core_set_own_capabilities)
    set(_caps ${INF_ESC_CORE_OWN_CAPABILITIES})
    foreach(_atom IN LISTS ARGN)
        if(NOT "${_atom}" STREQUAL "")
            list(APPEND _caps "${_atom}")
        endif()
    endforeach()
    if(_caps)
        list(REMOVE_DUPLICATES _caps)
        list(SORT _caps)
    endif()
    set(INF_ESC_CORE_OWN_CAPABILITIES "${_caps}" CACHE INTERNAL
        "Capabilities Core itself offers in this configuration." FORCE)
endfunction()

# Probe whether the board has declared a capability atom.
# Sets ${out_var} to ON or OFF in the caller's scope.
function(inf_esc_core_board_has_capability atom out_var)
    list(FIND INF_ESC_BOARD_CAPABILITIES "${atom}" _idx)
    if(_idx EQUAL -1)
        set(${out_var} OFF PARENT_SCOPE)
    else()
        set(${out_var} ON PARENT_SCOPE)
    endif()
endfunction()

# Politely refuse if the board has not declared the required capability.
# Message stays generic: it names the atom and lists what was declared,
# without mentioning any board family, brand, tier, or license name.
function(inf_esc_core_require_capability atom)
    inf_esc_core_board_has_capability("${atom}" _present)
    if(NOT _present)
        if("${INF_ESC_BOARD_CAPABILITIES}" STREQUAL "")
            set(_declared "<none declared>")
        else()
            string(REPLACE ";" ", " _declared "${INF_ESC_BOARD_CAPABILITIES}")
        endif()
        message(FATAL_ERROR
            "Core requires the board to declare capability '${atom}' in "
            "INF_ESC_BOARD_CAPABILITIES, but the board declared: "
            "${_declared}. "
            "Add '${atom}' to the board's INF_ESC_BOARD_CAPABILITIES list, "
            "or build without the Core lane that requires it.")
    endif()
endfunction()

# Collect any license:* atom strings the board declared and return them
# verbatim. Core does not interpret license payloads — they are free
# strings that downstream tooling (e.g. release server) consumes.
function(inf_esc_core_collect_license_atoms out_var)
    set(_lic "")
    foreach(_atom IN LISTS INF_ESC_BOARD_CAPABILITIES)
        if("${_atom}" MATCHES "^license:")
            list(APPEND _lic "${_atom}")
        endif()
    endforeach()
    set(${out_var} "${_lic}" PARENT_SCOPE)
endfunction()
