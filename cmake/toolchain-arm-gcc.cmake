# Generic ARM GCC toolchain for bare-metal Cortex-M builds
# Usage: -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-gcc.cmake

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Prefer user environment if already set
if(NOT DEFINED CMAKE_C_COMPILER)
  find_program(ARM_GCC arm-none-eabi-gcc)
  if(NOT ARM_GCC)
    message(FATAL_ERROR "arm-none-eabi-gcc not found in PATH")
  endif()
  set(CMAKE_C_COMPILER   ${ARM_GCC})
  get_filename_component(_ARM_BIN_DIR ${ARM_GCC} DIRECTORY)
  set(CMAKE_CXX_COMPILER "${_ARM_BIN_DIR}/arm-none-eabi-g++")
  set(CMAKE_ASM_COMPILER "${_ARM_BIN_DIR}/arm-none-eabi-gcc")
  set(CMAKE_AR           "${_ARM_BIN_DIR}/arm-none-eabi-ar")
  set(CMAKE_OBJCOPY      "${_ARM_BIN_DIR}/arm-none-eabi-objcopy")
  set(CMAKE_OBJDUMP      "${_ARM_BIN_DIR}/arm-none-eabi-objdump")
  set(CMAKE_SIZE         "${_ARM_BIN_DIR}/arm-none-eabi-size")
endif()

# Common flags (optimize for size/speed, no host stdlib)
set(COMMON_FLAGS "-fno-exceptions -fno-rtti -ffunction-sections -fdata-sections -fno-builtin -Wall -Wextra")

# CPU/FPU defaults (override per-board if needed)
if(NOT DEFINED MCU_CPU_FLAGS)
  set(MCU_CPU_FLAGS "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard")
endif()

set(CMAKE_C_FLAGS_INIT   "${MCU_CPU_FLAGS} ${COMMON_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${MCU_CPU_FLAGS} ${COMMON_FLAGS} -fno-unwind-tables -fno-threadsafe-statics")
set(CMAKE_ASM_FLAGS_INIT "${MCU_CPU_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-Wl,--gc-sections -Wl,--print-memory-usage")
