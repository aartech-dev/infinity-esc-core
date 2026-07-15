# Canonical diagnostic code table TU (OBJECT library).
# All comments are in English (per project rules).
#
# Builds the one workspace-wide code->text resolver (boot + Core bands) from
# the single INF_ESC_DIAG_CODE_LIST. Dependency-light so the boot unit can
# link it standalone. The Engine overlay extends the table through the weak
# inf_esc_core_diag_code_name_extension hook.
#
# [placeholder-version: src/diag/CMakeLists.txt v1]

add_library(inf_esc_core_diag_obj OBJECT)

target_include_directories(inf_esc_core_diag_obj
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_sources(inf_esc_core_diag_obj PRIVATE
    diag_codes.cpp
    boot_diag_store.cpp
)
