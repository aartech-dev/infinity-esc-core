# Infinity-ESC Core (C++ Port)

**Infinity-ESC Core** is a **modular, modern C++20 clean-room reimplementation** inspired by the open-source 
project [ESCape32 by Neoxic](https://github.com/neoxic/ESCape32).

It provides the core control logic for next-generation **electronic speed controllers (ESC)** used in high-precision 
slot racing, targeting STM32-based systems. The design emphasizes **determinism, safety, and configurability**.

This repository contains **no code, binaries, or derived artifacts** from ESCape32. Only functional 
and algorithmic concepts (e.g., FOC, safety, telemetry) serve as references.

**Infinity-ESC Core** is designed for STM32 microcontrollers and compatible open hardware. It serves as both:
- a **standalone firmware** for hobbyist and research use (open hardware ESCs, slot cars, robotics, etc.), and
- the **foundation layer** for the proprietary Infinity-ESC firmware used in professional racing and industrial ESC controllers.

Developed by **Infinity R&D / SlotRacingClub**, the project aims to unify open community-driven ESC development while ensuring full compatibility with the commercial Infinity-ESC ecosystem.

---

## Overview

| Component            | Description |
|----------------------|-------------|
| **Core Library**     | Hardware-independent ESC logic written in modern C++ |
| **Telemetry Module** | UART/CAN communication layer with CRC-protected framing |
| **Safety Engine**    | Fault detection, limit supervision, and recovery logic |
| **Math Layer**       | DQ/Clarke/Park transforms and numeric utilities |
| **HAL Layer**        | MCU abstraction for STM32 peripherals |

---

## Architecture Overview

```
Open Source Layer:
──────────────────────────────────────────
Infinity-ESC Core (MIT License)
──────────────────────────────────────────
• FOC control & math layer
• Safety & fault management
• Telemetry / UART protocol
• STM32 & Remora examples
• GitLab CI/CD + Doxygen
──────────────────────────────────────────

Proprietary Layer:
──────────────────────────────────────────
Infinity-ESC (Commercial License)
──────────────────────────────────────────
• Hybrid sensor models
• CAN & BLE telemetry
• Bootloader + Flash manager
• GUI & tuning tools
──────────────────────────────────────────
```

This modular structure allows the open-source community to use and improve the control core freely while enabling Infinity’s commercial line to build on top of the same foundation.

## Compatibility and Use Cases

The Infinity-ESC Core can be integrated into various projects, such as:

| Use Case | Example |
|-----------|----------|
| Slot Racing | [Slot-Car eCom by Adrian Blakey](https://github.com/adrianblakey/slot-car-ecom) |
| DIY ESC builds | STM32G4/H7 custom boards |
| Educational Robotics | University / TKI research projects |
| Simulation | Host builds with `ctest` for algorithm validation |

It can fully replace the ESCape32 firmware core in compatible hardware setups, providing modern, modular and testable codebase while maintaining simple UART telemetry communication.

## Project Roadmap (Summary)

| Phase | Focus | Status |
|--------|--------|--------|
| 1 | Foundation setup & repo structure | ✅ Done |
| 2 | Math & HAL abstractions | ✅ Done |
| 3 | Control core & FOC implementation | ✅ Done |
| 4 | Safety & Telemetry modules | ✅ Done |
| 5 | CI/CD & Build integration | ✅ Done |
| 6 | Packaging & Release automation | ✅ Done |
| 7 | Documentation deployment | 🟡 In progress |
| 8 | Open community firmware release | 🟡 In progress |
| 9 | Infinity-ESC Pro integration | 🟡 In progress |

---

## Repository Structure

```
infinity-esc-core/
├── include/infinity_esc_core/      # Public headers
├── src/                            # Implementation files
├── tests/                          # Unit tests
├── examples/stm32_firmware/        # STM32 firmware example
├── boards/                         # Board-specific configuration
├── cmake/                          # CMake toolchain and helpers
├── docs/                           # Doxygen + Markdown documentation
└── CMakeLists.txt
```

---

## Build Instructions

### Host Build
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j
./build/examples/example_stm32_stm32g431x
```

### MCU Firmware Build (STM32G4)
```bash
cmake -S . -B build-g4 -G Ninja   -DBOARD=stm32g431x   -DINFINITY_BUILD_MCU=ON   -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-gcc.cmake   -DCMAKE_BUILD_TYPE=Release
cmake --build build-g4 --target firmware_stm32 -j
```

### Documentation
```bash
doxygen Doxyfile
# Output: docs/html/index.html
```
---

## Highlights
- **C++20**: namespaces, RAII, constexpr, atomics, templates.
- **Control**: FOC core, SVPWM, PI controllers, limiters, open-loop angle, observer (voltage model + PLL).
- **Safety**: debounced watchdogs + state-machine fault system.
- **HAL**: STM32/AT32 abstraction with unified API.
- **Telemetry**: CRC protected, dual-format UART and future CAN stream.
- **Build**: CMake + unit tests + GitLab CI, host and MCU targets.
- **Docs**: Doxygen (API) + Markdown (guides), published via GitLab Pages.

## Documentation Index

- [**Getting Started**](docs/getting-started.md)
- [**Remora (AT32F421)**](docs/remora/README.md)
- [**STM32G4 (G431)**](docs/stm32g4/README.md)
- [**Telemetry Streaming / AI**](docs/streaming/README.md)
- [**API Reference (Doxygen)**](docs/html/index.html)

---

## CI/CD Pipeline Summary

- ✅ Build and test core logic on host
- ✅ Build STM32 and Remora firmware
- ✅ Generate Doxygen and deploy via GitLab Pages
- ✅ Automated semantic versioning and changelog
- ✅ Binary packaging with CPack

---

## Documentation Deployment

Documentation is generated under `docs/html/`.  
GitLab Pages automatically publishes from the `public/` directory.

If the Doxygen output is missing, the deployment step now **skips gracefully** and does not cause CI failure. Versioned 
documentation (e.g., `/latest`, `/v1.0.0/`) will be deployed automatically once generated.

---

## Slot Racing Integration

Infinity-ESC Core aims to deliver a realistic, high-performance ESC solution tuned for 12 V slot racing systems.  
The firmware emphasizes predictable torque response, safety, and smooth FOC handover behavior.

**Key properties:**
- Safe-current control and BKIN cutoff under 2 µs.
- Deterministic 10 kHz control frequency.
- Live telemetry via UART and optional Kafka bridge.
- Full integration into Infinity Racing’s professional line.

---

## Licensing

Licensed under the **MIT License**. 

Based on the conceptual architecture of [ESCape32 by Neoxic](https://github.com/neoxic/ESCape32). No 
source code or compiled binaries are reused.

---

© 2025 Infinity R&D / SlotRacingClub.com
