# [placeholder-version: audit_firmware_symbols.cmake v1]
#
# Firmware-ELF symbol audit. Core owns this because the contract it
# enforces is the Core HAL ABI: every backend that compiles into the
# firmware target promises to define a known set of `inf_esc_core_hal_*`
# entry points, plus the unified motor-input ABI link gate. A missing
# impl falls through to a weak no-op at link time and the firmware
# boots into a silent stub — the 2026-05-21 audit's bug class.
#
# Two layers:
#
#   1. inf_esc_core_audit_firmware_symbols(target elf
#         REQUIRED  ... FORBIDDEN ... UNIQUE ... [LABEL ...] [NM_TOOL ...])
#      Generic invoker. Boards and downstream cmake helpers stack their
#      own patterns through this. Boards never have to know about the
#      python script or its argument convention.
#
#   2. inf_esc_core_audit_firmware_with_core_abi(target elf
#         [EXTRA_REQUIRED ...] [EXTRA_FORBIDDEN ...] [LABEL ...])
#      The Core ABI contract. ENFORCES:
#        * inf_esc_core_hal_board_init — main → core::board::api::init
#          chain reachable
#        * inf_esc_core_motor_input_api_rev_2 — input ABI link gate
#          surviving --gc-sections proves the inner orchestrator wires
#          api::input::init() (the 2026-05-21 root cause that landed
#          in core commit ea4ec48). A regression silently dropping
#          that call fails the build here.
#      FORBIDS:
#        * `*_host_stub*` — host-test no-op TUs have zero business in
#          any ARM firmware ELF. If one shows up the board's backend
#          selection went sideways.
#      Boards add board-specific extras through EXTRA_REQUIRED /
#      EXTRA_FORBIDDEN — the Core baseline never moves.
#
# Engine layers further patterns on top via its own helper
# (inf_esc_engine_audit_firmware_with_register_pin) for register-pin
# board lanes.

function(inf_esc_core_audit_firmware_symbols target elf_path)
  set(_options "")
  set(_one_value LABEL NM_TOOL)
  set(_multi_value REQUIRED FORBIDDEN UNIQUE)
  cmake_parse_arguments(_audit "${_options}" "${_one_value}" "${_multi_value}" ${ARGN})

  if(NOT _audit_LABEL OR "${_audit_LABEL}" STREQUAL "")
    set(_audit_LABEL "${target}")
  endif()

  get_filename_component(_verify_script
    "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/verify_firmware_symbols.py" REALPATH)
  if(NOT EXISTS "${_verify_script}")
    message(FATAL_ERROR
      "inf_esc_core_audit_firmware_symbols: verifier script missing at "
      "${_verify_script}. Expected esc.core/cmake/verify_firmware_symbols.py.")
  endif()

  # nm tool: caller override > toolchain default > arm-none-eabi-nm > host nm.
  if(_audit_NM_TOOL AND NOT "${_audit_NM_TOOL}" STREQUAL "")
    set(_nm "${_audit_NM_TOOL}")
  elseif(CMAKE_NM)
    set(_nm "${CMAKE_NM}")
  else()
    find_program(_nm arm-none-eabi-nm)
    if(NOT _nm)
      find_program(_nm nm)
    endif()
  endif()

  set(_cmd
    "${CMAKE_COMMAND}" -E env
    --
    python3 "${_verify_script}"
    --elf "${elf_path}"
    --label "${_audit_LABEL}"
  )
  if(_nm)
    list(APPEND _cmd --nm-tool "${_nm}")
  endif()
  foreach(_pat IN LISTS _audit_REQUIRED)
    list(APPEND _cmd --required "${_pat}")
  endforeach()
  foreach(_pat IN LISTS _audit_FORBIDDEN)
    list(APPEND _cmd --forbidden "${_pat}")
  endforeach()
  foreach(_pat IN LISTS _audit_UNIQUE)
    list(APPEND _cmd --unique "${_pat}")
  endforeach()

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${_cmd}
    COMMENT "Auditing firmware symbols for ${_audit_LABEL}"
    VERBATIM)
endfunction()

# Higher-level helper that pre-populates the Core ABI contract patterns.
# Boards call this from their firmware-example CMake and never have to
# know which Core HAL symbols matter — Core owns the list.
function(inf_esc_core_audit_firmware_with_core_abi target elf_path)
  set(_options "")
  set(_one_value LABEL NM_TOOL)
  set(_multi_value EXTRA_REQUIRED EXTRA_FORBIDDEN)
  cmake_parse_arguments(_core_audit "${_options}" "${_one_value}" "${_multi_value}" ${ARGN})

  # Core ABI baseline. Every firmware ELF must define these, regardless
  # of board.
  set(_core_required
    # Board ABI: HAL board init reachable from main → orchestrator init.
    inf_esc_core_hal_board_init
    # Init registry iterator. The orchestrator delegates ALL backend
    # init to the section-based registry; this symbol surviving
    # --gc-sections proves the orchestrator's registry call is
    # reachable and a backend that needs cold-start gets one.
    # Replaces the per-ABI `_api_rev_*` link-pin convention (which
    # required orchestrator updates per new ABI — didn't scale).
    inf_esc_core_run_init_registry
    # v2.1.0 Phase 1.A — the section-based registry walker that runs
    # alongside the legacy v1 iterator (#19). Locks the v2 path
    # against gc-sections.
    inf_esc_core_run_init_registry_v2
    # Board identity bridge (Task #35 — drone identity visibility).
    # board_api::info() — the bridge that the
    # board_identity_publisher calls at boot — pulls
    # inf_esc_core_hal_board_get_info. The separate name() /
    # mcu_family() entrypoints exist as ABI but no live caller in
    # Core invokes them, so they correctly stay dead under
    # --gc-sections. Locking get_info is enough to prove the
    # bridge survived the link.
    inf_esc_core_hal_board_get_info
    # Board-identity publisher entry must be in the section so it
    # runs at boot — without it the bridge symbol above would gc
    # away again. Locks in Task #35's fix at the symbol level.
    _inf_esc_init_entry_v2_board_identity_publisher_core
    # Section anchor — at least the anchor entry is present, proving
    # the `inf_esc_init_list` section was preserved through link.
    # Backend-specific entries get checked via Engine's audit helper
    # (or via EXTRA_REQUIRED from the board).
    _inf_esc_init_registry_anchor)

  set(_core_forbidden
    # Host-stub TUs are host-test no-op defaults. None of them have
    # any business in an ARM firmware ELF — if one is here, the
    # backend selection went sideways.
    "*_host_stub*"
    "*host_stub*")

  # Stack caller's extras on top of the Core baseline.
  if(_core_audit_EXTRA_REQUIRED)
    list(APPEND _core_required ${_core_audit_EXTRA_REQUIRED})
  endif()
  if(_core_audit_EXTRA_FORBIDDEN)
    list(APPEND _core_forbidden ${_core_audit_EXTRA_FORBIDDEN})
  endif()

  if(NOT _core_audit_LABEL OR "${_core_audit_LABEL}" STREQUAL "")
    set(_core_audit_LABEL "${target}")
  endif()
  set(_passthrough_args LABEL "${_core_audit_LABEL}")
  if(_core_audit_NM_TOOL)
    list(APPEND _passthrough_args NM_TOOL "${_core_audit_NM_TOOL}")
  endif()

  inf_esc_core_audit_firmware_symbols("${target}" "${elf_path}"
    ${_passthrough_args}
    REQUIRED ${_core_required}
    FORBIDDEN ${_core_forbidden})
endfunction()
