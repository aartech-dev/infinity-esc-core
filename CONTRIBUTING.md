# Contributing to Infinity ESC Core

Infinity ESC Core is the MIT-licensed foundation of Infinity ESC
v2.0.0. The repository is part of a larger workspace that includes
board repos, container runtimes and downstream commercial extensions;
this guide covers contributions to **Core only**.

---

## Workflow

1. Branch from `dev` (never directly from `main`).
2. Keep the existing layout:
   - `src/` — Core implementation (C++20, MIT)
   - `include/` — public headers (the ABI surface)
   - `tests/` — unit / smoke / integration / bench (assert macros from
     `<support/inf_test_runner.hpp>`, no external test framework)
3. Configure and run host tests locally:

   ```bash
   mkdir -p build-host-test && cd build-host-test
   cmake .. -G Ninja \
       -DINFINITY_BUILD_MCU=OFF \
       -DINFINITY_BUILD_HOST_TESTS=ON \
       -DINF_ESC_CORE_WATCHDOG_SINK=capture
   cmake --build .
   ctest --output-on-failure
   ```
4. Push and open a Merge Request against `dev`.
5. Once `dev` is stable, it is fast-forwarded into `main`.

---

## Coding standards

- **C++20**, no exceptions, no RTTI, no dynamic allocation in
  inner-loop or hot paths.
- POD-like ABI structs with `static_assert` size + alignment locks.
- All comments and identifiers in **English**.
- Every edited code file gets a `[placeholder-version: filename vN]`
  marker bumped on each edit.
- No board-specific names, no commercial extension names, no
  references to external trackers in source comments.
- Includes use `<inf_esc_core/...>` angle brackets, never
  relative `"../../..."` paths.

---

## Tests

A new module ships with the same five-level coverage that the rest of
Core follows:

- `tests/unit/...` — narrow per-TU tests
- `tests/smoke/...` — end-to-end sanity (4096-tick loops, etc.)
- `tests/integration/...` — multi-module behaviour (gated to the
  capture watchdog sink)
- `tests/bench/...` — deterministic perf benchmarks; emit lines of
  the form `BENCH name=<id> iters=<n> total_us=<x> per_iter_ns=<y>`
- Active break attempts (NULL inputs, boundary values, repeat-init
  idempotency, no-state-carryover loops)

ABI changes require updating both the matching `static_assert` blocks
and the unit-level ABI lock test.

---

## Project context

Project planning, status, RAG-backed knowledge retrieval and review
notes live in **Minerva**, our in-house project management system.
Public issue trackers are not used by this repository; conversations
that affect Core land back here as ordinary commit messages, MR
descriptions and tagged release notes.

---

## License

All contributions are accepted under the **MIT License** (with the
Finnish-jurisdiction addendum in `LICENCE.FI`). By submitting a
contribution you confirm that you have the right to do so under those
terms.
