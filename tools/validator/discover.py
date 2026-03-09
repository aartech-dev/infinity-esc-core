#!/usr/bin/env python3
"""Discovery adapter for the generic Docker validator."""

from __future__ import annotations

import argparse
import json
import re
from datetime import datetime, timezone
from pathlib import Path


def utc_now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def write_json(path: Path, data: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        json.dump(data, handle, indent=2, sort_keys=False)
        handle.write("\n")


def relative_path(path: Path, root: Path) -> str:
    try:
        return str(path.relative_to(root)).replace("\\", "/")
    except ValueError:
        return str(path).replace("\\", "/")


def parse_project_name(cmake_path: Path) -> str:
    if not cmake_path.is_file():
        return ""
    text = cmake_path.read_text(encoding="utf-8", errors="ignore")
    match = re.search(r"project\s*\(\s*([A-Za-z0-9_]+)", text)
    return match.group(1) if match else ""


def discover_route_policy_files(workspace_root: Path) -> list[str]:
    out: list[str] = []
    for path in sorted(workspace_root.rglob("route_policy.json")):
        if path.parent.name != "validator" or path.parent.parent.name != "tests":
            continue
        out.append(relative_path(path, workspace_root))
    return out


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--workspace-root", required=False)
    parser.add_argument("--source-root", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()

    workspace_root = Path(args.workspace_root or args.source_root).resolve()
    source_root = Path(args.source_root).resolve()
    output_path = Path(args.output).resolve()

    top_cmake = source_root / "CMakeLists.txt"
    builder_contract = source_root / "tools" / "builder" / "contract.json"
    validation_api = source_root / "include" / "inf_esc_core" / "loop" / "outer" / "watchdog" / "api_validation.hpp"

    data = {
        "format": "validator_capabilities_v1",
        "timestamp_utc": utc_now(),
        "project": parse_project_name(top_cmake) or "unknown",
        "workspace_root": str(workspace_root),
        "source_root": str(source_root),
        "contract_path": relative_path(Path(__file__).with_name("contract.json"), source_root),
        "requests": {
            "accepted_formats": ["validator_request_v1"],
            "supports_attachment_overlays": True,
            "supports_generated_files": True,
            "supports_env_fallback_request": True,
            "supports_inline_build_request": True,
            "supports_build_request_file": True,
            "supports_request_sources": True
        },
        "modes": {
            "implemented": ["artifact_inspect", "build_inspect"],
            "reserved": ["existing_artifact_flash", "build_flash_observe"]
        },
        "host_constraints": {
            "windows_docker_desktop": {
                "container_safe_modes": ["artifact_inspect", "build_inspect"],
                "hardware_modes_require": ["host_helper", "usbip_or_native_linux"],
                "direct_usb_passthrough_assumed": False
            }
        },
        "outputs": {
            "root_files": ["validation_capabilities.json", "validator_manifest.json"],
            "per_request_files": ["validation_result.json", "validation_status.json", "validation.log", "artifact_report.json", "summary.md"],
            "artifact_directory_mode": "single_request_directory",
            "multi_context_capabilities_index": True
        },
        "integration": {
            "builder_contract_present": builder_contract.is_file(),
            "validation_snapshot_api_present": validation_api.is_file(),
            "route_policy_files": discover_route_policy_files(workspace_root),
        },
        "request_schema": {
            "source_fields": ["sources[].type (local|git)", "sources[].mount_as", "sources[].path", "sources[].url", "sources[].branch", "sources[].tag", "sources[].commit", "sources[].depth"],
            "validation_fields": ["mode", "artifact_path", "artifact_manifest", "expected_artifacts", "build_request_file", "build_request", "env"],
            "overlay_fields": ["attachments[].source", "attachments[].dest (workspace-relative)", "generated_files[].dest (workspace-relative)", "generated_files[].content", "generated_files[].json"],
            "path_placeholders": ["${LOCAL_ROOT}", "${REQUEST_ROOT}", "${WORKSPACE_ROOT}", "${SOURCE_ROOT}"]
        }
    }
    write_json(output_path, data)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
