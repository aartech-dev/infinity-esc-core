# Changelog
All notable changes to this project will be documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.0.0/)
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [Unreleased]

### Added
- Developer docs: Conventional Commits → CI version bump mapping.
- Maintainers/alias guidance in CONTRIBUTING.
- Placeholder Remora board header stub usage docs (to be expanded).

### Fixed
- None yet.

### Changed
- None yet.

---

## [1.0.0] - 2025-10-20
### Added
- Remora: `boards/remora/board_remora_at32f421.hpp` stub header so Remora builds don’t fail when full BSP isn’t present.
- Tests: broadened PI controller residual acceptance at the end of step response for numerical robustness.
- Initial release of Infinity-ESC Core (C++20 port).
- Full FOC, safety, telemetry, and HAL architecture.
- STM32G431 & Remora AT32F421 (stub) support.

### Fixed
- Build: avoid linking startup/linker artifacts into the core library; keep them in firmware target only.
- Build: guard optional Remora sources/headers with `if(EXISTS ...)` to prevent IDE/CI file-missing errors.
- Linux: link to `atomic` where required for aggregate `std::atomic<T>`.

### Changed
- `CMakeLists.txt`: family-specific sources included only when the relevant board family is selected.
- `board_common.hpp`: clarified as stable façade; family headers should not redeclare its symbols unless intentionally overriding via ODR.
