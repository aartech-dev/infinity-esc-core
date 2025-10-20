# Getting Started

This guide walks you through building the host example, MCU firmware targets, and verifying telemetry output safely.

## Prerequisites
- **Host**: GCC 12+ or Clang 15+, CMake 3.16+, Ninja (recommended).
- **MCU (optional)**: `arm-none-eabi-gcc`, OpenOCD/STLink, proper udev rules.
- **Docs (optional)**: Doxygen + Graphviz.

## Host Build (no MCU required)
```bash
cmake -S . -B build-host -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build-host -j
./build-host/examples/example_stm32_stm32g431x
```
You should see:
- Startup banner + board info (header-only board layer),
- Telemetry v1/v2 lines at ~50 Hz,
- (Optional) Command bus over stdin/stdout (adapter).

## Firmware – STM32G431
```bash
cmake -S . -B build-g4 -G Ninja   -DBOARD=stm32g431x   -DINFINITY_BUILD_MCU=ON   -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-gcc.cmake   -DCMAKE_BUILD_TYPE=Release
cmake --build build-g4 --target firmware_stm32 -j
# Artifacts: build-g4/examples/firmware_stm32_stm32g431x.elf/.bin
```
**Flash example (OpenOCD)**:
```bash
openocd -f interface/stlink.cfg -f target/stm32g4x.cfg   -c "program build-g4/examples/firmware_stm32_stm32g431x.elf verify reset exit"
```

## Firmware – Remora (AT32F421)
```bash
cmake -S . -B build-remora -G Ninja   -DBOARD=remora_at32f421   -DINFINITY_BUILD_MCU=ON   -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-gcc.cmake   -DCMAKE_BUILD_TYPE=Release
cmake --build build-remora --target firmware_stm32 -j
# Artifacts: build-remora/examples/firmware_stm32_remora_at32f421.elf/.bin
```
**Flash example** (adjust OpenOCD target for your probe):
```bash
openocd -f openocd/remora_at32f421.cfg   -c "program build-remora/examples/firmware_stm32_remora_at32f421.elf verify reset exit"
```

## Safety-first Bring-up Checklist
1. Power off, verify motor phases A/B/C and sensor wiring.
2. Bench PSU with current limit (1–2 A for first spin tests).
3. Boot: outputs are disarmed; safety + ADC watchdog must be green before arming.
4. `arm` → small `set_iq 0.1` → watch vBus, temp, sound.
5. OL→observer handover after `align + ramp` time; telemetry shows `fe_hz` coming alive.
6. Increase references gradually; watch `svpwm_scale`, temperature, and safety status.

## Docs
- Generate locally:
  ```bash
  doxygen Doxyfile
  # see docs/html/index.html
  ```
- CI publishes Doxygen to GitLab Pages (`public/latest/`).

