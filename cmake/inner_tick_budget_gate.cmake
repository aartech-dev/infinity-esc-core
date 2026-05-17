# Inner-tick budget detector bridge.
#
# Boards that consume Core's inner_tick_budget_detector must declare
# exactly one `overrun:*` atom in INF_ESC_BOARD_CAPABILITIES. The bridge
# refuses a build with zero or two atoms present so the firmware
# response to a missed deadline is always explicit.
#
# Defaults to overrun:policy_skip_sample for host tests (capability
# list empty) so the test runner stays functional out of the box.
#
# [placeholder-version: cmake/inner_tick_budget_gate.cmake v1]

include_guard(GLOBAL)

function(_inf_esc_core_overrun_resolve_atom out_var)
    set(_seen "")
    if (DEFINED INF_ESC_BOARD_CAPABILITIES)
        foreach (_atom IN LISTS INF_ESC_BOARD_CAPABILITIES)
            string(FIND "${_atom}" "overrun:" _hit)
            if (_hit EQUAL 0)
                if (NOT _seen STREQUAL "")
                    message(FATAL_ERROR
                        "Multiple overrun:* atoms in INF_ESC_BOARD_CAPABILITIES: "
                        "'${_seen}' and '${_atom}'. Exactly one is permitted "
                        "(see apps.schema.project: capability_vocabulary).")
                endif ()
                set(_seen "${_atom}")
            endif ()
        endforeach ()
    endif ()
    if (_seen STREQUAL "")
        set(_seen "overrun:policy_skip_sample")
    endif ()
    set(${out_var} "${_seen}" PARENT_SCOPE)
endfunction()

function(inf_esc_core_inner_tick_budget_apply target)
    _inf_esc_core_overrun_resolve_atom(_atom)

    if (_atom STREQUAL "overrun:policy_skip_sample")
        set(_policy_id 0)
    elseif (_atom STREQUAL "overrun:policy_stale_data")
        set(_policy_id 1)
    elseif (_atom STREQUAL "overrun:policy_truncate_emit_fault")
        set(_policy_id 2)
    else ()
        message(FATAL_ERROR
            "Unknown overrun atom '${_atom}'. Expected one of "
            "policy_skip_sample / policy_stale_data / policy_truncate_emit_fault.")
    endif ()

    target_compile_definitions(${target} PRIVATE
        INF_ESC_INNER_TICK_OVERRUN_POLICY_ID=${_policy_id}
    )

    get_filename_component(_src_root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../src/observability" REALPATH)
    target_sources(${target} PRIVATE
        "${_src_root}/inner_tick_budget_detector.cpp"
    )
    message(STATUS
        "[inner_tick_budget_gate] active atom: ${_atom} (policy_id=${_policy_id})")
endfunction()
