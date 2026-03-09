[placeholder-version: README.md v5]

# Infinity ESC Generic Tester (Docker)

## Purpose

- Provide a stateless host-test container.
- Keep the container generic: it must not know repo-specific test semantics.
- Delegate test discovery and execution to the checked-out repo via `tools/tester/contract.json`.

## Architecture

The container has two layers:

1. Generic tester runtime
   - fetches or mounts source trees
   - reads request JSON files
   - runs repo adapter commands
   - writes root-level and per-request JSON outputs
2. Repo adapter
   - lives in the source tree
   - tells the tester what the repo supports
   - performs the actual configure/build/ctest flow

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
- `BUILD_TYPE`
- `CMAKE_GENERATOR`
- `EXTRA_CMAKE_ARGS`
- `EXTRA_CMAKE_ARGS_FILE`
- `CTEST_ARGS`
- `TEST_BUILD_TARGETS`
- `TEST_NAMES`
- `INFINITY_BUILD_MCU`
- `INFINITY_BUILD_HOST_TESTS`

## Repo Contract

Default contract path:

```text
tools/tester/contract.json
```

Contract example:

```json
{
  "format": "tester_contract_v1",
  "project": "inf_esc_core",
  "discover_command": ["python3", "tools/tester/discover.py"],
  "test_command": ["python3", "tools/tester/test.py"]
}
```

## Outputs

Root output files:
- `test_capabilities.json`
- `tester_manifest.json`

Per-request output directory:
- `/output/<request_id>/test_result.json`
- `/output/<request_id>/test_status.json`
- `/output/<request_id>/test.log`
- copied adapter artifacts such as `CMakeCache.txt` and `LastTest.log`

`test_result.json` reports `test.execution_mode`:
- `ctest` when the generator exposes tests normally via `ctest`
- `direct` when the adapter must launch selected test executables directly

It also reports:
- `test.available_workspace_chains`
- `test.executed_workspace_chains`

Core ships one public demo tester request:

- `docker/tester/requests/requests/b01-public-demo-host-tests.json`

These are auto-discovered from mounted repos under:
- `tests/validator/run_*.py`
- `tests/tester/run_*.py`

## Local Example

Compose-first command:

```bash
docker compose -f docker/tester/docker-compose.yml up --build
```

The compose file is the primary runnable definition and is intended to stay valid
for later Jenkins usage as well.

## Notes

- The container is execution-only. Test semantics come from the repo adapter.
- If no request file exists and no fallback args are usable, the adapter is expected to fail fast.
- The direct-executable fallback exists mainly for generators/environments where
  `ctest --show-only=json-v1` does not expose the selected tests even though the
  test binaries were built successfully.
- Workspace-owned chains let each mounted repo contribute its own smoke or
  validator runs without changing the tester container image.
