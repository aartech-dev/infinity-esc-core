# Infinity ESC Core
[placeholder-version: README.md v2]

`core/` is the generic Core layer for the ESC workspace.

It owns:
- Core HAL-facing ABI/API
- generic bootstrap ABI/API
- generic bootloader ABI and header family vocabulary
- canonical bootloader header-family export ABI for tools and transports
- Core-local validator and builder adapters
- Core-local schema source-of-truth under `core/schema/`

It does not own:
- Engine register-side providers
- board-private route and connector policy
- product release packaging
- legacy compatibility adapters

## Current reference points
- Developer guide: `docs/DEVELOPER_GUIDE.md`
- Getting started: `docs/GETTING_STARTED.md`
- Board ABI boundary: `docs/boards/BOARDS.md`
- Docker/request contracts: `docs/docker/README.md`
- Schemas: `schema/`

## Important note
- The workspace is in v2 migration state.
- If docs, code and schema disagree, the target state is described first in `core/schema/` and workspace authority artifacts under `apps.schema.project/schema/`.
