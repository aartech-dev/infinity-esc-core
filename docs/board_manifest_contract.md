# Board manifest contract (`board.manifest.json`)

Public contract any board repository can implement to plug into the
workspace tools (Core build hooks, Engine extension hooks, Docker
builder/tester/validator pipelines) without requiring a centralized
workspace registry.

This contract is the **only thing** workspace tools rely on to discover
a board. There is no central list of board names anywhere in the
public surface — tools always operate against a board repo path the
caller supplies, read the manifest from that path, and act on it.

The contract is intentionally federated: any third party (e.g. a new
silicon vendor, a hobbyist building a custom ESC carrier) can publish
their own board repository with the same manifest and the tooling
recognises it without any workspace-level coordination.

## Location and format

- File: `board.manifest.json` at the repository root.
- Format: UTF-8 JSON.
- Validation: schema version field; consumers refuse unknown major
  versions and continue against unknown minor revisions.

## v1 schema

```json
{
  "schema": "inf_esc_board_manifest.v1",

  "board_id": "<repo-defined string>",
  "display_name": "<human-readable name>",

  "filesystem": {
    "mount_as": "<workspace mount path>",
    "board_cmake_entry": "<relative path to board.cmake>",
    "toolchain_file": "<relative path to cmake toolchain>"
  },

  "capabilities": [
    "<atom>",
    "<atom>",
    "license:<free string>"
  ],

  "build": {
    "artifact_layout": "<app|flash|combined>",
    "required_workspace_repos": ["esc.core", "..."],
    "optional_workspace_repos": ["..."]
  },

  "notes": [
    "free-form documentation strings, not parsed"
  ]
}
```

### Field reference

| Field | Required | Purpose |
|-------|----------|---------|
| `schema` | yes | Schema version sentinel. Reject if major version unknown. |
| `board_id` | yes | Stable identifier the repo chooses for itself. No central allocation; uniqueness is a per-workspace concern. |
| `display_name` | yes | Human-readable label. Tools may surface this in logs / UI. |
| `filesystem.mount_as` | yes | Path under the workspace mount where the board repo appears inside the Docker container. The validator uses this verbatim — no name parsing. |
| `filesystem.board_cmake_entry` | yes | Path (relative to repo root) of the board's primary `board.cmake` entry. Core's build hooks read this. |
| `filesystem.toolchain_file` | yes | Path (relative to repo root) of the CMake toolchain file for the target MCU. |
| `capabilities` | yes | List of capability atom strings. Vocabulary documented in `capability_vocabulary.md` (forthcoming); license tags use `license:<free-string>` passthrough. Empty list is legal — declares no capabilities, which gates simply refuse. |
| `build.artifact_layout` | yes | One of `app` (firmware app slot), `flash` (full flash image), or `combined`. Validates against Core's bootloader artifact role contract. |
| `build.required_workspace_repos` | yes | Repos that must be present in the workspace for this board to build. **Lists only repos this board genuinely needs** — never names other unrelated boards. Typical minimum: `["esc.core"]`. A board that needs Engine adds `esc.engine`. |
| `build.optional_workspace_repos` | no | Repos that enable optional features when present. |
| `notes` | no | Free-form documentation. Parsers MUST ignore content. |

### Capability atoms (v1 vocabulary)

Atoms are flat strings; the gate does string membership checks only.
Known atoms:

- Surfaces: `hal_pin`, `register_pin`
- Observer: `observer_q`, `observer_float`
- CRC32: `crc32_hw`, `crc32_sw`
- Control features: `torque_shape`, `brake_intent`, `poweroff_brake`,
  `angle_profile_apply`, `antispin`
- Commutation: `commutation_6step`, `commutation_6step_advance`,
  `commutation_12step_zero`, `commutation_12step_blend`,
  `commutation_24step_blend`, `commutation_36step_blend`,
  `commutation_foc_sine`
- License tags: `license:<free string>` — passthrough; tools forward
  the payload verbatim, no enumeration. Example: `license:standard`.

Boards may add atoms outside this list. Engine and Core only refuse
when an atom they specifically require is missing — they never refuse
on unknown atoms.

## Consumers

| Consumer | What it reads |
|----------|---------------|
| `tools.docker/adapters/validator/validate.py` | `filesystem.mount_as` to place the repo inside the container at the right path. Replaces the hardcoded path table. |
| `tools.docker/builder/...` | `filesystem.toolchain_file`, `build.artifact_layout`. |
| Core CMake hooks | Through the board's `board.cmake` entry which itself populates `INF_ESC_BOARD_CAPABILITIES` (and other cache variables) — Core does not parse the manifest directly. |
| Engine CMake hooks | Same as Core: Engine reads `INF_ESC_BOARD_CAPABILITIES` set by the board, not the manifest. |

## Example: minimal board

A board that only exposes a Core HAL surface (no Engine wiring):

```json
{
  "schema": "inf_esc_board_manifest.v1",
  "board_id": "example_v1",
  "display_name": "Example board / v1",
  "filesystem": {
    "mount_as": "boards.example",
    "board_cmake_entry": "cmake/board.cmake",
    "toolchain_file": "cmake/toolchains/arm-gcc-cortex-m4.cmake"
  },
  "capabilities": [
    "hal_pin",
    "commutation_6step",
    "license:open"
  ],
  "build": {
    "artifact_layout": "app",
    "required_workspace_repos": ["esc.core"]
  }
}
```

This is everything a third party needs to publish to be picked up by
the workspace tooling. No central registration, no name allowlists, no
modifications to other repositories. The same shape applies to any
silicon vendor's board or to a community-contributed carrier.

## Schema evolution

- Minor revisions (v1.x) add optional fields; tools tolerate unknown
  optional fields by ignoring them.
- Major revisions (v2, v3, ...) may rename or remove fields; tools
  must refuse unknown major versions explicitly.
- Existing manifests stay valid until a board repo opts into the new
  major version. No flag-day migration.
