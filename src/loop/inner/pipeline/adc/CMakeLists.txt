# ADC output pipeline selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/adc/CMakeLists.txt v3]

add_library(inf_esc_core_adc_pipeline_obj OBJECT)

target_include_directories(inf_esc_core_adc_pipeline_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Override mode:
# When ON, Core will not select any ADC pipeline TU here. An external
# repo (or higher-level build) must link exactly one TU that exports the
# unified ADC pipeline C symbols required by api_adc_output.hpp.
option(INF_ESC_CORE_ADC_PIPELINE_OVERRIDE "Override Core ADC pipeline selection" OFF)

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_adc_pipeline_obj
# and then set INF_ESC_CORE_ADC_PIPELINE_SELECTED=ON (PARENT_SCOPE).
#
# Typical motor-side build: no extension is registered, so the bare
# core_stub.cpp baseline below wins. Device-side builds (where this
# pipeline actually drives an output peripheral) can register their own
# TU via this hook without modifying Core.
set(INF_ESC_CORE_ADC_PIPELINE_SELECTED OFF)

if (COMMAND inf_esc_extend_adc_pipeline_selection)
    inf_esc_extend_adc_pipeline_selection(inf_esc_core_adc_pipeline_obj)
endif ()

if (INF_ESC_CORE_ADC_PIPELINE_OVERRIDE)
    inf_esc_core_require_extension_selection(
        inf_esc_extend_adc_pipeline_selection
        INF_ESC_CORE_ADC_PIPELINE_SELECTED
        "ADC output pipeline backend"
    )
endif ()

# If override is enabled, Core intentionally selects nothing here.
# Selection responsibility moves to the external build (fail-fast at link
# time if missing).
if (NOT INF_ESC_CORE_ADC_PIPELINE_OVERRIDE)

    if (NOT INF_ESC_CORE_ADC_PIPELINE_SELECTED)
        target_sources(inf_esc_core_adc_pipeline_obj PRIVATE
                core_stub.cpp
        )
    endif ()

endif ()

# Safety check: if override is OFF, exactly one TU must be selected.
# If override is ON, we allow zero sources here because selection is external.
if (NOT INF_ESC_CORE_ADC_PIPELINE_OVERRIDE)
    get_target_property(_inf_esc_adc_pipeline_sources inf_esc_core_adc_pipeline_obj SOURCES)
    if (NOT _inf_esc_adc_pipeline_sources)
        message(FATAL_ERROR "No adc pipeline TU was selected for inf_esc_core_adc_pipeline_obj.")
    endif ()
    list(LENGTH _inf_esc_adc_pipeline_sources _inf_esc_adc_pipeline_sources_len)
    if (_inf_esc_adc_pipeline_sources_len GREATER 1)
        message(FATAL_ERROR "Multiple adc pipeline TUs selected for inf_esc_core_adc_pipeline_obj: ${_inf_esc_adc_pipeline_sources}")
    endif ()
    unset(_inf_esc_adc_pipeline_sources)
    unset(_inf_esc_adc_pipeline_sources_len)
endif ()
