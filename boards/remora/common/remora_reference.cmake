# boards/remora/common/remora_reference.cmake
# Shared defaults and helpers for Remora boards (CMake layer).

# Safety: ensure this is really used for family=remora
if(NOT DEFINED ESC_BOARD_FAMILY OR NOT ESC_BOARD_FAMILY STREQUAL "remora")
    message(FATAL_ERROR "remora_reference.cmake included for non-remora family (ESC_BOARD_FAMILY='${ESC_BOARD_FAMILY}')")
endif()

# Apply reasonable defaults for Remora boards.
# Intentionally NO FORCE: overlay may override after calling this.
function(remora_apply_defaults)
    # MCU default for Remora line
    if(NOT DEFINED ESC_MCU OR ESC_MCU STREQUAL "")
        set(ESC_MCU "at32f421" PARENT_SCOPE)
    endif()

    # You can add other shared defaults here later, e.g. step mode:
    # if(NOT DEFINED REMORA_STEP_MODE)  set(REMORA_STEP_MODE "6step" PARENT_SCOPE) endif()
    # if(NOT DEFINED REMORA_TLM_V1)     set(REMORA_TLM_V1 ON PARENT_SCOPE)        endif()
    # ...
endfunction()

# Hard validation helper (use when a board must pin MCU exactly).
function(remora_require_mcu EXPECTED)
    if(NOT DEFINED ESC_MCU OR NOT ESC_MCU STREQUAL "${EXPECTED}")
        message(FATAL_ERROR
                "Remora requires ESC_MCU='${EXPECTED}', got '${ESC_MCU}'. "
                "Do not override MCU for this board.")
    endif()
endfunction()
