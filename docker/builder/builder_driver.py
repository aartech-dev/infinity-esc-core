#!/usr/bin/env python3
"""Generic request/adapter driver for the Docker builder."""

from __future__ import annotations

import glob
import json
import os
import shlex
import subprocess
import sys
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

try:
    from request_sources import SourceContext, resolve_source_context
except ImportError:
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "common"))
    from request_sources import SourceContext, resolve_source_context


def utc_now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def log(message: str) -> None:
    print(message, file=sys.stderr, flush=True)


def load_json(path: Path) -> dict[str, Any]:
    with path.open("r", encoding="utf-8") as handle:
        data = json.load(handle)
    if not isinstance(data, dict):
        raise ValueError(f"JSON object expected in {path}")
    return data


def write_json(path: Path, data: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        json.dump(data, handle, indent=2, sort_keys=False)
        handle.write("\n")


def split_targets(raw: str) -> list[str]:
    out: list[str] = []
    for token in raw.replace(",", " ").split():
        token = token.strip()
        if token:
            out.append(token)
    return out


def load_extra_args() -> list[str]:
    args: list[str] = []
    extra_file = os.environ.get("EXTRA_CMAKE_ARGS_FILE", "").strip()
    if extra_file:
        path = Path(extra_file)
        if not path.is_file():
            raise FileNotFoundError(f"EXTRA_CMAKE_ARGS_FILE not found: {path}")
        for raw_line in path.read_text(encoding="utf-8").splitlines():
            line = raw_line.strip()
            if not line or line.startswith("#"):
                continue
            args.append(line)

    inline_args = os.environ.get("EXTRA_CMAKE_ARGS", "").strip()
    if inline_args:
        args.extend(shlex.split(inline_args))
    return args


def bool_env(name: str, default: str) -> bool:
    return os.environ.get(name, default).strip().upper() == "ON"


def safe_name(value: str, fallback: str) -> str:
    out = []
    for char in value.strip():
        if char.isalnum() or char in ("-", "_", "."):
            out.append(char)
        else:
            out.append("-")
    return "".join(out).strip("-") or fallback


def build_name_from_request(data: dict[str, Any], fallback_request_id: str) -> str:
    explicit = str(data.get("build_name") or "").strip()
    if explicit:
        return safe_name(explicit, "build")
    metadata = data.get("metadata", {})
    if isinstance(metadata, dict):
        matrix_build = str(metadata.get("matrix_build") or "").strip()
        if matrix_build:
            return safe_name(matrix_build, "build")
    return safe_name(fallback_request_id, "build")


def default_request() -> dict[str, Any]:
    targets = split_targets(os.environ.get("TARGETS", "all"))
    build_examples = os.environ.get("INFINITY_BUILD_EXAMPLES", "ON").strip().upper()
    if not targets:
        targets = ["firmware_elf"] if build_examples == "ON" else ["all"]

    request_id = safe_name("env-request", "request")
    return {
        "format": "builder_request_v1",
        "request_id": request_id,
        "build_name": safe_name(os.environ.get("BUILD_NAME", "").strip() or request_id, "build"),
        "metadata": {
            "origin": "docker_env_fallback",
        },
        "build": {
            "type": os.environ.get("BUILD_TYPE", "Release"),
            "generator": os.environ.get("CMAKE_GENERATOR", "Ninja"),
            "toolchain_file": os.environ.get("CMAKE_TOOLCHAIN_FILE", ""),
            "targets": targets,
            "infinity_build_examples": build_examples == "ON",
            "infinity_build_mcu": bool_env("INFINITY_BUILD_MCU", "ON"),
            "infinity_enable_tests": bool_env("INFINITY_ENABLE_TESTS", "OFF"),
            "output_files_mode": os.environ.get("OUTPUT_FILES_MODE", "firmware_only"),
            "firmware_name": os.environ.get("FW_OUTPUT_NAME", "firmware.bin"),
            "emit_debug_artifacts": bool_env("EMIT_DEBUG_ARTIFACTS", "OFF"),
            "cmake_args": load_extra_args(),
        },
    }


@dataclass
class RequestItem:
    request_id: str
    build_name: str
    request_file: Path
    request_data: dict[str, Any]
    generated: bool = False


def request_id_from_file(path: Path) -> str:
    stem = path.stem.strip()
    return safe_name(stem, "request")


def collect_requests(output_root: Path) -> list[RequestItem]:
    explicit_file = os.environ.get("REQUEST_FILE", "").strip()
    if explicit_file:
        path = Path(explicit_file)
        if not path.is_file():
            raise FileNotFoundError(f"REQUEST_FILE not found: {path}")
        data = load_json(path)
        request_id = safe_name(str(data.get("request_id") or request_id_from_file(path)), "request")
        build_name = build_name_from_request(data, request_id)
        return [RequestItem(request_id=request_id, build_name=build_name, request_file=path, request_data=data)]

    request_dir = Path(os.environ.get("REQUEST_DIR", "/mnt/request"))
    request_glob = os.environ.get("REQUEST_GLOB", "requests/*.json")
    if request_dir.is_dir():
        found: list[RequestItem] = []
        for raw_path in sorted(glob.glob(str(request_dir / request_glob), recursive=True)):
            path = Path(raw_path)
            if not path.is_file():
                continue
            data = load_json(path)
            request_id = safe_name(str(data.get("request_id") or request_id_from_file(path)), "request")
            build_name = build_name_from_request(data, request_id)
            found.append(RequestItem(request_id=request_id, build_name=build_name, request_file=path, request_data=data))
        if found:
            return found

    generated_request = output_root / "_generated_request.json"
    generated_data = default_request()
    write_json(generated_request, generated_data)
    return [
        RequestItem(
            request_id=safe_name(str(generated_data.get("request_id") or "env-request"), "request"),
            build_name=build_name_from_request(generated_data, "env-request"),
            request_file=generated_request,
            request_data=generated_data,
            generated=True,
        )
    ]


def ensure_unique_request_items(items: list[RequestItem]) -> list[RequestItem]:
    request_counts: dict[str, int] = {}
    build_counts: dict[str, int] = {}
    out: list[RequestItem] = []
    for item in items:
        request_base = item.request_id
        build_base = item.build_name
        request_counts[request_base] = request_counts.get(request_base, 0) + 1
        build_counts[build_base] = build_counts.get(build_base, 0) + 1
        request_id = request_base if request_counts[request_base] == 1 else f"{request_base}-{request_counts[request_base]}"
        build_name = build_base if build_counts[build_base] == 1 else f"{build_base}-{build_counts[build_base]}"
        out.append(
            RequestItem(
                request_id=request_id,
                build_name=build_name,
                request_file=item.request_file,
                request_data=item.request_data,
                generated=item.generated,
            )
        )
    return out


def contract_path(source_root: Path) -> Path:
    explicit = os.environ.get("BUILDER_CONTRACT_FILE", "").strip()
    if explicit:
        path = Path(explicit)
    else:
        path = source_root / "tools" / "builder" / "contract.json"
    if not path.is_file():
        raise FileNotFoundError(f"Builder contract not found: {path}")
    return path


def load_contract(source_root: Path) -> dict[str, Any]:
    path = contract_path(source_root)
    data = load_json(path)
    if data.get("format") != "builder_contract_v1":
        raise ValueError(f"Unsupported builder contract format in {path}")
    if not isinstance(data.get("discover_command"), list) or not data["discover_command"]:
        raise ValueError("discover_command missing from builder contract")
    if not isinstance(data.get("build_command"), list) or not data["build_command"]:
        raise ValueError("build_command missing from builder contract")
    data["_path"] = str(path)
    return data


def run_contract_command(
    source_root: Path,
    contract: dict[str, Any],
    key: str,
    extra_args: list[str],
    extra_env: dict[str, str] | None = None,
) -> int:
    command = [str(part) for part in contract[key]]
    env = os.environ.copy()
    if extra_env:
        env.update(extra_env)
    log(f"[builder] {key}: {' '.join(command + extra_args)}")
    completed = subprocess.run(
        command + extra_args,
        cwd=source_root,
        env=env,
        check=False,
    )
    return int(completed.returncode)


def write_fallback_build_result(
    result_dir: Path,
    request_id: str,
    build_name: str,
    request_file: Path,
    return_code: int,
    error: str,
) -> None:
    data = {
        "format": "builder_build_result_v1",
        "timestamp_utc": utc_now(),
        "request_id": request_id,
        "build_name": build_name,
        "request_file": str(request_file),
        "status": "error",
        "exit_code": return_code,
        "error": {
            "message": error,
        },
        "artifacts": [],
    }
    write_json(result_dir / "meta" / "build_result.json", data)


def discover_context(
    request: RequestItem,
    fallback_workspace_root: Path,
    fallback_source_root: Path,
    context_root: Path,
) -> SourceContext:
    return resolve_source_context(
        request=request.request_data,
        request_file=request.request_file,
        fallback_workspace_root=fallback_workspace_root,
        fallback_source_root=fallback_source_root,
        cache_root=context_root,
    )


def main() -> int:
    output_root = Path(os.environ["OUTPUT_DIR"]).resolve()
    fallback_source_root = Path(os.environ["SOURCE_ROOT"]).resolve()
    fallback_workspace_root = Path(os.environ.get("WORKSPACE_ROOT", str(fallback_source_root))).resolve()
    output_root.mkdir(parents=True, exist_ok=True)
    artifacts_root = output_root / "artifacts"
    artifacts_root.mkdir(parents=True, exist_ok=True)

    requests = ensure_unique_request_items(collect_requests(output_root))
    context_root = output_root / "_contexts"
    context_cache: dict[str, tuple[SourceContext, dict[str, Any], Path]] = {}
    context_request_ids: dict[str, list[str]] = {}
    manifest_entries: list[dict[str, Any]] = []
    failed = False

    for item in requests:
        source_context = discover_context(
            request=item,
            fallback_workspace_root=fallback_workspace_root,
            fallback_source_root=fallback_source_root,
            context_root=context_root,
        )
        if source_context.context_id not in context_cache:
            contract = load_contract(source_context.source_root)
            context_capabilities_path = context_root / source_context.context_id / "capabilities.json"
            discover_rc = run_contract_command(
                source_root=source_context.source_root,
                contract=contract,
                key="discover_command",
                extra_args=[
                    "--workspace-root",
                    str(source_context.workspace_root),
                    "--source-root",
                    str(source_context.source_root),
                    "--output",
                    str(context_capabilities_path),
                ],
                extra_env={
                    "BUILDER_CONTRACT_PATH": str(contract["_path"]),
                },
            )
            if discover_rc != 0:
                log(f"[builder] discover failed with exit code {discover_rc}")
                return discover_rc
            context_cache[source_context.context_id] = (source_context, contract, context_capabilities_path)
        context_request_ids.setdefault(source_context.context_id, []).append(item.request_id)
        _, contract, context_capabilities_path = context_cache[source_context.context_id]

        result_dir = artifacts_root / item.build_name
        result_dir.mkdir(parents=True, exist_ok=True)
        rc = run_contract_command(
            source_root=source_context.source_root,
            contract=contract,
            key="build_command",
            extra_args=[
                "--workspace-root",
                str(source_context.workspace_root),
                "--source-root",
                str(source_context.source_root),
                "--request-file",
                str(item.request_file),
                "--output-dir",
                str(result_dir),
                "--work-root",
                "/work/run",
            ],
            extra_env={
                "BUILDER_REQUEST_ID": item.request_id,
                "BUILDER_BUILD_NAME": item.build_name,
                "BUILDER_REQUEST_FILE": str(item.request_file),
                "BUILDER_OUTPUT_DIR": str(result_dir),
            },
        )
        result_path = result_dir / "meta" / "build_result.json"
        if rc != 0 and not result_path.is_file():
            write_fallback_build_result(
                result_dir=result_dir,
                request_id=item.request_id,
                build_name=item.build_name,
                request_file=item.request_file,
                return_code=rc,
                error="adapter build command failed before emitting build_result.json",
            )
        result_data = load_json(result_path) if result_path.is_file() else {
            "status": "error",
            "exit_code": rc,
        }
        status = str(result_data.get("status", "error"))
        exit_code = int(result_data.get("exit_code", rc) or rc)
        if status != "ok" or exit_code != 0:
            failed = True
        manifest_entries.append(
            {
                "request_id": item.request_id,
                "build_name": item.build_name,
                "request_file": str(item.request_file),
                "generated_request": item.generated,
                "result_dir": str(result_dir),
                "build_result": str(result_path),
                "capabilities": str(context_capabilities_path),
                "source_context": {
                    "context_id": source_context.context_id,
                    "mode": source_context.mode,
                    "workspace_root": str(source_context.workspace_root),
                    "source_root": str(source_context.source_root),
                    "primary_mount_as": source_context.primary_mount_as,
                    "request_has_sources": source_context.request_has_sources,
                    "sources": source_context.sources,
                },
                "status": status,
                "exit_code": exit_code,
            }
        )

    capabilities_path = output_root / "capabilities.json"
    if len(context_cache) == 1:
        _, _, only_capabilities = next(iter(context_cache.values()))
        write_json(capabilities_path, load_json(only_capabilities))
    else:
        write_json(
            capabilities_path,
            {
                "format": "generic_builder_capabilities_index_v1",
                "timestamp_utc": utc_now(),
                "contexts": [
                    {
                        "context_id": context_id,
                        "request_ids": context_request_ids.get(context_id, []),
                        "capabilities": str(cap_path),
                        "contract_file": str(contract["_path"]),
                        "workspace_root": str(source_context.workspace_root),
                        "source_root": str(source_context.source_root),
                    }
                    for context_id, (source_context, contract, cap_path) in context_cache.items()
                ],
            },
        )

    manifest = {
        "format": "generic_builder_manifest_v1",
        "timestamp_utc": utc_now(),
        "source_root": str(fallback_source_root),
        "artifacts_root": str(artifacts_root),
        "capabilities": str(capabilities_path),
        "request_count": len(manifest_entries),
        "status": "error" if failed else "ok",
        "contexts": [
            {
                "context_id": context_id,
                "request_ids": context_request_ids.get(context_id, []),
                "contract_file": str(contract["_path"]),
                "workspace_root": str(source_context.workspace_root),
                "source_root": str(source_context.source_root),
                "mode": source_context.mode,
                "request_has_sources": source_context.request_has_sources,
            }
            for context_id, (source_context, contract, _) in context_cache.items()
        ],
        "requests": manifest_entries,
    }
    write_json(output_root / "builder_manifest.json", manifest)
    return 1 if failed else 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:  # pragma: no cover - defensive container error path
        log(f"[builder] fatal error: {exc}")
        raise
