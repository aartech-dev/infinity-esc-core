#!/usr/bin/env python3
"""Discovery adapter for the generic Docker tester."""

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


def discover_test_sources(source_root: Path) -> list[dict[str, str]]:
    entries: list[dict[str, str]] = []
    tests_root = source_root / "tests"
    if not tests_root.is_dir():
        return entries
    for path in sorted(tests_root.rglob("test_*.cpp")):
        if should_skip(path):
            continue
        rel = relative_path(path, source_root)
        category = path.parent.name
        entries.append(
            {
                "id": f"{category}_{path.stem}",
                "category": category,
                "path": rel,
            }
        )
    return entries


def discover_workspace_test_chains(workspace_root: Path) -> list[dict[str, str]]:
    entries: list[dict[str, str]] = []
    for path in sorted(workspace_root.rglob("run_*.py")):
        if should_skip(path):
            continue
        if len(path.parts) < 4:
            continue
        if path.parent.name not in {"tester", "validator"}:
            continue
        if path.parent.parent.name != "tests":
            continue
        rel = relative_path(path, workspace_root)
        repo_root = path.parent.parent.parent
        entries.append(
            {
                "id": rel.replace("/", "__").removesuffix(".py"),
                "kind": path.parent.name,
                "runner": rel,
                "repo_root": relative_path(repo_root, workspace_root),
            }
        )
    return entries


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

    tests_cmake = source_root / "tests" / "CMakeLists.txt"
    top_cmake = source_root / "CMakeLists.txt"

    data = {
        "format": "tester_capabilities_v1",
        "timestamp_utc": utc_now(),
        "project": parse_project_name(top_cmake) or "unknown",
        "workspace_root": str(workspace_root),
        "source_root": str(source_root),
        "contract_path": relative_path(Path(__file__).with_name("contract.json"), source_root),
        "requests": {
            "accepted_formats": ["tester_request_v1"],
            "supports_free_form_cmake_args": True,
            "supports_structured_cmake_cache": True,
            "supports_attachment_overlays": True,
            "supports_generated_files": True,
            "supports_request_sources": True,
            "supports_env_fallback_request": True,
        },
        "defaults": {
            "build_type": "Release",
            "generator": "Ninja",
            "build_targets": ["all"],
            "ctest_args": ["--output-on-failure"],
            "infinity_build_mcu": False,
            "infinity_build_host_tests": True,
        },
        "outputs": {
            "root_files": ["test_capabilities.json", "tester_manifest.json"],
            "per_request_files": ["test_result.json", "test_status.json", "test.log"],
            "artifact_directory_mode": "single_request_directory",
            "multi_context_capabilities_index": True,
        },
        "discovery": {
            "has_top_level_cmake": top_cmake.is_file(),
            "has_tests_cmake": tests_cmake.is_file(),
            "test_sources": discover_test_sources(source_root),
            "workspace_test_chains": discover_workspace_test_chains(workspace_root),
        },
        "request_schema": {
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
            "test_fields": [
                "type",
                "generator",
                "toolchain_file",
                "build_targets",
                "tests",
                "include_native_ctest",
                "auto_workspace_chains",
                "workspace_chains",
                "ctest_args",
                "cmake_args",
                "cmake_cache",
                "infinity_build_mcu",
                "infinity_build_host_tests",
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
