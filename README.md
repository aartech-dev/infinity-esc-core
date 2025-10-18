# Infinity-ESC Core (C++ Port)

**Infinity-ESC Core** is a **modular, modern C++20 clean-room reimplementation** inspired by the open-source project  
[ESCape32 by Neoxic](https://github.com/neoxic/ESCape32).

It provides the core control logic for next-generation **electronic speed controllers (ESC)** used in high-precision slot racing,  
targeting STM32-based systems. The design emphasizes **determinism, safety, and configurability**.

This repository contains **no code, binaries, or derived artifacts** from ESCape32.  
Only functional and algorithmic concepts (e.g., FOC, safety, telemetry) serve as references.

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

If the Doxygen output is missing, the deployment step now **skips gracefully** and does not cause CI failure.  
Versioned documentation (e.g., `/latest`, `/v1.0.0/`) will be deployed automatically once generated.

---

## Slot Racing Integration

The project aims to fully integrate with **Slot Car eCom hardware** as a modern alternative to ESCape32.  
Unnecessary features such as reverse drive and flight ESC telemetry modes are intentionally excluded.

Key goals:
- Realistic safety limits for 12 V slot racing environments
- Deterministic FOC loop timing tuned for car-scale inertia
- Simple telemetry protocol compatible with eCom controller
- Modular HAL for easy porting to STM32G4 / STM32H7 targets

---

## Licensing

Licensed under the **MIT License**.  
Based on conceptual architecture of [ESCape32 by Neoxic](https://github.com/neoxic/ESCape32).  
No source code or compiled binaries are reused.

---

© 2025 Infinity R&D / SlotRacingClub.com
