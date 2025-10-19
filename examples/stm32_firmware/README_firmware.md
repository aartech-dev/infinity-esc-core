# Building Embedded Firmware (STM32G4) — Optional

This project defaults to a **host build** (for CI and local testing).  
To produce an **embedded .elf/.bin** for STM32, enable the MCU build path.

## Prerequisites
- ARM GCC toolchain in PATH (e.g. `arm-none-eabi-gcc`, `arm-none-eabi-objcopy`)
- CMake >= 3.16

## Steps (Windows/Linux)

```bash
# From repository root
cmake -B build-mcu -S . ^
  -DCMAKE_TOOLCHAIN_FILE=examples/stm32_firmware/toolchain-stm32g4.cmake ^
  -DBOARD=stm32g431x ^
  -DINFINITY_BUILD_MCU=ON

cmake --build build-mcu --target firmware_stm32 --config Release
```

If `arm-none-eabi-objcopy` is available, a `.bin` is generated next to the ELF.

> Note: Linker scripts and startup code are **board-specific** and now included
> under `boards/`. You can use our minimal templates, or replace with vendor CMSIS
> files as needed.
