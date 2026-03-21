# Infinity ESC Core Getting Started
[placeholder-version: GETTING_STARTED.md v2]

## Scope
- This guide is for working on `core/` itself.
- It is not the source-of-truth for private board release flows.
- Board flashing, route policy and programmer behavior belong to board and workspace contracts.

## Typical entry points
- Inspect Core contracts:
  - `schema/repo_identity.json`
  - `schema/modules/*.json`
- Build Core on host:
  - `cmake -S core -B build-core -DINFINITY_BUILD_MCU=OFF`
  - `cmake --build build-core --target inf_esc_core`
- Validate JSON parity:
  - `Get-ChildItem core/schema -Recurse -File`

## Firmware-oriented work
- MCU firmware and release-lane validation are contract-driven.
- In this workspace, ARM firmware builds are expected to run later in containerized lanes.
- Builder requests that need bootstrap/release validation must declare:
  - `output_files_mode=full`
  - `required_build_outputs`
  - map/list/layout/cache artifacts explicitly

## Important boundaries
- Core does not own private register implementations.
- Core does not own product release filenames or connector exposure policy.
- Core does not own legacy compatibility adapters.

## Read next
- `README.md`
- `docs/boards/BOARDS.md`
- `docs/docker/README.md`
