# Builder Adapter

This directory defines the repo-side adapter used by the generic Docker builder.

## Files

- `contract.json`: builder contract entrypoint
- `discover.py`: emits `capabilities.json`
- `build.py`: consumes request JSON and emits `build_result.json`

## Request format

The adapter accepts `builder_request_v1`.

Example:

```json
{
  "format": "builder_request_v1",
  "request_id": "example",
  "build_name": "B1",
  "build": {
    "type": "Release",
    "generator": "Ninja",
    "toolchain_file": "/usr/local/share/cmake/toolchains/arm-none-eabi-gcc.cmake",
    "targets": ["firmware_elf"],
    "cmake_cache": {
      "INF_ESC_CORE_BOARD_ENTRY": "/work/src/boards/public/infinity-esc-board-public-remora/board.cmake",
      "REMORA_BOARD": "v12",
      "REMORA_UPDATE_ROUTE": "stlink_openocd"
    }
  }
}
```

## Overlay inputs

Two overlay modes are supported:

1. `attachments`
   - copy existing files or directories into the request workspace
2. `generated_files`
   - emit text or JSON files directly from the request

This is intended for future DB/form-driven payloads where the caller sends
JSON content and the builder materializes it into the repo workspace before CMake runs.

## Output layout

The builder writes one build under one build root:

```text
<output>/artifacts/<build_name>/
  firmware/
  logs/
  meta/
```

- `firmware/`: copied build artifacts such as `firmware.elf` and `firmware.bin`
- `logs/`: streamed build log output
- `meta/`: request copy, status, result JSON, and optional build metadata such as `CMakeCache.txt`

Path safety:

- If `--output-dir` or `--work-root` is omitted, the adapter defaults to:
  - `<source_root>/output/builder/<build_name>`
  - `<source_root>/output/_builder_work`
- In-tree output is allowed only under `<source_root>/output`
- The adapter refuses `docker/**` artifact or work paths
- The workspace copy excludes the active output/work trees to prevent self-copy recursion
- On Windows, stale per-request work trees are renamed aside first and then removed so a previous failed run does not block the next build path

## Remora release contract

For Remora builds, board repos provide official release metadata through CMake:

- `INF_ESC_FIRMWARE_ARTIFACT_ROLE`
- `INF_ESC_FIRMWARE_IMAGE_LAYOUT`
- `INF_ESC_FIRMWARE_RELEASE_FILENAME_TEMPLATE`
- `INF_ESC_FIRMWARE_RELEASE_FILENAME`

The builder validates that:

- official release is `artifact_role=release`
- official release is `image_layout=app`
- bootloader/full-flash base is not accepted as release
- exactly one official `.bin` is emitted for release
- the emitted release filename matches board policy
- the accepted official release file is recorded into `build_result.json`

For Remora, the builder must not invent its own release filename.

## Path placeholders

The adapter expands these placeholders inside `build.cmake_args`, `build.cmake_cache`,
and `build.env` values:

- `${WORKSPACE_ROOT}`: request-local copied workspace root
- `${SOURCE_ROOT}`: request-local copied source root used with `cmake -S`
