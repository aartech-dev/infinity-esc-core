# Infinity ESC Core Developer Guide
[placeholder-version: DEVELOPER_GUIDE.md v2]

## Purpose
- `core/` is the generic ABI/API and bootstrap layer for the ESC workspace.
- Core owns only Core contracts, Core-local selection logic, and Core-local validation/tool adapters.
- Board products, product lanes and Engine register implementations are not Core features.

## Architecture lock
- Core knows only Core-owned APIs and schemas.
- Engine may extend Core only through explicit ABI/API hooks.
- Public board lanes bind Core HAL-facing contracts.
- Private board lanes belong behind Engine register-facing contracts.
- Bootloader, bootstrap, VTOR, flash-layout and identity/security vocabulary are now explicit native contracts.

## Current source-of-truth
- Code:
  - `include/inf_esc_core/...`
  - `src/bootstrap/`
  - `src/bootloader/`
- Schemas:
  - `schema/repo_identity.json`
  - `schema/modules/startup_bootstrap_contract.json`
  - `schema/modules/bootloader_api.json`
  - `schema/modules/bootloader_header_family.json`
  - `schema/modules/identity_security_contract.json`
  - `schema/modules/vector_relocation_contract.json`
  - `schema/modules/parameter_storage_contract.json`
- Workspace tracking:
  - `../schema/resume.json`
  - `../schema/todo/v2_bootstrap_arch_schema_TODO.md`

## Build scope in Core
- Core keeps only Core-owned build/test/validator adapters and the public demo request lane.
- Product- or private-lane request packs belong outside Core.
- Builder and validator contracts now support:
  - explicit `required_build_outputs`
  - native bootstrap/bootloader contract readability gates
  - workspace-copy-safe request execution

## What Core docs should say
- Prefer contract language over product marketing.
- Describe ownership, ABI/API shape and validation boundaries.
- Do not claim that Core owns Engine providers, board register lanes or product-specific release policy.

## Related docs
- `README.md`
- `GETTING_STARTED.md`
- `boards/BOARDS.md`
- `docker/README.md`
- `remora/README.md`
