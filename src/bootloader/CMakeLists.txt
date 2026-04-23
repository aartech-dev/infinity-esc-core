# Bootloader backend selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/bootloader/CMakeLists.txt v3]

add_library(inf_esc_core_bootloader_obj OBJECT)

target_include_directories(inf_esc_core_bootloader_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Optional extension hook for external repos.
# If provided, it may select a board bootloader TU into inf_esc_core_bootloader_obj.
set(INF_ESC_CORE_BOOTLOADER_SELECTED OFF)
if (INF_ESC_CORE_BOOTLOADER AND INF_ESC_CORE_BOOTLOADER_BACKEND STREQUAL "board")
    if (COMMAND inf_esc_extend_bootloader_selection)
        inf_esc_extend_bootloader_selection(inf_esc_core_bootloader_obj)
    endif ()

    if (NOT INF_ESC_CORE_BOOTLOADER_OVERRIDE)
        inf_esc_core_require_extension_selection(
            inf_esc_extend_bootloader_selection
            INF_ESC_CORE_BOOTLOADER_SELECTED
            "bootloader backend"
        )
    endif ()
endif ()

# Override mode: Core does not select any backend TU.
option(INF_ESC_CORE_BOOTLOADER_OVERRIDE "Override Core bootloader backend selection" OFF)
option(
    INF_ESC_CORE_BOOTLOADER_ALLOW_STUB
    "Allow Core bootloader stub backend in MCU builds."
    OFF
)

function(inf_esc_core_bootloader_select)
    foreach(_src IN LISTS ARGN)
        target_sources(inf_esc_core_bootloader_obj PRIVATE ${_src})
    endforeach()
endfunction()

function(inf_esc_core_bootloader_validate)
    if (NOT INF_ESC_CORE_BOOTLOADER)
        return()
    endif ()

    if (INF_ESC_CORE_BOOTLOADER_OVERRIDE)
        return()
    endif ()

    if (NOT INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE STREQUAL "any"
            AND NOT INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE STREQUAL "release")
        message(FATAL_ERROR
                "Unsupported INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE='${INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE}' "
                "(allowed: any, release).")
    endif ()

    if (INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE STREQUAL "release"
            AND INF_ESC_CORE_BOOTLOADER_BACKEND STREQUAL "stub"
            AND NOT INF_ESC_CORE_BOOTLOADER_ALLOW_STUB)
        message(
            FATAL_ERROR
            "Core release-route builds cannot use inf_esc_core_bootloader_stub."
            " Set INF_ESC_CORE_BOOTLOADER_BACKEND=board and provide a board backend,"
            " or set INF_ESC_CORE_BOOTLOADER_ALLOW_STUB=ON only for temporary local debug."
        )
    endif ()

    get_target_property(_inf_esc_bootloader_sources inf_esc_core_bootloader_obj SOURCES)
    if (NOT _inf_esc_bootloader_sources)
        message(FATAL_ERROR "No bootloader backend TU was selected for inf_esc_core_bootloader_obj.")
    endif ()
    list(LENGTH _inf_esc_bootloader_sources _inf_esc_bootloader_sources_len)
    if (_inf_esc_bootloader_sources_len GREATER 1)
        message(FATAL_ERROR "Multiple bootloader backend TUs selected for inf_esc_core_bootloader_obj: ${_inf_esc_bootloader_sources}")
    endif ()
    unset(_inf_esc_bootloader_sources)
    unset(_inf_esc_bootloader_sources_len)
endfunction()

if (INF_ESC_CORE_BOOTLOADER AND NOT INF_ESC_CORE_BOOTLOADER_OVERRIDE)
    if (INF_ESC_CORE_BOOTLOADER_BACKEND STREQUAL "stub")
        inf_esc_core_bootloader_select(stub/bootloader_stub.cpp)
    elseif (INF_ESC_CORE_BOOTLOADER_BACKEND STREQUAL "board")
        # Board repo must select exactly one TU into inf_esc_core_bootloader_obj.
    else ()
        message(FATAL_ERROR "Unsupported INF_ESC_CORE_BOOTLOADER_BACKEND: ${INF_ESC_CORE_BOOTLOADER_BACKEND} (allowed: stub, board)")
    endif ()
elseif (NOT INF_ESC_CORE_BOOTLOADER)
    inf_esc_core_bootloader_select(bootloader_empty.cpp)
endif ()
