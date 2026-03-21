# Remora Notes From Core Side
[placeholder-version: remora/README.md v2]

## Purpose
- This page exists only to explain the Core-side boundary for Remora-family integrations.
- It is not the source-of-truth for private or public Remora product behavior.

## Core view
- Core sees Remora only through board ABI, bootstrap ABI and bootloader/header contracts.
- Connector exposure, route policy, board-private startup policy and release packaging are owned outside Core.
- Engine-owned register lanes remain outside Core ownership.

## Where the real contracts live
- Public/Core HAL binding: board repo + board-local schema
- Private/Engine register binding: Engine repo + private board repo + board-local schema
- Workspace migration/source-of-truth: `../schema/resume.json`

## What this page intentionally does not do
- no board catalog
- no FET table
- no release-mode promises
- no flashing instructions
