# STM32G4 (G431) Support

NOTICE: This document is currently outdated due to recent code changes. An updated version (v1.2.0) will be published soon.

## Build
```bash
cmake -S . -B build-g4 -G Ninja   -DBOARD=stm32g431x   -DINFINITY_BUILD_MCU=ON   -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-gcc.cmake   -DCMAKE_BUILD_TYPE=Release
cmake --build build-g4 --target firmware_stm32 -j
```
Artifacts:
- `build-g4/examples/firmware_stm32_stm32g431x.elf`
- `build-g4/examples/firmware_stm32_stm32g431x.bin`

## Flash (OpenOCD/STLink)
```bash
openocd -f interface/stlink.cfg -f target/stm32g4x.cfg   -c "program build-g4/examples/firmware_stm32_stm32g431x.elf verify reset exit"
```

## UART & Telemetry
- Default `115200 8N1`. See `boards/stm32g4/board_uart_stm32g4.cpp` for pinmux.
- Telemetry v1/v2 available; CRC-protected frames and command bus optional.

## Safety & BKIN
- Ensure `pwm_config_bkin()` polarity matches your hardware.
- ADC watchdog ranges must match your divider/gain network.

## Notes
- GPIO/Timer/ADC specifics are implemented via the HAL façade to keep core portable.
