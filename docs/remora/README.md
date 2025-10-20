# Remora (AT32F421) Support

Remora/AT32F421 board support provides a compact, low-cost ESC target with full safety, telemetry, and observer-based control.

## Build
```bash
cmake -S . -B build-remora -G Ninja   -DBOARD=remora_at32f421   -DINFINITY_BUILD_MCU=ON   -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-gcc.cmake   -DCMAKE_BUILD_TYPE=Release
cmake --build build-remora --target firmware_stm32 -j
```
Artifacts:
- `build-remora/examples/firmware_stm32_remora_at32f421.elf`
- `build-remora/examples/firmware_stm32_remora_at32f421.bin`

## Flash
Use OpenOCD (or your preferred flasher):
```bash
openocd -f openocd/remora_at32f421.cfg   -c "program build-remora/examples/firmware_stm32_remora_at32f421.elf verify reset exit"
```

## UART & Telemetry
- Default `115200 8N1`. See `examples/stm32_firmware/uart_adapter.*`.
- Telemetry v1/v2 lines include safety, vBus, temp, angle/speed, PI outputs, and SVPWM scale.
- Command bus (if enabled by adapter): `arm`, `disarm`, `set_iq <val>`, `set_id <val>`, `status`.

## Current Sense & ADC
- Default mapping and gains live in `boards/remora/board_current_sense_defaults.cpp`.
- `current_sense_init(config, /*auto_cal*/true)` runs an offset calibration at boot.
- `adc_watchdog` protects raw ranges for IA/IB/VBUS; tripping disarms outputs.

## Safety (BKIN/FAULT)
- `hal::pwm_config_bkin(enable=true, active_high=...)` and `hal::pwm_fault_active()` must reflect your wiring.
- Latching and clear flow: `safety_clear_latched()` and `adcwd_clear()` on operator command.

## Handover (OL → Observer)
- `OpenLoopAngle`: align hold (`f_align_s`, `align_theta`) then ramp (`f_ramp_s`, `fe_target_hz`).
- Handover to `VoltageModelPLL` after OL time has elapsed and vBus is valid.

## Known-good Defaults
- Start with low currents; watch `TelemetryV2` (`fe_hz`, `theta_e_rad`, `svpwm_scale`, `temp_C`, `vbus_V`).
- Ensure observer params match motor constants for stable lock.

## Troubleshooting
- No UART output: check pins/baud and `boards/remora` UART config.
- Safety latched immediately: ADC ranges wrong or BKIN asserted.
- Wobbling at handover: adjust ramp time or observer gains.
