[placeholder-version: README.md v11]

# Infinity ESC Generic Builder (Docker)

## Purpose

- Provide a stateless build container.
- Keep the container generic: it must not know board families, product lines, or repo-specific build rules.
- Delegate build discovery and execution to the checked-out repo via `tools/builder/contract.json`.

## Architecture

The container has two layers:

1. Generic builder runtime
   - fetches or mounts source trees
   - reads request JSON files
   - runs repo adapter commands
   - writes root-level and per-request JSON outputs
2. Repo adapter
   - lives in the source tree
   - tells the builder what the repo supports
   - performs the actual configure/build/artifact copy flow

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
- `FORCE_CONTEXT_REFRESH=1` to invalidate cached request source contexts under `/output/_contexts`

Fallback request inputs:
- `EXTRA_CMAKE_ARGS`
- `EXTRA_CMAKE_ARGS_FILE`
- `BUILD_TYPE`
- `CMAKE_GENERATOR`
- `CMAKE_TOOLCHAIN_FILE`

## Repo Contract

Default contract path:

```text
tools/builder/contract.json
```

Contract example:

```json
{
  "format": "builder_contract_v1",
  "project": "inf_esc_core",
  "discover_command": ["python3", "tools/builder/discover.py"],
  "build_command": ["python3", "tools/builder/build.py"]
}
```

The builder runs:

- `discover_command --source-root <...> --output <...>`
- `build_command --source-root <...> --request-file <...> --output-dir <...> --work-root <...>`

## Request Model

Preferred mode:
- request JSON files under `/mnt/request/requests`
- request may define top-level `sources[]`; when present the runtime materializes
  the listed repos automatically and uses the first source as the primary repo

Fallback mode:
- no request files found -> builder synthesizes one request from env vars and free-form CMake args

The container never interprets board-specific fields. Repo-specific meaning belongs to the adapter.

Core ships one public demo request:

- `config/build/builder/requests/b01-public-demo-firmware.json`

## Outputs

Root output files:
- `capabilities.json`
- `builder_manifest.json`

Per-request output directory:
- `/output/artifacts/<build_name>/meta/build_result.json`
- `/output/artifacts/<build_name>/meta/build_status.json`
- `/output/artifacts/<build_name>/logs/build.log`
- copied firmware artifacts under `/output/artifacts/<build_name>/firmware`

This keeps every build variation in one directory only while separating firmware, logs, and metadata.

## Request Attachments

The generic builder supports stateless file-driven builds:

- request JSON can point to attached files under `/mnt/request`
- request JSON can also embed inline JSON/text payloads that the adapter materializes into files

This is intended for future DB/form-driven build requests.

## Local Example

Build the image:

```bash
docker build -t infinity-esc-core-builder:debian -f docker/builder/Dockerfile docker/builder
```

Run against a local workspace root that contains multiple repos:

```bash
docker run --rm \
  -e SOURCE_MODE=local \
  -e SOURCE_SUBDIR=infinity-esc-core \
  -e REQUEST_DIR=/mnt/request \
  -e REQUEST_GLOB=requests/*.json \
  -v "$(pwd)/..:/mnt/local:ro" \
  -v "$(pwd)/config/build/builder:/mnt/request:ro" \
  -v "$(pwd)/artifacts:/output" \
  infinity-esc-core-builder:debian
```

## Notes

- The container is execution-only. Build semantics come from the repo adapter.
- If no request file exists and no fallback args are usable, the adapter is expected to fail fast.
