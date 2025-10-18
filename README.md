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
• Core FOC control logic
• Math & transformations
• Safety & recovery logic
• UART telemetry + CRC
• STM32 example firmware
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
| Simulation | Host-based testbench builds using `ctest` |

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
├── examples/stm32_firmware/        # STM32 example firmware
├── cmake/                          # CMake config templates
├── docs/                           # Doxygen output (auto-generated)
└── CMakeLists.txt
```

---

## Build Instructions

### Local (Windows / Linux)

```bash
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Debug ..
cmake --build .
ctest --output-on-failure
```

### STM32 Example

```bash
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE=toolchain-stm32.cmake
cmake --build build --target example_stm32
```

---

## GitLab CI/CD Pipeline

The CI/CD process includes:
- Building and testing the core library
- Generating Doxygen documentation
- Publishing documentation to GitLab Pages
- Semantic versioning and changelog generation
- Packaging binaries with CPack

---

## Documentation Deployment

Documentation is generated under `docs/html/`.  
GitLab Pages automatically publishes from the `public/` directory.

If the Doxygen output is missing, the deployment step now **skips gracefully** and does not cause CI failure. Versioned 
documentation (e.g., `/latest`, `/v1.0.0/`) will be deployed automatically once generated.

---

## Slot Racing Integration

The project aims to fully integrate with **Slot Car eCom hardware** as a modern alternative to ESCape32. Unnecessary 
features such as reverse drive and flight ESC telemetry modes are intentionally excluded.

Key goals:
- Realistic safety limits for 12 V slot racing environments
- Deterministic FOC loop timing tuned for car-scale inertia
- Simple telemetry protocol compatible with eCom controller
- Modular HAL for easy porting to STM32G4 / STM32H7 targets

---

## Licensing

Licensed under the **MIT License**. 

Based on the conceptual architecture of [ESCape32 by Neoxic](https://github.com/neoxic/ESCape32). No 
source code or compiled binaries are reused.

---

© 2025 Infinity R&D / SlotRacingClub.com
