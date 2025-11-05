# Infinity-ESC Core (C++ Port)

**Infinity-ESC Core** is a **modular, modern C++20 clean-room reimplementation** inspired by the open-source
project [ESCape32 by Neoxic](https://github.com/neoxic/ESCape32).

It provides the core control logic for next-generation **electronic speed controllers (ESC)** used in high-precision
slot racing, targeting STM32-based systems. The design emphasizes **determinism, safety, and configurability**.

This repository contains **no code, binaries, or derived artifacts** from ESCape32. Only functional
and algorithmic concepts (e.g., FOC, safety, telemetry) serve as references.

**Infinity-ESC Core** is designed for STM32 microcontrollers and compatible open hardware. It serves as both:
- **standalone firmware** for hobbyist and research use (open hardware ESCs, slot cars, robotics, etc.), and
- the **foundation layer** for the proprietary Infinity-ESC firmware used in professional racing and industrial ESC controllers.

Developed by **Infinity R&D / SlotRacingClub**, the project aims to unify open community-driven ESC development while ensuring full compatibility with the commercial Infinity-ESC ecosystem.

> **Version**: v1.1 (ongoing maintenance). Patch releases may follow as track testing proceeds.
> **Credits**: Thanks to the open community and to **Adrian Blakey** (Remora / eCom). Conceptual inspiration from **Neoxic’s ESCape32**; no source or binaries are reused.

---

## Issue Tracking & Roadmap (Live in JIRA)

All issues, features, bugs, and roadmap items are **tracked in JIRA** (live, source of truth).  
Use the following project:

- **ESCCORE** – Infinity-ESC Core (open): https://slotracing.atlassian.net/browse/ESCCORE

> Pull requests / commits should reference a JIRA key in the branch or commit message (e.g., `ESCCORE-123: fix PWM timing`).

The historical high-level roadmap that used to live in Markdown is preserved below for context, but **all ongoing planning has moved to JIRA**.

---

## Overview

| Component            | Description |
|----------------------|-------------|
| **Core Library**     | Hardware-independent ESC logic written in modern C++ |
| **Telemetry Module** | UART/CAN communication layer with CRC-protected framing |
| **Safety Engine**    | Fault detection, limit supervision, and recovery logic |
| **Math Layer**       | DQ/Clarke/Park transforms and numeric utilities |
| **HAL Layer**        | MCU abstraction for STM32/AT32 peripherals |

> **FOC availability:** FOC is enabled on MCUs that support the required timers/ADCs and real-time budget. **AT32F421/Remora targets currently run 6-step** (with optional 12-step planned). **STM32G4** targets run FOC in the 1.x line. See the matrix below.

---

## Support Matrix (v1.1)

| Target Board/Family      | Control Method | Status in v1.1 | Notes |
|--------------------------|----------------|----------------|-------|
| **Remora v1.0 / v1.2 (AT32F421)** | 6‑step | **Supported** | Optional FET profile binding; telemetry v1/v2; FOC not enabled on AT32F421. |
| **Remora v2.0**          | 6‑step | **Experimental** | Electrical details incomplete; use at your own risk. |
| **STM32G431x**           | FOC (SVPWM) | **Supported** | Production‑grade example for FOC. |
| **12‑step (Remora)**     | 12‑step | **Planned v1.2.0** | Implementation pending. |
| **Autobrake**            | Feature | **Planned v1.2.0** | Common in slot racing boards; to be added. |

> The **stm32g4** and **streaming** documentation sets are marked **outdated** for v1.1 and will be updated in **v1.2.0** alongside 12‑step and autobrake work.

---

## Architecture Overview

```
Open Source Layer:
──────────────────────────────────────────
Infinity-ESC Core (MIT License)
──────────────────────────────────────────
• FOC control & math layer (where MCU supports it)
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

---

## Build & Flash (Pointers)

The **official** way to build firmware is via Docker builder images. See **docs/docker/README.md**.  
Manual toolchains are possible for developers but are not the supported path.

Quick links:
- **Getting Started**: docs/GETTING_STARTED.md (Docker workflows and safe bring-up)
- **Remora (AT32F421)**: docs/remora/README.md (board specifics, FET profiles)
- **STM32G4 (G431)**: docs/stm32g4/README.md (**Outdated in v1.1; will be revised in v1.2.0**)
- **Telemetry**: docs/streaming/README.md and docs/TELEMETRY_PROTOCOL.md (**New revisions planned for v1.2.0**)

---

## Repository Structure

```
infinity-esc-core/
├── include/inf_esc_core/          # Public headers
├── src/                           # Implementation files
├── tests/                         # Unit tests
├── examples/stm32_firmware/       # Firmware example targets
├── boards/                        # Board-specific configuration
├── docs/                          # Doxygen + Markdown documentation
├── docker/                        # Official builder images (recommended path)
└── CMakeLists.txt
```

---

## CI/CD Summary

- ✅ Build and test core logic on host
- ✅ Build Remora and STM32 firmware via Docker
- ✅ Generate Doxygen and deploy via GitLab Pages
- ✅ Automated semantic versioning and changelog
- ✅ Binary packaging with CPack

---

## Documentation Index

- [**Getting Started**](docs/GETTING_STARTED.md)
- [**Docker (official path)**](docs/docker/README.md)
- [**Remora (AT32F421)**](docs/remora/README.md)
- [**STM32G4 (G431)**](docs/stm32g4/README.md) — *Outdated in v1.1; updating in v1.2.0*
- [**Telemetry Streaming**](docs/streaming/README.md) — *Outdated in v1.1; updating in v1.2.0*
- [**Telemetry Protocol**](docs/TELEMETRY_PROTOCOL.md) — *Updating in v1.2.0*
- **JIRA**: https://slotracing.atlassian.net/browse/ESCCORE
- **API Reference (Doxygen)**: docs/html/index.html (published via Pages)

---

## Compatibility and Use Cases

The Infinity-ESC Core can be integrated into various projects, such as:

| Use Case | Example |
|-----------|---------|
| Slot Racing | Adrian Blakey’s Remora / eCom stack |
| DIY ESC builds | STM32G4/H7 custom boards |
| Educational Robotics | University / TKI research projects |
| Simulation | Host builds with `ctest` for algorithm validation |

It can fully replace an ESC firmware core in compatible hardware setups, providing a modern, modular, and testable codebase while maintaining simple UART telemetry communication.

---

## Legacy Roadmap Snapshot (read-only)

> **Note:** The live roadmap has moved to JIRA. The table below is a static snapshot for historical context only.

- 2025 Q3: Community release milestones (M1–M5)
- 2025 Q4: Integration phase (M6–M8)
- 2026 H1: Ecosystem expansion (M9–M11)

---

## License

Dual-licensed: **MIT** (international) and **Infinity Dual License for Finland**.  
See `LICENSE` and `LICENSE.FI` in the project root for the full terms.

© 2025 Infinity R&D / SlotRacingClub
