# Validator Adapter

This directory defines the repo-side adapter used by the generic Docker validator.

## Files

- `contract.json`: validator contract entrypoint
- `discover.py`: emits `validation_capabilities.json`
- `validate.py`: consumes request JSON and emits `validation_result.json`

## Request format

The adapter accepts `validator_request_v1`.

Implemented modes:
- `artifact_inspect`
- `build_inspect`

Reserved modes:
- `existing_artifact_flash`
- `build_flash_observe`

These reserved modes must fail fast in the first validator phase.
They are not allowed to masquerade as working container-only flows on Windows/Docker Desktop.

## Build reuse

`build_inspect` must reuse the repo builder adapter instead of duplicating build logic.

The request may provide either:
- `validation.build_request_file`
- `validation.build_request`

## Overlay inputs

Two overlay modes are supported:

1. `attachments`
   - copy existing files or directories into the request workspace
2. `generated_files`
   - emit text or JSON files directly from the request

## Workspace audit

Optional `validation.workspace_audit` lets one validator request scan selected
workspace roots for forbidden token strings.

Supported fields:
- `roots`
- `forbidden_tokens`
- `ignore_case`
- `max_hits`

If `workspace_audit` is present, `artifact_inspect` may run without
`artifact_path` or `artifact_manifest`.

## Result format

The adapter emits:
- `validation_result.json`
- `validation_status.json`
- `artifact_report.json`
- `summary.md`

## Route policy

The adapter stays generic. Board-owned route policy must live in workspace files:

- `tests/validator/route_policy.json`

Optional board-owned smoke requests and fixtures can live under the same
`tests/validator` tree.

When inspected artifacts expose build metadata such as `CMakeCache.txt`, the
adapter loads those board-owned policy files and includes derived route-policy
results in:

- `artifact_report.json`
- `validation_result.json`
- `summary.md`

Fail-fast rules:
- multiple board-owned policies must not match the same artifact
- one validation request must not mix route classes from different board-owned
  policies
