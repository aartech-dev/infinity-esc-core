# Developer Guide – Infinity‑ESC Core

## Overview
**Infinity‑ESC Core** is a modern, modular C++20 firmware base for BLDC motor control.  
It provides clean, testable abstractions for Field‑Oriented Control (FOC), telemetry,
hardware access, and safety management. The project is fully cross‑platform and can be
built both on MCU toolchains and desktop environments (Windows 11, Linux, macOS).

---

## Repository Structure
```
infinity‑esc‑core/
 ├── include/              # Public headers (API surface)
 │   └── infinity_esc_core/
 ├── src/                  # Source code (control, hw, telemetry, utils)
 ├── tests/                # Lightweight unit tests
 ├── docs/                 # Documentation and developer materials
 ├── CMakeLists.txt        # Build configuration
 ├── LICENSE               # MIT License
 └── README.md             # Project overview
```

---

## Build Instructions (Windows 11)

### 🧰 Prerequisites
- **CLion 2024+** or **Visual Studio Code** (optional)
- **CMake 3.26+**
- **MinGW / MSYS2** or **Microsoft Build Tools 2022**
- **Git** (for cloning the repository)

### 🧱 Steps (CLion + MinGW)
1. Clone repository:
   ```bash
   git clone https://gitlab.com/slotracing/infinity-racing/infinity-esc-core.git
   ```
2. Open the project folder in **CLion**.
3. Wait for *CMake project reload* prompt and click **Fix / Reload**.
4. Select the toolchain: *MinGW 64‑bit*.
5. Build using **Build → Build All**.
6. Run the math and FOC tests using **Run → Run All Tests**.

### ⚙️ Alternative (Manual MSYS2 / Command Line)
```bash
cd path\to\infinity-esc-core
mkdir build && cd build
cmake -G "MinGW Makefiles" ..
mingw32-make
ctest -C Debug --output-on-failure
```

### 🪟 Using MSVC (NMake Makefiles)
```powershell
mkdir build
cd build
cmake -G "NMake Makefiles" ..
nmake
ctest -C Debug --output-on-failure
```

---

## Running Tests
Two unit test targets are provided:

| Target | Purpose | Example Output |
|---------|----------|----------------|
| **test_math** | Validates Clarke/Park and filters | `[Test] Math utilities... passed: 3 failed: 0` |
| **test_foc**  | Verifies basic FOC behavior and stability | `[Test] FOC core behavior...` |

To run from terminal:
```bash
ctest --output-on-failure
```
or directly inside CLion.

---

## CI/CD Integration
The project can be tested automatically with GitLab CI using:
```yaml
stages:
  - build
  - test

build:
  stage: build
  script:
    - cmake -Bbuild -G "MinGW Makefiles"
    - cmake --build build

test:
  stage: test
  script:
    - cd build
    - ctest --output-on-failure
```
This ensures math/control logic stays deterministic across toolchains.

---

## License and Contributions
Licensed under the **MIT License** © 2025 Infinity R&D – [slotracingclub.com](https://slotracingclub.com)

When contributing:
- Use English for all code and comments.
- Follow existing folder conventions (`src/`, `include/`, `tests/`).
- Run all unit tests before committing.

---

## Quick Reference
| Component | Header | Purpose |
|------------|---------|----------|
| **FocCore** | `foc_core.hpp` | Field‑Oriented Control loop |
| **Estimator** | `estimator.hpp` | Rotor angle / speed estimation |
| **Safety** | `safety.hpp` | Fault supervision & recovery |
| **TelemetryCore** | `telemetry_core.hpp` | Communication / commands |
| **HAL / Drivers** | `hal_stm32.hpp`, `drivers.hpp` | Hardware abstraction layer |
| **Math Utils** | `math.hpp` | Transforms, filters, helpers |

---

### End of Document
