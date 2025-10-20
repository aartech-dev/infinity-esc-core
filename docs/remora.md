# Remora ESC – Bring-Up with Infinity-ESC Core

This document describes how to build, flash, and test the **Remora ESC** using the Infinity‑ESC Core firmware base.

---

## 1. Build Targets

Remora support is available under the target:
```
-DBOARD=remora_at32f421
```
For a bare‑metal (MCU) build, also enable:
```
-DINFINITY_BUILD_MCU=ON
```

### Example build command
```bash
cmake -S . -B build -DBOARD=remora_at32f421 -DINFINITY_BUILD_MCU=ON
cmake --build build --target firmware_stm32
```

> The build requires `startup_at32f421.s` and `at32f421_flash.ld` under the `cmake/` directory.

---

## 2. Safety Notice

When flashing the ESC via Wi‑Fi or UART, **disconnect the motor** or use a **clamp fixture**.  
Unintended PWM output may spin the motor during boot or flashing.

---

## 3. Electrical Mapping (to be confirmed)

| Function | MCU Peripheral | Notes |
|-----------|----------------|-------|
| PWM (U/V/W) | TIM1 CH1/CH2/CH3 + complementary outputs | 20 kHz, deadtime ≈ 300 ns |
| ADC Ia/Ib | ADC1 CH0/CH1 | phase current sensors |
| ADC VBUS  | ADC1 CH2 | voltage divider (update scaling in `hal_at32f421.cpp`) |
| ADC Temp  | ADC1 CH3 | NTC/PT sensor |
| UART (eCom) | USART2 TX/RX | 115 200 baud |
| Fault | BKIN/COMP | hardware fast trip line |

---

## 4. Calibration & Start‑up

- On boot, the firmware automatically performs current‑offset calibration while outputs are **disarmed**.
- Use the UART command bus to interact with the controller:
  ```
  ARM
  STOP
  STATUS
  SET_IQ 0.5
  ```
- These commands can be tested over a USB‑UART adapter or Wi‑Fi link.

---

## 5. Configuration Parameters (typical defaults)

| Parameter | Value | Description |
|------------|--------|-------------|
| PWM Frequency | 20 kHz | switching frequency |
| Deadtime | 300 ns | complementary MOSFET delay |
| Rshunt | 1 mΩ | phase current shunt |
| Gain | 20× | amplifier gain |
| VBUS Divider | 100 kΩ / 4.7 kΩ | voltage measurement divider |
| Temperature | NTC 10 k, B≈3950 | thermal input sensor |

All values are placeholders until the Remora schematic is verified.

---

## 6. Firmware Components

| Path | Description |
|------|-------------|
| `boards/remora/board_remora.hpp` | pin and peripheral mapping |
| `boards/remora/board_current_sense_defaults.cpp` | current‑sense and calibration defaults |
| `src/hw/hal_at32f421.cpp` | hardware abstraction backend (AT32F421) |
| `cmake/Boards.cmake` | build target linkage for startup and linker scripts |

---

## 7. Next Steps

- Verify Rshunt/gain, VBUS divider, and temperature sensor constants.
- Replace placeholder startup and linker scripts with Remora‑specific ones.
- Populate HAL functions in `hal_at32f421.cpp` with AT32 peripheral init code.
- Optionally extend telemetry to output ESCape32‑compatible fields.

---

**Infinity‑ESC Core**  
Remora hardware integration draft – © 2025 SlotRacingClub / Infinity R&D
