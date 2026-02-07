# ADC output pipeline selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/inner/pipeline/adc/CMakeLists.txt v1]

add_library(inf_esc_core_adc_pipeline_obj OBJECT)

target_include_directories(inf_esc_core_adc_pipeline_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_adc_pipeline_obj
# and then set INF_ESC_CORE_ADC_PIPELINE_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_ADC_PIPELINE_SELECTED OFF)

if (COMMAND inf_esc_extend_adc_pipeline_selection)
    inf_esc_extend_adc_pipeline_selection(inf_esc_core_adc_pipeline_obj)
endif ()

if (NOT INF_ESC_CORE_ADC_PIPELINE_SELECTED)
    target_sources(inf_esc_core_adc_pipeline_obj PRIVATE
            core_stub.cpp
    )
endif ()

# Safety check: exactly one TU must be selected.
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
