# Contributing to Infinity-ESC Core

Thank you for your interest in improving Infinity-ESC Core!
This document explains the contribution process, coding expectations, and how our CI-based semantic versioning reacts to commit messages.

---

## 🧭 Development Workflow

1. **Branch from `dev`** (or fork), never from `main` for feature work.
2. Keep the existing layout:
  - `src/` → Core implementation
  - `include/` → Public headers
  - `tests/` → Unit tests (assert-based, no external frameworks)
  - `examples/` → Firmware / host examples
3. Build & run tests locally:
   ```bash
   mkdir -p build && cd build
   cmake -DCMAKE_BUILD_TYPE=Debug ..
   cmake --build .
   ctest --output-on-failure
   ```
4. Update docs when relevant. Ensure **Doxygen** runs (locally or via CI).
5. Use **Conventional Commits** (see below) so CI can auto-bump the version.
6. Push and open a **Merge Request** against `dev`.

---

## 🧪 Testing Guidelines

- New modules must include a test under `tests/`.
- Prefer small, deterministic tests with clear tolerances (control algorithms can have small numerical drift).
- Avoid long-running tests; keep total CI runtime low.

---

## 🧰 Coding Standards

- **C++20**, no dynamic allocation in tight control loops.
- Use **RAII**, **constexpr**, **namespaces**, and avoid global mutable state.
- **English-only comments** across all code.
- Follow the existing style for includes, formatting, and directory layout.

---

## 🪪 Name / Identity in Docs

You may appear under an **alias/handle** rather than a legal name.
Example in `MAINTAINERS` or `README`:
```
Jan "JT" Theon (alias) — Lead Architect
```
Alternatively, use only the organization contact if you prefer anonymity.

---

## 🏷️ Conventional Commits → CI Version Bumps

Our GitLab CI parses commit messages since the last tag to determine the next version:

- **MAJOR** bump if:
  - The commit **subject or body** contains the word **"breaking"** (case-insensitive), or
  - You use the **bang** form, e.g. `feat!:`, `refactor!:`, etc.
- **MINOR** bump if:
  - There is at least one commit with a subject starting with `feat` (e.g., `feat(control): add torque limiter`).
- **PATCH** bump if:
  - There is at least one commit with a subject starting with `fix` (e.g., `fix(safety): debounce threshold`).

> Tip (JetBrains/CLion AI Commit Assistant):
> Make sure the *first token* of the subject is exactly `feat`, `fix`, or add `!` after the type for breaking changes. Examples:
> - `feat(telemetry): add v2 framer`
> - `fix(build): link libatomic on Linux`
> - `feat!(api): remove legacy PI constructor` (MAJOR)

The logic matches our `.gitlab-ci.yml` release job (grep-based detection).

---

## 🚀 Release Flow (CI)

1. MRs are merged into `dev`.
2. When `dev` is considered stable, it's fast-forward merged to `main`.
3. The **release job** on `main`:
  - Computes the next version from commit messages since the last tag.
  - Builds CPack artifacts.
  - Updates `CHANGELOG.md`.
  - Tags the repo (`vX.Y.Z`) and publishes a GitLab Release with assets.

Manual intervention is minimal; ensure your commit messages are well-formed.

---

## 🧩 Licensing

All contributions are under the **MIT License**, identical to the repository license.

---

## 🧑‍💻 Maintainers

| Name / Alias                     | Role             | Contact                       |
|----------------------------------|------------------|-------------------------------|
| Infinity R&D / SlotRacingClub    | Core Maintainer  | support@slotracingclub.com    |
| Jan "JT" Theon (alias)           | Lead Architect   | —                             |

_Last updated: 2025-10-20_
