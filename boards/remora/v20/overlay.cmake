# Remora v2.0 (AT32F421) overlay: compact image, twelve-step planned (six-step active).
# All comments are in English.

# Bring in shared defaults for Remora family (sets ESC_MCU if empty)
include("${CMAKE_CURRENT_LIST_DIR}/../common/remora_reference.cmake")
remora_apply_defaults()

# This board is AT32F421-only; hard fail on mismatch
remora_require_mcu("at32f421")

# ----------------------------
# Memory budget
# ----------------------------
set(ESC_FLASH_KB   64)
set(ESC_RAM_KB     16)
set(ESC_SLOT_A_KB  26)
set(ESC_SLOT_B_KB  26)
# Keep link-time symbol emission in firmware CMake (not here).

# ---------------------------------
# Keep binary small and deterministic
# ---------------------------------
target_compile_options(inf_esc_core PUBLIC
        # GCC/Clang size/section flags
        $<$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>,$<C_COMPILER_ID:AppleClang>>:-Os -ffunction-sections -fdata-sections>
        # C++-only flags on GCC/Clang
        $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<OR:$<C_COMPILER_ID:GNU>,$<C_COMPILER_ID:Clang>,$<C_COMPILER_ID:AppleClang>>>:-fno-exceptions -fno-rtti>
        # MSVC-friendly minimal analogues (no-op on others)
        $<$<C_COMPILER_ID:MSVC>:/Oi /Gy>
)

# Optional: enable IPO if supported
include(CheckIPOSupported)
check_ipo_supported(RESULT _ipo_v20 OUTPUT _ipo_msg_v20)
if(_ipo_v20)
    set_property(TARGET inf_esc_core PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
endif()

# ------------------------
# Feature gating for v2.0
# ------------------------
# Keep the twelve-step macro available (implementation pending).
# Runtime remains six-step until code lands.
target_compile_definitions(inf_esc_core PUBLIC
        ESC_BOARD_REMORA_V20
        ESC_COMM_TWELVE_STEP=1
        ESC_COMM_SIX_STEP=1
        ESC_FEATURE_TLM_V1=1
        ESC_FEATURE_TLM_V2=0
        ESC_FEATURE_CMD_BUS=0
        ESC_TLM_SMOKE_DISABLED=1
)

# -------------------------------
# Mandatory HAL mappings (AT32F421)
# -------------------------------
# Mirror v1.0/v1.2 unless v2.0 PCB differs; adjust here if pinout changes.
target_compile_definitions(inf_esc_core PUBLIC
        AT32F421_PWM_TIMER=TIM1
        AT32F421_PWM_DEADTIME_NS=500
        AT32F421_PWM_FREQUENCY_HZ=24000

        AT32F421_ADC_I_PHASE_CH=ADC_Channel_1
        AT32F421_ADC_VBUS_CH=ADC_Channel_2
        AT32F421_ADC_TEMP_CH=ADC_Channel_16

        AT32F421_DMA_PWM_TX=DMA1_Channel5
        AT32F421_DMA_ADC_RX=DMA1_Channel1

        AT32F421_UART_DEBUG=USART1
        AT32F421_DSHOT_MODE=600
)

# -------------------------------
# Header indexing for IDEs only
# -------------------------------
target_sources(inf_esc_core PRIVATE
        ${CMAKE_SOURCE_DIR}/boards/board_common.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/v20/board_remora_v20.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/board_current_sense_defaults.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/remora_reference.hpp
        ${CMAKE_SOURCE_DIR}/include/inf_esc_core/hal/require_at32f421.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/fet_profiles_remora.hpp
)
set_source_files_properties(
        ${CMAKE_SOURCE_DIR}/boards/board_common.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/v20/board_remora_v20.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/board_current_sense_defaults.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/remora_reference.hpp
        ${CMAKE_SOURCE_DIR}/include/inf_esc_core/hal/require_at32f421.hpp
        ${CMAKE_SOURCE_DIR}/boards/remora/common/fet_profiles_remora.hpp
        PROPERTIES HEADER_FILE_ONLY TRUE
)

# -------------------------------------------
# Add minimal HAL compatibility shim for v2.0
# -------------------------------------------
target_sources(inf_esc_core PRIVATE
        ${CMAKE_SOURCE_DIR}/src/hw/hal_compat_shim.cpp
)

message(STATUS "[Infinity-ESC] Remora v2.0 overlay: twelve-step planned (six-step active), flash=${ESC_FLASH_KB}k")
