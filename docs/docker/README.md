# Core Docker and Request Contracts
[placeholder-version: docker/README.md v2]

## Scope
- This page describes Core-owned request and adapter conventions.
- It does not define private product release lanes.

## Core-owned pieces
- generic builder adapter: `tools/builder/build.py`
- generic validator adapter: `tools/validator/validate.py`
- Core request trees:
  - `config/build/builder/`
  - `config/build/tester/`
  - `config/build/validator/`

## Request rules
- Core keeps only Core-owned or public demo request packs here.
- Product-, private- and Engine-specific request packs belong in their owning repo.
- Bootstrap/release validation requests must carry explicit artifact expectations.

## Artifact rules
- `output_files_mode=full` is required for bootstrap/release validation lanes
- `required_build_outputs` is the source-of-truth for source-side build outputs
- validator `expected_artifacts` is the source-of-truth for copied inspection artifacts

## Current limitation
- ARM firmware builds are expected to run in the containerized environment, not on this workstation.
