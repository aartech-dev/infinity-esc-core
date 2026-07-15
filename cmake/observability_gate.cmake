# Observability cmake bridge.
#
# Reads the active `log:compile_*`, `log:slot_*`, and `log:ram_*` atoms
# from INF_ESC_BOARD_CAPABILITIES and applies the matching numeric
# compile definitions to the observability target. Defaults are
# log:compile_fatal_only + log:slot_64 + log:ram_2k when no atom is
# declared, matching the production-race posture (zero observability
# machinery in inner-loop hot paths beyond the FATAL-rare path).
#
# Per ADR 0008 the ceiling MUST come from an atom. The bridge raises a
# FATAL_ERROR if the board declares two atoms in the same group.
#
# [placeholder-version: cmake/observability_gate.cmake v1]

include_guard(GLOBAL)

function(_inf_esc_core_observability_resolve_atom out_var prefix default)
    set(_found "")
    if (DEFINED INF_ESC_BOARD_CAPABILITIES)
        foreach (_atom IN LISTS INF_ESC_BOARD_CAPABILITIES)
            string(FIND "${_atom}" "${prefix}" _hit)
            if (_hit EQUAL 0)
                if (NOT _found STREQUAL "")
                    message(FATAL_ERROR
                        "Multiple ${prefix}* atoms in INF_ESC_BOARD_CAPABILITIES: "
                        "'${_found}' and '${_atom}'. Exactly one is permitted "
                        "per group (see capability_vocabulary).")
                endif ()
                set(_found "${_atom}")
            endif ()
        endforeach ()
    endif ()
    if (_found STREQUAL "")
        set(_found "${default}")
    endif ()
    set(${out_var} "${_found}" PARENT_SCOPE)
endfunction()

function(inf_esc_core_observability_apply target)
    _inf_esc_core_observability_resolve_atom(_compile_atom "log:compile_" "log:compile_fatal_only")
    _inf_esc_core_observability_resolve_atom(_slot_atom    "log:slot_"    "log:slot_64")
    _inf_esc_core_observability_resolve_atom(_ram_atom     "log:ram_"     "log:ram_2k")

    # Compile ceiling — numeric value matches the level boundary above
    # which `if constexpr` admits the call site.
    if (_compile_atom STREQUAL "log:compile_fatal_only")
        set(_ceiling 600)
    elseif (_compile_atom STREQUAL "log:compile_error_up")
        set(_ceiling 400)
    elseif (_compile_atom STREQUAL "log:compile_warning_up")
        set(_ceiling 300)
    elseif (_compile_atom STREQUAL "log:compile_full")
        set(_ceiling 100)
    elseif (_compile_atom STREQUAL "log:compile_perf_only")
        set(_ceiling 700)
    else ()
        message(FATAL_ERROR "Unknown compile-ceiling atom: ${_compile_atom}")
    endif ()

    # DEBUG posture (-DINF_ESC_DIAG_DEBUG=ON): the one knob that forces every
    # diagnostic level to compile in across every module, regardless of the
    # board's production compile atom. This is the "capture all errors from
    # everywhere" build the operator uses to chase a dead boot/firmware.
    if (INF_ESC_DIAG_DEBUG)
        set(_ceiling 100)
    endif ()

    # Slot size — total slot bytes including the 16-byte header.
    if (_slot_atom STREQUAL "log:slot_32")
        set(_slot_bytes 32)
    elseif (_slot_atom STREQUAL "log:slot_64")
        set(_slot_bytes 64)
    elseif (_slot_atom STREQUAL "log:slot_128")
        set(_slot_bytes 128)
    else ()
        message(FATAL_ERROR "Unknown slot-size atom: ${_slot_atom}")
    endif ()

    # RAM allocation. log:ram_none gates the observability TU out
    # entirely; callers should NOT link inf_esc_core_observability_obj
    # in that case.
    if (_ram_atom STREQUAL "log:ram_none")
        message(FATAL_ERROR
            "log:ram_none is declared but the observability TU is being "
            "linked. Remove inf_esc_core_observability_obj from the "
            "target, or pick a non-zero ram tier.")
    elseif (_ram_atom STREQUAL "log:ram_512")
        set(_ram_bytes 512)
    elseif (_ram_atom STREQUAL "log:ram_2k")
        set(_ram_bytes 2048)
    elseif (_ram_atom STREQUAL "log:ram_4k")
        set(_ram_bytes 4096)
    elseif (_ram_atom STREQUAL "log:ram_8k")
        set(_ram_bytes 8192)
    elseif (_ram_atom STREQUAL "log:ram_16k")
        set(_ram_bytes 16384)
    elseif (_ram_atom STREQUAL "log:ram_32k")
        set(_ram_bytes 32768)
    else ()
        message(FATAL_ERROR "Unknown ram-capacity atom: ${_ram_atom}")
    endif ()

    target_compile_definitions(${target} PRIVATE
        INF_ESC_LOG_COMPILE_CEILING=${_ceiling}u
        INF_ESC_LOG_SLOT_BYTES=${_slot_bytes}u
        INF_ESC_LOG_RAM_BYTES=${_ram_bytes}u
    )

    message(STATUS
        "Observability gate: compile=${_compile_atom} (ceiling=${_ceiling}) "
        "slot=${_slot_atom} (${_slot_bytes} B) ram=${_ram_atom} (${_ram_bytes} B)")
endfunction()
