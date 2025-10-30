# toolchains/arm-gcc-at32f421.cmake
# ESCCORE-142: ARM GCC toolchain for AT32F421 builds

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Cross-compilers
set(CMAKE_C_COMPILER   arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)

# Static library check only
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# CPU flags (Cortex-M4)
set(ESC_CPU_FLAGS "-mcpu=cortex-m4 -mthumb -mfloat-abi=soft")

# Global compiler options
add_compile_options(${ESC_CPU_FLAGS} -ffunction-sections -fdata-sections -fno-exceptions)
add_link_options(${ESC_CPU_FLAGS} -Wl,--gc-sections)
