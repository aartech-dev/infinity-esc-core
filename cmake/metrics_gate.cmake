# Metrics tier selection bridge.
#
# Reads the active `metrics:*` atom from INF_ESC_BOARD_CAPABILITIES and
# links exactly one tier implementation (minmax / histogram / hybrid)
# into the named target. Boards declare exactly one atom; the bridge
# refuses to build when zero or two atoms are present.
#
# Defaults to `metrics:minmax` when the board's capability list is
# empty (host tests in particular). This keeps the metrics surface
# functional even on a bare invocation of the test runner.
#
# Per ADR 0004 + metric_tier_strategy policy.
#
# [placeholder-version: cmake/metrics_gate.cmake v1]

include_guard(GLOBAL)

function(_inf_esc_core_metrics_resolve_atom out_var)
    set(_seen "")
    if (DEFINED INF_ESC_BOARD_CAPABILITIES)
        foreach (_atom IN LISTS INF_ESC_BOARD_CAPABILITIES)
            string(FIND "${_atom}" "metrics:" _hit)
            if (_hit EQUAL 0)
                if (NOT _seen STREQUAL "")
                    message(FATAL_ERROR
                        "Multiple metrics:* atoms in INF_ESC_BOARD_CAPABILITIES: "
                        "'${_seen}' and '${_atom}'. Exactly one is permitted.")
                endif ()
                set(_seen "${_atom}")
            endif ()
        endforeach ()
    endif ()
    if (_seen STREQUAL "")
        set(_seen "metrics:minmax")
    endif ()
    set(${out_var} "${_seen}" PARENT_SCOPE)
endfunction()

function(inf_esc_core_metrics_apply target)
    _inf_esc_core_metrics_resolve_atom(_atom)

    get_filename_component(_metrics_root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../src/metrics" REALPATH)
    set(_src "")
    if (_atom STREQUAL "metrics:minmax")
        set(_src "${_metrics_root}/metrics_minmax.cpp")
    elseif (_atom STREQUAL "metrics:histogram")
        set(_src "${_metrics_root}/metrics_histogram.cpp")
    elseif (_atom STREQUAL "metrics:hybrid")
        set(_src "${_metrics_root}/metrics_hybrid.cpp")
    else ()
        message(FATAL_ERROR "Unknown metrics atom: ${_atom}")
    endif ()

    if (NOT EXISTS "${_src}")
        message(FATAL_ERROR "Metrics tier source missing: ${_src}")
    endif ()

    target_sources(${target} PRIVATE "${_src}")
    target_include_directories(${target} PRIVATE
        ${PROJECT_SOURCE_DIR}/include
    )

    message(STATUS "Metrics gate: ${_atom} -> ${_src}")
endfunction()
