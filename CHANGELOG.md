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

## [1.1.0] (2025-11-05)

### Highlights
- Bootloader framework for AT32F421 completed  
  → A/B application slots, rollback, safe power-loss handling
- Dual firmware models introduced: *Standard* and *Performance*
- ESCape32 telemetry adapter added
- Full Docker builder support and deterministic firmware generation
- Jenkins CI/CD integration (replaces GitLab runners for builds/tests)
- Directory and board structure unified (`remora_v10`, `remora_v12`)
- Documentation refreshed and verified with Doxygen

### CI/CD
- GitLab pipeline slimmed to **secret-detection only**
- Jenkins performs all firmware, documentation, and test builds
- Docker image: `slotracingclub/infinity:builder-esc-latest`
- Artifact versioning and caching verified (Refs ESCCORE-158)

### References
Full issue-level release notes are available in JIRA:  
👉 [ESCCORE v1.1.0 Release Notes](https://slotracing.atlassian.net/projects/ESCCORE/versions/1.1.0)

---

© 2025 Infinity Racing / SlotRacingClub — Dual licensed under MIT + LICENCE.FI
