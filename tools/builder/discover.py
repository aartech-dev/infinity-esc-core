#!/usr/bin/env python3
"""Discovery adapter for the generic Docker builder."""

from __future__ import annotations

import argparse
import json
import re
from datetime import datetime, timezone
from pathlib import Path
from typing import Any


def utc_now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def write_json(path: Path, data: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        json.dump(data, handle, indent=2, sort_keys=False)
        handle.write("\n")


def relative_path(path: Path, root: Path) -> str:
    try:
        return str(path.relative_to(root)).replace("\\", "/")
    except ValueError:
        return str(path).replace("\\", "/")


def should_skip(path: Path) -> bool:
    skip_parts = {".git", ".venv", "__pycache__"}
    for part in path.parts:
        if part in skip_parts or part.startswith("build"):
            return True
    return False


def discover_board_entries(source_root: Path) -> list[dict[str, str]]:
    entries: list[dict[str, str]] = []
    for path in sorted(source_root.rglob("board.cmake")):
        if should_skip(path):
            continue
        rel = relative_path(path, source_root)
        entries.append(
            {
                "id": rel.replace("/", "__").removesuffix("__board.cmake"),
                "path": rel,
            }
        )
    return entries


def discover_engine_tools(source_root: Path) -> dict[str, Any]:
    angle_generators: list[str] = []
    for path in sorted(source_root.rglob("generate_motor_angle_profile.py")):
        if should_skip(path):
            continue
        angle_generators.append(relative_path(path, source_root))
    return {
        "angle_generators": angle_generators,
        "supports_engine_json_overlay": bool(angle_generators),
    }


def parse_project_name(cmake_path: Path) -> str:
    if not cmake_path.is_file():
        return ""
    text = cmake_path.read_text(encoding="utf-8", errors="ignore")
    match = re.search(r"project\s*\(\s*([A-Za-z0-9_]+)", text)
    return match.group(1) if match else ""


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--workspace-root", required=False)
    parser.add_argument("--source-root", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()

    workspace_root = Path(args.workspace_root or args.source_root).resolve()
    source_root = Path(args.source_root).resolve()
    output_path = Path(args.output).resolve()

    examples_firmware = source_root / "examples" / "firmware" / "CMakeLists.txt"
    top_cmake = source_root / "CMakeLists.txt"

    data = {
        "format": "builder_capabilities_v1",
        "timestamp_utc": utc_now(),
        "project": parse_project_name(top_cmake) or "unknown",
        "workspace_root": str(workspace_root),
        "source_root": str(source_root),
        "contract_path": relative_path(Path(__file__).with_name("contract.json"), source_root),
        "requests": {
            "accepted_formats": ["builder_request_v1"],
            "supports_free_form_cmake_args": True,
            "supports_structured_cmake_cache": True,
            "supports_attachment_overlays": True,
            "supports_generated_files": True,
            "supports_request_sources": True,
            "supports_env_fallback_request": True,
        },
        "defaults": {
            "targets": ["firmware_elf"],
            "build_type": "Release",
            "generator": "Ninja",
            "output_files_mode": "firmware_only",
        },
        "outputs": {
            "root_files": ["capabilities.json", "builder_manifest.json"],
            "per_request_files": ["meta/build_result.json", "meta/build_status.json", "logs/build.log"],
            "per_request_directories": ["firmware", "logs", "meta"],
            "artifact_directory_mode": "build_root_with_subdirectories",
            "multi_context_capabilities_index": True,
        },
        "discovery": {
            "has_top_level_cmake": top_cmake.is_file(),
            "has_examples_firmware": examples_firmware.is_file(),
            "board_entries": discover_board_entries(workspace_root),
            "engine": discover_engine_tools(workspace_root),
        },
        "request_schema": {
            "top_level_fields": [
                "request_id",
                "build_name",
                "metadata",
                "sources",
                "build",
                "attachments",
                "generated_files",
            ],
            "source_fields": [
                "sources[].type (local|git)",
                "sources[].mount_as",
                "sources[].path",
                "sources[].url",
                "sources[].branch",
                "sources[].tag",
                "sources[].commit",
                "sources[].depth",
            ],
            "build_fields": [
                "type",
                "generator",
                "toolchain_file",
                "targets",
                "cmake_args",
                "cmake_cache",
                "infinity_build_examples",
                "infinity_build_mcu",
                "infinity_enable_tests",
                "emit_debug_artifacts",
                "output_files_mode",
                "firmware_name",
                "jobs",
                "env",
            ],
            "overlay_fields": [
                "attachments[].source",
                "attachments[].dest (workspace-relative)",
                "generated_files[].dest (workspace-relative)",
                "generated_files[].content",
                "generated_files[].json",
            ],
            "path_placeholders": [
                "${LOCAL_ROOT}",
                "${REQUEST_ROOT}",
                "${WORKSPACE_ROOT}",
                "${SOURCE_ROOT}",
            ],
        },
    }
    write_json(output_path, data)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
