# Toolchain for STM32G4 using GCC
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# If not in PATH, set explicit paths:
# set(CMAKE_C_COMPILER   "C:/gcc-arm/bin/arm-none-eabi-gcc.exe")
# set(CMAKE_CXX_COMPILER "C:/gcc-arm/bin/arm-none-eabi-g++.exe")
# set(CMAKE_AR           "C:/gcc-arm/bin/arm-none-eabi-ar.exe")
# set(CMAKE_OBJCOPY      "C:/gcc-arm/bin/arm-none-eabi-objcopy.exe")
# set(CMAKE_OBJDUMP      "C:/gcc-arm/bin/arm-none-eabi-objdump.exe")
# set(CMAKE_SIZE         "C:/gcc-arm/bin/arm-none-eabi-size.exe")

# Treat try-compile as static lib
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Generic MCU flags (tarkenna oman boardisi mukaan)
set(MCU_FLAGS "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=softfp")
set(CMAKE_C_FLAGS_INIT   "${MCU_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${MCU_FLAGS} -fno-exceptions -fno-rtti")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${MCU_FLAGS} -Wl,--gc-sections")
