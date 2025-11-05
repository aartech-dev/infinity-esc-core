
# Developer Guide – Infinity‑ESC Core v1.1.0

## Overview
**Infinity‑ESC Core** is a modular, dual‑licensed (MIT / Infinity R&D License) C++20 firmware base for advanced BLDC control.  
It supports deterministic, cross‑platform builds for both MCU targets and host simulations.  
All components are built, tested, and released through a unified **Docker builder pipeline**.

---

## Repository Structure
```
infinity‑esc‑core/
 ├── include/              # Public headers (API surface)
 │   └── inf_esc_core/
 ├── src/                  # Source code (control, hw, telemetry, utils)
 ├── boards/               # Hardware overlays (Remora, STM32G4, MidAmerica)
 ├── docs/                 # Documentation and developer materials
 ├── CMakeLists.txt        # Root configuration
 ├── LICENSE               # MIT license
 ├── LICENSE.FI            # Infinity dual‑license supplement (Finnish)
 └── README.md             # Project overview
```

---

## Build Methods

### 🧱 A) Docker (Recommended)

The official and preferred method for both development and release builds.

#### Git‑based build (CI‑equivalent)
```bash
docker run --rm -it   -e SOURCE_MODE=git   -e SOURCE_REF=v1.1.0   -e BOARDS=boards/remora/v10   -e BUILD_MODES=standard   -v "$(pwd)/out:/output"   slotracingclub/infinity:builder-esc-latest
```

#### Local source build (developer mode)
```bash
docker run --rm -it   -e SOURCE_MODE=local   -e BOARDS=boards/remora/v10   -e BUILD_MODES=performance   -v "$(pwd):/mnt/local:ro"   -v "$(pwd)/out:/output"   slotracingclub/infinity:builder-esc-latest
```

Artifacts appear under `out/firmware/` (`.elf`, `.bin`, `.map`, `.log`).

> 🧩 For parameter documentation, refer to [`docs/docker/README.md`](docs/docker/README.md).

---

### 🧰 B) Native Build (Advanced)

For developers who prefer full control and custom toolchains.  
Only for experimentation — not used for official CI/CD builds.

**Windows 11 / CLion + MinGW:**
```bash
git clone https://gitlab.com/slotracing/infinity-racing/infinity-esc-core.git
cd infinity-esc-core
mkdir build && cd build
cmake -G "MinGW Makefiles" ..
mingw32-make
ctest --output-on-failure
```

**Linux / macOS:**
```bash
cmake -S . -B build -G Ninja
cmake --build build -j
ctest --output-on-failure
```

---

## CI/CD Integration

GitLab CI/CD uses the same container (`slotracingclub/infinity:builder-esc-latest`):

```yaml
stages: [build, test, release]

build:
   stage: build
   image: slotracingclub/infinity:builder-esc-latest
   script:
      - docker run --rm -e SOURCE_MODE=git -e SOURCE_REF=$CI_COMMIT_REF_NAME         -e BUILD_MODES=performance -e BOARDS=boards/remora/v12         -v "$(pwd)/out:/output" slotracingclub/infinity:builder-esc-latest

test:
   stage: test
   script:
      - ctest --output-on-failure
```

This guarantees reproducible builds across developer machines and CI pipelines.

---

## License and Contributions
For licensing details, see LICENSE and LICENSE.FI in the project root.

When contributing:
- Use **English** for all code, comments, and commit messages.
- Keep project structure intact (`src/`, `include/`, `boards/`, `tests/`).
- Run unit tests and confirm Docker build passes before merging.

---

## Quick Reference

| Component | Header | Purpose |
|------------|---------|----------|
| **FocCore** | `foc_core.hpp` | Field‑Oriented Control loop |
| **Estimator** | `estimator.hpp` | Rotor angle and speed observer |
| **Safety** | `safety.hpp` | Fault supervision & recovery |
| **Telemetry** | `telemetry_core.hpp` | Communication and command bus |
| **HAL / Drivers** | `hal_stm32.hpp`, `hal_at32.hpp` | Hardware abstraction layer |
| **Math Utils** | `math.hpp` | Transforms, filters, helpers |

---

**Infinity ESC Core v1.1.0** — developed by *Infinity R&D / SlotRacingClub*  
Official repository: [gitlab.com/slotracing/infinity‑racing/infinity‑esc‑core](https://gitlab.com/slotracing/infinity-racing/infinity-esc-core)
