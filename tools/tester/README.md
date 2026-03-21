# Tester Adapter

This directory defines the repo-side adapter used by the generic Docker tester.

## Files

- `contract.json`: tester contract entrypoint
- `discover.py`: emits `test_capabilities.json`
- `test.py`: consumes request JSON and emits `test_result.json`

## Request format

The adapter accepts `tester_request_v1`.

Example:

```json
{
  "format": "tester_request_v1",
  "request_id": "example",
  "test": {
    "type": "Release",
    "generator": "Ninja",
    "build_targets": ["all"],
    "tests": ["unit_test_watchdog_capture"],
    "ctest_args": ["--output-on-failure"],
    "cmake_cache": {
      "INF_ESC_CORE_BOARD_ENTRY": "${WORKSPACE_ROOT}/boards/<board-repo>/board.cmake",
      "INF_ESC_ENGINE_ROOT": "${WORKSPACE_ROOT}/engine",
      "INF_ESC_CORE_WATCHDOG_SINK": "capture",
      "INF_ESC_CORE_MOTOR_TRACE_SINK": "unified_state"
    }
  }
}
```

Board-owned cache keys and allowed channels are resolved from
`schema/parameter_source_of_truth.json` instead of being hardcoded in this
generic tester example.

Additional request fields:
- `test.include_native_ctest`
- `test.auto_workspace_chains`
- `test.workspace_chains`

## Overlay inputs

Two overlay modes are supported:

1. `attachments`
   - copy existing files or directories into the request workspace
2. `generated_files`
   - emit text or JSON files directly from the request

This keeps tester input aligned with builder input.

## Result format

The adapter emits `tester_test_result_v1`.

Relevant execution field:
- `test.execution_mode = "ctest"` when tests are executed through `ctest`
- `test.execution_mode = "direct"` when the adapter must invoke selected test
  executables directly

Workspace-chain fields:
- `test.available_workspace_chains`
- `test.executed_workspace_chains`

Supported auto-discovery locations:
- `tests/validator/run_*.py`
- `tests/tester/run_*.py`

## Path placeholders

The adapter expands these placeholders inside `test.cmake_args`, `test.cmake_cache`,
and `test.env` values:

- `${WORKSPACE_ROOT}`: request-local copied workspace root
- `${SOURCE_ROOT}`: request-local copied source root used with `cmake -S`
