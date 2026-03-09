[placeholder-version: README.md v1]

# Infinity ESC Generic Validator (Docker)

## Purpose

- Provide a stateless firmware-validation container.
- Keep the container generic: it must not know board families, product lines, or repo-specific validation rules.
- Delegate validation discovery and execution to the checked-out repo via `tools/validator/contract.json`.

## Architecture

The container has two layers:

1. Generic validator runtime
   - fetches or mounts source trees
   - reads request JSON files
   - runs repo adapter commands
   - writes root-level and per-request JSON outputs
2. Repo adapter
   - lives in the source tree
   - tells the validator what the repo supports
   - performs artifact inspection or build-and-inspect flow

## Inputs

Source inputs:
- `SOURCE_MODE=clone|local|mount|multi`
- `SOURCE_SUBDIR=<relative path inside /work/src>` when the mounted workspace contains multiple repos
- `LOCAL_ROOT=/mnt/local` for request-driven `sources[].path` expansion
- `REPO_URL`
- `GIT_REF_TYPE=branch|tag|sha`
- `GIT_REF`
- `GIT_TAG_GLOB`
- `GIT_DEPTH`
- `REPOS` or `REPO_SPEC_FILE` for overlaying multiple repos into `/work/src`

Request inputs:
- `REQUEST_DIR=/mnt/request`
- `REQUEST_FILE=/mnt/request/requests/example.json` for one explicit request
- `REQUEST_GLOB=requests/*.json` for batch mode

Request JSON may define top-level `sources[]`; when present the runtime
materializes the listed repos automatically and uses the first source as the
primary repo.

Fallback request inputs:
- `VALIDATION_MODE`
- `VALIDATION_ARTIFACT_PATH`
- `VALIDATION_ARTIFACT_MANIFEST`
- `VALIDATION_EXPECT_ARTIFACTS`
- `VALIDATION_BUILD_REQUEST_FILE`
- builder-style fallback vars for synthesized `build_request`

## Repo Contract

Default contract path:

```text
tools/validator/contract.json
```

Contract example:

```json
{
  "format": "validator_contract_v1",
  "project": "inf_esc_core",
  "discover_command": ["python3", "tools/validator/discover.py"],
  "validate_command": ["python3", "tools/validator/validate.py"]
}
```

## Outputs

Root output files:
- `validation_capabilities.json`
- `validator_manifest.json`

Per-request output directory:
- `/output/<request_id>/validation_result.json`
- `/output/<request_id>/validation_status.json`
- `/output/<request_id>/validation.log`
- `/output/<request_id>/artifact_report.json`
- `/output/<request_id>/summary.md`
- optional nested build stage under `/output/<request_id>/build_stage`

## Implemented Modes

Implemented now:
- `artifact_inspect`
- `build_inspect`

`build_inspect` rebuilds firmware through the repo builder adapter. Because of
that the validator image must include the same ARM bare-metal toolchain family
as the builder image (`arm-none-eabi-gcc`, `arm-none-eabi-g++`, `objcopy`,
newlib, and libstdc++ for bare metal).

Reserved for later project work:
- `existing_artifact_flash`
- `build_flash_observe`

## Windows / Docker Desktop

First-phase realistic scope on Windows Docker Desktop:
- `artifact_inspect`
- `build_inspect`

Not assumed in-container in this phase:
- direct USB/debug probe passthrough

Core ships one public demo validator request:

- `docker/validator/requests/requests/b01-public-demo-build-inspect.json`
- direct serial-device ownership
- pretending that flash/observe is safe without a host-side helper path

Hardware-backed validation stays behind:
- host helper integration
- USB/IP or native Linux lab execution
- explicit route/tool selection handled by later project work

## Route Policy

The validator stays generic. Board- and product-specific route policy must live in
board-owned files under:

- `tests/validator/route_policy.json`
- optional board-owned fixtures and smoke requests under `tests/validator/...`

When such files exist in the mounted workspace, the validator loads them and checks
route policy from inspected build metadata.

One validation request must not mix route classes coming from different board-owned
policies. Mixed route policies fail fast during `artifact_inspect` and
`build_inspect`.

## Local Example

Compose-first command:

```bash
docker compose -f docker/validator/docker-compose.yml up --build
```

The compose file is the primary runnable definition and is intended to stay valid
for later Jenkins usage as well.

## Notes

- The container is execution-only. Validation semantics come from the repo adapter.
- `build_inspect` is expected to reuse the repo's builder adapter instead of duplicating build logic.
- Rebuild the validator image after toolchain changes before expecting
  `build_inspect` to work for MCU firmware requests.
- Hardware-backed flash and observe flows stay out of this first validator step and are handled by later work.
