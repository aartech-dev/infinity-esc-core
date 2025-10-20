# Contributing to Infinity-ESC Core

Thank you for your interest in improving Infinity-ESC Core!  
This document explains the contribution process and coding expectations.

---

## 🧭 Development Workflow

1. **Fork** the repository or create a feature branch from `dev`.
2. Make your changes following the existing folder structure:
  - `src/` → Core implementation
  - `include/` → Public headers
  - `tests/` → Unit tests
  - `examples/` → Firmware / host examples
3. Run all tests locally:
   ```bash
   mkdir -p build && cd build
   cmake -DCMAKE_BUILD_TYPE=Debug ..
   cmake --build .
   ctest --output-on-failure
   ```
4. Update documentation (if necessary) and confirm Doxygen builds.
5. Commit using conventional commit style:
   ```
   feat(control): add torque limiter smoothing
   fix(safety): correct debounce threshold logic
   docs(readme): clarify Remora board mapping
   ```
6. Push to your fork or branch, and open a **Merge Request**.

---

## 🧪 Testing Guidelines

- All new modules must include a test under `tests/`.
- Use simple `assert`-based smoke tests (no external frameworks).
- Tolerances in control algorithms should consider numerical drift.

---

## 🧰 Coding Standards

- **C++20** only, no dynamic allocation in control loops.
- Use **RAII**, **constexpr**, and **namespaces**.
- English-only comments (`// English comments always`).
- Follow existing file structure and indentation style.
- Keep functions **short and deterministic**.

---

## 🧩 Licensing

All contributions are under the **MIT License**, identical to the core repository license.

---

## 📦 Releasing

Maintainers trigger releases via GitLab CI.  
Semantic versioning is used:

- **MAJOR** — incompatible API changes
- **MINOR** — backward-compatible features
- **PATCH** — backward-compatible bug fixes

---

## 🧑‍💻 Maintainers

| Name                          | Role | Contact |
|-------------------------------|------|----------|
| Infinity R&D / SlotRacingClub | Core Maintainer | support@slotracingclub.com |
| Jan Theon                     | Lead Architect | — |

---

_Updated: 2025-10-20_
