[placeholder-version: README.md v4]

# Infinity ESC Core Tests (Docker)

## Contents

- [Purpose](#purpose)
- [Quick Start](#quick-start)
- [Inputs](#inputs)
- [Multi-Repo Input](#multi-repo-input)
- [Free-Form CMake Arguments](#free-form-cmake-arguments)
- [Local Source Mode](#local-source-mode)
- [Outputs](#outputs)
- [Notes](#notes)

## Purpose

- Provide a minimal container for host-side tests.
- Run CMake and CTest with a standard GCC toolchain.

## Quick Start

Build the image:

```bash
docker build -t infinity-esc-core-tester -f docker/tests/Dockerfile docker/tests
```

Run in clone mode:

```bash
docker run --rm \
  -e SOURCE_MODE=clone \
  -e GIT_REF_TYPE=branch \
  -e GIT_REF=latest \
  -v "$(pwd)/artifacts:/output" \
  infinity-esc-core-tester
```

## Inputs

Core inputs:
- SOURCE_MODE: clone | local | mount
- BUILD_TYPE: Release by default

Repo selection inputs:
- REPO_URL
- GIT_REF_TYPE: branch | tag | sha
- GIT_REF
- GIT_TAG_GLOB
- GIT_DEPTH

## Multi-Repo Input

Use REPOS or REPO_SPEC_FILE to load multiple repos or local folders.
Each line uses the format:

```
<source>|<dest>
```

Examples:

```
https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git|/work/src
/mnt/local/remora|/work/src/boards/public/remora
```

Notes:
- When REPOS or REPO_SPEC_FILE is set, SOURCE_MODE is ignored.
- Repos are merged in order. Later entries can override earlier files.
- Example file: docker/tests/params/repos.txt

Test inputs:
- CTEST_ARGS: defaults to --output-on-failure

## Free-Form CMake Arguments

Use one of the following:
- EXTRA_CMAKE_ARGS for inline flags.
- EXTRA_CMAKE_ARGS_FILE for a mounted file with one argument per line.

Params file rules:
- One argument per line.
- Empty lines and lines starting with # are ignored.
- Example line: -DINF_ESC_CORE_INPUT_BACKEND=host_stub

## Local Source Mode

- SOURCE_MODE=local expects a bind mount to /mnt/local with a full repo.

## Outputs

- teststatus.json is generated for each run.
- test.log is copied to /output.

## Notes

- This container only runs host-side tests.
