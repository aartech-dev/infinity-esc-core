# cmake/toolchain-arm-gcc.cmake
# Generic ARM GCC toolchain for bare-metal Cortex-M builds.
# Use with: -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-gcc.cmake

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Avoid try-link during compiler tests on bare-metal
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Discover toolchain if not provided
if(NOT DEFINED CMAKE_C_COMPILER)
  find_program(ARM_GCC arm-none-eabi-gcc)
  if(NOT ARM_GCC)
    message(FATAL_ERROR "arm-none-eabi-gcc not found in PATH")
  endif()
  get_filename_component(_ARM_BIN_DIR ${ARM_GCC} DIRECTORY)
  set(CMAKE_C_COMPILER   ${ARM_GCC})
  set(CMAKE_CXX_COMPILER "${_ARM_BIN_DIR}/arm-none-eabi-g++")
  set(CMAKE_ASM_COMPILER "${_ARM_BIN_DIR}/arm-none-eabi-gcc")
  set(CMAKE_AR           "${_ARM_BIN_DIR}/arm-none-eabi-ar")
  set(CMAKE_OBJCOPY      "${_ARM_BIN_DIR}/arm-none-eabi-objcopy")
  set(CMAKE_OBJDUMP      "${_ARM_BIN_DIR}/arm-none-eabi-objdump")
  set(CMAKE_SIZE         "${_ARM_BIN_DIR}/arm-none-eabi-size")
endif()

# Keep CMake from searching host paths
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Common flags (size/speed, section gc, no host runtime)
set(COMMON_WARN "-Wall -Wextra -Wundef -Wshadow -Wdouble-promotion")
set(COMMON_FLAGS "-ffunction-sections -fdata-sections -fno-builtin -fno-exceptions -fno-rtti ${COMMON_WARN}")

# CPU/FPU defaults; override per board by setting MCU_CPU_FLAGS before project()
if(NOT DEFINED MCU_CPU_FLAGS)
  # Cortex-M4F with single-precision FPU (AT32F421 remora)
  set(MCU_CPU_FLAGS "-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard")
endif()

# Initialize language flags
set(CMAKE_C_FLAGS_INIT            "${MCU_CPU_FLAGS} ${COMMON_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT          "${MCU_CPU_FLAGS} ${COMMON_FLAGS} -fno-unwind-tables -fno-threadsafe-statics")
set(CMAKE_ASM_FLAGS_INIT          "${MCU_CPU_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS_INIT   "-Wl,--gc-sections -Wl,--print-memory-usage")
