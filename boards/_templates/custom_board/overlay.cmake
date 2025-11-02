# boards/_templates/custom_board/overlay.cmake
# Template overlay for third-party / custom boards.

# Example: set your MCU/board defines
target_compile_definitions(infinity_esc_core PUBLIC
        # ESC_MCU_STM32G4 or ESC_MCU_STM32H7 etc...
        ESC_MCU_STM32G4
        MY_VENDOR_MYBOARD           # your board macro
        ESC_COMM_TWELVE_STEP        # or ESC_COMM_SIX_STEP / ESC_COMM_FOC
)

# Toggle features as your flash allows
target_compile_definitions(infinity_esc_core PUBLIC
        ESC_FEATURE_TLM_V1=1
        ESC_FEATURE_TLM_V2=0
        ESC_FEATURE_CMD_BUS=1
        ESC_HAVE_ESCAPE32_LOG=0
)

# Make IDE aware of your headers
target_sources(infinity_esc_core PRIVATE
        ${CMAKE_SOURCE_DIR}/boards/board_common.hpp
        ${CMAKE_SOURCE_DIR}/boards/_templates/custom_board/board_my_vendor.hpp
)
set_source_files_properties(
        ${CMAKE_SOURCE_DIR}/boards/board_common.hpp
        ${CMAKE_SOURCE_DIR}/boards/_templates/custom_board/board_my_vendor.hpp
        PROPERTIES HEADER_FILE_ONLY TRUE
)

message(STATUS "[Infinity-ESC] Custom board overlay loaded")
