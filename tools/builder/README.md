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

## Path placeholders

The adapter expands these placeholders inside `build.cmake_args`, `build.cmake_cache`,
and `build.env` values:

- `${WORKSPACE_ROOT}`: request-local copied workspace root
- `${SOURCE_ROOT}`: request-local copied source root used with `cmake -S`
