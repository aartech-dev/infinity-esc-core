# ADC raw input selection (OBJECT library).
# All comments are in English (per project rules).
#
# [placeholder-version: src/loop/common/adc/input/CMakeLists.txt v2]

add_library(inf_esc_core_adc_input_obj OBJECT)

target_include_directories(inf_esc_core_adc_input_obj
        PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

# Optional extension hook for external repos.
# If provided, it must select exactly one TU into inf_esc_core_adc_input_obj
# and then set INF_ESC_CORE_ADC_INPUT_SELECTED=ON (PARENT_SCOPE).
set(INF_ESC_CORE_ADC_INPUT_SELECTED OFF)

if (COMMAND inf_esc_extend_adc_input_selection)
    inf_esc_extend_adc_input_selection(inf_esc_core_adc_input_obj)
endif ()

if (NOT INF_ESC_CORE_ADC_INPUT_SELECTED)

    if (INF_ESC_CORE_ADC_INPUT_BACKEND STREQUAL "platform")
        target_sources(inf_esc_core_adc_input_obj PRIVATE
                adc_input_platform.cpp
        )
    elseif (INF_ESC_CORE_ADC_INPUT_BACKEND STREQUAL "host_stub")
        target_sources(inf_esc_core_adc_input_obj PRIVATE
                adc_input_host_stub.cpp
        )
    else ()
        message(FATAL_ERROR "Unsupported INF_ESC_CORE_ADC_INPUT_BACKEND: ${INF_ESC_CORE_ADC_INPUT_BACKEND} (allowed: platform, host_stub)")
    endif ()

endif ()

# Safety check: exactly one TU must be selected.
get_target_property(_inf_esc_adc_input_sources inf_esc_core_adc_input_obj SOURCES)
if (NOT _inf_esc_adc_input_sources)
    message(FATAL_ERROR "No adc/input backend TU was selected for inf_esc_core_adc_input_obj.")
endif ()
list(LENGTH _inf_esc_adc_input_sources _inf_esc_adc_input_sources_len)
if (_inf_esc_adc_input_sources_len GREATER 1)
    message(FATAL_ERROR "Multiple adc/input backend TUs selected for inf_esc_core_adc_input_obj: ${_inf_esc_adc_input_sources}")
endif ()
unset(_inf_esc_adc_input_sources)
unset(_inf_esc_adc_input_sources_len)
