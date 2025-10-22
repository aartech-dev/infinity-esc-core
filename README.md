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

## Issue Tracking & Roadmap (Live in JIRA)

All issues, features, bugs, and roadmap items are **tracked in JIRA** (live, source of truth).  
Use the following projects:

- **CORE** – Infinity-ESC Core (open): `https://slotracing.atlassian.net/browse/CORE`

> Pull requests / commits should reference a JIRA key in the branch or commit message (e.g., `CORE-123: fix PWM timing`).

The historical high-level roadmap that used to live in Markdown is preserved below for context, but **all ongoing planning has moved to JIRA**.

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

It can fully replace the ESCape32 firmware core in compatible hardware setups, providing modern, modular, and testable codebase while maintaining simple UART telemetry communication.

## Legacy Roadmap Snapshot (read-only)

> **Note:** The live roadmap has moved to JIRA. The table below is a static snapshot for historical context only (as of 2025-10-22).

- 2025 Q3: Community release milestones (M1–M5)
- 2025 Q4: Integration phase (M6–M8)
- 2026 H1: Ecosystem expansion (M9–M11)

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
- **Safety**: debounced watchdogs and state-machine fault system.
- **HAL**: STM32/AT32 abstraction with unified API.
- **Telemetry**: CRC protected, dual-format UART and future CAN stream.
- **Build**: CMake + unit tests + GitLab CI, host, and MCU targets.
- **Docs**: Doxygen (API) + Markdown (guides), published via GitLab Pages.

## Documentation Index

- [**Getting Started**](docs/getting-started.md)
- [**Remora (AT32F421)**](docs/remora/README.md)
- [**STM32G4 (G431)**](docs/stm32g4/README.md)
- [**Telemetry Streaming / AI**](docs/streaming/README.md)
- **JIRA**: `https://slotracing.atlassian.net/browse/CORE/browse/CORE`
- **API Reference (Doxygen)**: `docs/html/index.html` (published via Pages)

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
GitLab Pages publishes from the `public/` directory. If Doxygen output is missing, deployment step skips gracefully.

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

Based on the conceptual architecture of [ESCape32 by Neoxic](https://github.com/neoxic/ESCape32). No source code or compiled binaries are reused.

---

© 2025 Infinity R&D / SlotRacingClub.com