# AGENTS.md

[placeholder-version: AGENTS.md v6]


THIS IS THE OLD AGENTS.MD FILE WHICH WILL BE PARSED TO RAG WITH USER INFORMATION LATER.


## Purpose

This document defines the rules for contributing to and evolving Infinity-ESC Core (INF ESC Core). It is the single source of truth for architecture constraints, build selection rules, and delivery workflow when updating files.

## Global workflow rules

- Add a placeholder line to every edited code file in the form: `[placeholder-version: filename vN]`.
    - If the placeholder already exists, increment `N` by 1.
- Before modifying any file, always use the latest full file content from this repository state.
    - If the latest file content is not already available in the current conversation or repo state, request the full file contents.
- When delivering code changes in chat, always output the entire file contents when requested (no snippets, no diffs).
- Conversation and explanations are in Finnish and use formal forms (sinun/sinulle).
- Code and code comments are always in English.
- Do not use em dash (â€”). Use a normal hyphen (-) only.
- .md and .csv outputs must be provided as downloadable files, not pasted inline.

## Architectural principles

### Core vs Engine

- INF ESC Core is the minimal, MIT-licensed base.
- INF ESC Engine extends Core as a closed layer.
- Core must not reveal upstream architecture or upstream internal implementations. Upstream belongs to Engine.

### Two loops

- Inner loop (fast): hard realtime, must not be disrupted by Outer.
- Outer loop (slow): logs, telemetry, updates, validation, non-critical work.
- Outer does not write Inner parameters directly.
    - Outer publishes changes as config snapshots.
    - Inner consumes updates only at its own commit point.

### Pipeline placement

- Pipeline is under the Inner loop.
- Pipeline selection is compile-time and final constant.
    - Downstream motor pipeline is Core.
    - Upstream track/power and ADC-centric pipelines are Engine-side extensions.
- No runtime switching of pipeline or rate.

### Internal API and no leaks

- Each module has its own public contract header(s).
- No includes from module internal subfolders by other modules.
- Backend selection happens by linking exactly one translation unit (one TU per selection).
- Remove src/.../api dispatchers. The contract is in headers; implementation is in the selected backend TU.

### Compile-time one-of selections

- One backend per build for each selection point (input, commutation scheme, modulation, etc.).
- DShot rate is compile-time final constant.
    - Core: one TU per rate (150/300/600), exactly one linked.
    - Engine may add additional rates (e.g. 1200) as separate TU, linked by build selection.
- No fallbacks. Fail the build if a required selection is missing.

### Platform boundary

- Pipeline code must not depend on HAL vs registers or board specifics.
- Platform ABI is a small C surface (extern "C") owned by the platform layer.
- Keep the platform surface minimal and stable.

### State, config, and input invariants

- User input and ADC measurements are a red path and must be fresh every Inner tick.
    - Input must not be staged through Outer loop.
- Config is a snapshot published by Outer and acquired by Inner once per tick.
    - Config contains limits and policy.
    - Inner must not perform expensive divisions during the tick. Precompute in Outer or at publish-time.
- Persistent state is history-only (ramps, previous values, filters).
    - Do not store raw input samples as persistent state.

## Dependency discipline

- Inside modules, minimize standard library includes.
- Prefer project-owned small type definitions (e.g. inf_esc_core/base/types.hpp) and module contract headers.
- Keep include paths minimal to support fast builds and no-leak boundaries.

## CMake and target structure

- Each module should be its own CMake target (often OBJECT library), enabling deterministic link-time pruning.
- Use fail-fast validation for selections.
- Prefer OBJECT libraries for pipeline pieces to keep firmware size minimal and selection deterministic.

## Repository conventions

- Boards and MCU families are in external repositories.
- Use established technical terms in English when that is the natural term (layer, smoke test, secrets).