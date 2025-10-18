# Infinity-ESC Core (C++ Port)

**Infinity-ESC Core** is a clean-room, modern C++20 reimplementation inspired by the original  
[ESCape32 firmware by Neoxic](https://github.com/neoxic/ESCape32).

No source code, binaries, or other files from ESCape32 are included in this repository.  
Only the functional design concepts (FOC control, telemetry, safety logic) have served as a reference.

---

## 🎯 Project Goals

- Build a modular, C++20-based ESC core for BLDC motor control.
- Provide layered architecture for **FOC**, **Safety**, **Telemetry**, and **HW Abstraction**.
- Stay fully compatible with STM32 HAL/LL and other ARM Cortex-M targets.
- Serve as an open-source foundation for the upcoming **Infinity-ESC** project line.
- Maintain strict separation between core logic and vendor-specific peripherals.

---

## 🧩 Architecture Overview

```
src/
 ├── control/     → FOC core, estimator, PID controllers
 ├── safety/      → watchdogs, error states, limits
 ├── telemetry/   → communication abstraction, protocol layer
 ├── hw/          → MCU-specific drivers (HAL/LL)
 └── utils/       → math helpers, logging, configuration

include/
 └── infinity_esc_core/ → public headers
```

---

## ⚙️ Build Instructions

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Debug
make -j$(nproc)
```

The resulting static library `libinfinity_esc_core.a` can be linked into any firmware target.

---

## 🧠 Licensing

- Original project: [ESCape32 (GPLv3)](https://github.com/neoxic/ESCape32)
- This port: **MIT License** (see LICENSE file)

This repository contains **no code** from the original ESCape32,  
and is an **independent reimplementation** written from scratch.

---

## 🧭 Roadmap

1. Define low-level hardware abstraction layer (`hw/`)
2. Implement FOC and estimator modules
3. Introduce Telemetry BLL and communication interfaces
4. Integrate safety and limit monitoring logic
5. Add CMake unit tests and simulation stubs
6. Prepare Infinity-ESC integration via CMake `FetchContent`

---

© 2025 Infinity R&D Group – All rights reserved.
