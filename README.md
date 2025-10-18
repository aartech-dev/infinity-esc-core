# Infinity-ESC Core (C++ Port)

**Infinity-ESC Core** is a **modular, clean-room, modern C++20 reimplementation** inspired by the open-source project  
[ESCape32 by Neoxic](https://github.com/neoxic/ESCape32).

It provides the foundational logic for a next-generation **electronic speed controller (ESC)** core targeting STM32-based
systems, focusing on flexibility, safety, and deterministic real-time control.

This repository contains **no source code, binaries, or derived files** from ESCape32.  
Only the *functional architecture concepts* — such as Field-Oriented Control (FOC), telemetry communication, and
safety-state management — have served as a conceptual reference.

---

## Overview

| Component            | Description |
|----------------------|-------------|
| **Core Library**     | Hardware-independent ESC logic written in modern C++ |
| **Telemetry Module** | UART/CAN communication, CRC-protected framing |
| **Safety Engine**    | State management, fault handling, and recovery |
| **Math Layer**       | DQ/Clarke/Park transforms and numeric utilities |
| **HAL Layer**        | Abstraction layer for STM32 peripherals |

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

## GitLab CI/CD

The pipeline includes:
- Build and test stages
- Doxygen documentation
- GitLab Pages publication
- Semantic versioning and changelog generation
- CPack-based binary packaging and release upload

---

## Licensing

Licensed under the **MIT License**.  
Ported and reimplemented from conceptual design of [ESCape32 by Neoxic](https://github.com/neoxic/ESCape32).  
No source code or binaries from that project are used.

---

© 2025 Infinity R&D / SlotRacingClub.com
