# Changelog
All notable changes to this project will be documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.0.0/)
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [Unreleased]

### Added
- Telemetry V2 command parsing improvements
- New `tests/test_pi.cpp` for robust anti-windup validation
- GitLab CI pipeline with full build/test/docs/release stages

### Fixed
- PI residual tolerance issue in unit test
- `board_common.hpp` include paths for Remora

### Changed
- `test_pi.cpp` rewritten with stronger numerical invariants
- CI test artifact path unified (`build/Testing/**/Test.xml`)

---

## [1.0.0] - 2025-10-20
### Added
- Initial release of Infinity-ESC Core (C++20 port)
- Full FOC, safety, telemetry, and HAL architecture
- STM32G431 & Remora AT32F421 support
