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
- Telemetry V2 command parsing improvements
- New `tests/test_pi.cpp` for robust anti-windup validation
- GitLab CI pipeline with full build/test/docs/release stages

### Fixed
- PI residual tolerance in unit test (stability across toolchains)
- `board_common.hpp` include paths for Remora

### Changed
- `test_pi.cpp` rewritten with stronger numerical invariants
- CI test artifact path unified (`build/Testing/**/Test.xml`)
