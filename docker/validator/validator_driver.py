#!/usr/bin/env python3
"""Generic request/adapter driver for the Docker validator."""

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


def split_tokens(raw: str) -> list[str]:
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


def default_build_request() -> dict[str, Any]:
    targets = split_tokens(os.environ.get("TARGETS", "all")) or ["all"]
    return {
        "format": "builder_request_v1",
        "request_id": "env-request-build",
        "build": {
            "type": os.environ.get("BUILD_TYPE", "Release"),
            "generator": os.environ.get("CMAKE_GENERATOR", "Ninja"),
            "toolchain_file": os.environ.get("CMAKE_TOOLCHAIN_FILE", ""),
            "targets": targets,
            "infinity_build_examples": bool_env("INFINITY_BUILD_EXAMPLES", "OFF"),
            "infinity_build_mcu": bool_env("INFINITY_BUILD_MCU", "OFF"),
            "infinity_enable_tests": bool_env("INFINITY_ENABLE_TESTS", "OFF"),
            "output_files_mode": os.environ.get("OUTPUT_FILES_MODE", "full"),
            "firmware_name": os.environ.get("FW_OUTPUT_NAME", "firmware.bin"),
            "emit_debug_artifacts": bool_env("EMIT_DEBUG_ARTIFACTS", "OFF"),
            "cmake_args": load_extra_args(),
        },
    }


def default_request() -> dict[str, Any]:
    mode = os.environ.get("VALIDATION_MODE", "artifact_inspect").strip() or "artifact_inspect"
    request: dict[str, Any] = {
        "format": "validator_request_v1",
        "request_id": "env-request",
        "metadata": {
            "origin": "docker_env_fallback",
        },
        "validation": {
            "mode": mode,
            "artifact_path": os.environ.get("VALIDATION_ARTIFACT_PATH", "").strip(),
            "artifact_manifest": os.environ.get("VALIDATION_ARTIFACT_MANIFEST", "").strip(),
            "expected_artifacts": split_tokens(os.environ.get("VALIDATION_EXPECT_ARTIFACTS", "")),
            "build_request_file": os.environ.get("VALIDATION_BUILD_REQUEST_FILE", "").strip(),
        },
    }
    if mode == "build_inspect" and not request["validation"]["build_request_file"]:
        request["validation"]["build_request"] = default_build_request()
    return request


@dataclass
class RequestItem:
    request_id: str
    request_file: Path
    request_data: dict[str, Any]
    generated: bool = False


def request_id_from_file(path: Path) -> str:
    stem = path.stem.strip()
    return stem or "request"


def collect_requests(output_root: Path) -> list[RequestItem]:
    explicit_file = os.environ.get("REQUEST_FILE", "").strip()
    if explicit_file:
        path = Path(explicit_file)
        if not path.is_file():
            raise FileNotFoundError(f"REQUEST_FILE not found: {path}")
        data = load_json(path)
        request_id = str(data.get("request_id") or request_id_from_file(path))
        return [RequestItem(request_id=request_id, request_file=path, request_data=data)]

    request_dir = Path(os.environ.get("REQUEST_DIR", "/mnt/request"))
    request_glob = os.environ.get("REQUEST_GLOB", "requests/*.json")
    if request_dir.is_dir():
        found: list[RequestItem] = []
        for raw_path in sorted(glob.glob(str(request_dir / request_glob), recursive=True)):
            path = Path(raw_path)
            if not path.is_file():
                continue
            data = load_json(path)
            request_id = str(data.get("request_id") or request_id_from_file(path))
            found.append(RequestItem(request_id=request_id, request_file=path, request_data=data))
        if found:
            return found

    generated_request = output_root / "_generated_validation_request.json"
    generated_data = default_request()
    write_json(generated_request, generated_data)
    return [RequestItem(request_id="env-request", request_file=generated_request, request_data=generated_data, generated=True)]


def ensure_unique_request_ids(items: list[RequestItem]) -> list[RequestItem]:
    counts: dict[str, int] = {}
    out: list[RequestItem] = []
    for item in items:
        base = item.request_id
        counts[base] = counts.get(base, 0) + 1
        if counts[base] == 1:
            out.append(item)
            continue
        out.append(
            RequestItem(
                request_id=f"{base}-{counts[base]}",
                request_file=item.request_file,
                request_data=item.request_data,
                generated=item.generated,
            )
        )
    return out


def contract_path(source_root: Path) -> Path:
    explicit = os.environ.get("VALIDATOR_CONTRACT_FILE", "").strip()
    if explicit:
        path = Path(explicit)
    else:
        path = source_root / "tools" / "validator" / "contract.json"
    if not path.is_file():
        raise FileNotFoundError(f"Validator contract not found: {path}")
    return path


def load_contract(source_root: Path) -> dict[str, Any]:
    path = contract_path(source_root)
    data = load_json(path)
    if data.get("format") != "validator_contract_v1":
        raise ValueError(f"Unsupported validator contract format in {path}")
    if not isinstance(data.get("discover_command"), list) or not data["discover_command"]:
        raise ValueError("discover_command missing from validator contract")
    if not isinstance(data.get("validate_command"), list) or not data["validate_command"]:
        raise ValueError("validate_command missing from validator contract")
    data["_path"] = str(path)
    return data


def run_contract_command(source_root: Path, contract: dict[str, Any], key: str, extra_args: list[str], extra_env: dict[str, str] | None = None) -> int:
    command = [str(part) for part in contract[key]]
    env = os.environ.copy()
    if extra_env:
        env.update(extra_env)
    log(f"[validator] {key}: {' '.join(command + extra_args)}")
    completed = subprocess.run(command + extra_args, cwd=source_root, env=env, check=False)
    return int(completed.returncode)


def write_fallback_validation_result(result_dir: Path, request_id: str, request_file: Path, return_code: int, error: str) -> None:
    data = {
        "format": "validator_validation_result_v1",
        "timestamp_utc": utc_now(),
        "request_id": request_id,
        "request_file": str(request_file),
        "status": "error",
        "exit_code": return_code,
        "error": {"message": error},
        "artifacts": [],
    }
    write_json(result_dir / "validation_result.json", data)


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

    requests = ensure_unique_request_ids(collect_requests(output_root))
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
            context_capabilities_path = context_root / source_context.context_id / "validation_capabilities.json"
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
                extra_env={"VALIDATOR_CONTRACT_PATH": str(contract["_path"])},
            )
            if discover_rc != 0:
                log(f"[validator] discover failed with exit code {discover_rc}")
                return discover_rc
            context_cache[source_context.context_id] = (source_context, contract, context_capabilities_path)
        context_request_ids.setdefault(source_context.context_id, []).append(item.request_id)
        _, contract, context_capabilities_path = context_cache[source_context.context_id]

        result_dir = output_root / item.request_id
        result_dir.mkdir(parents=True, exist_ok=True)
        rc = run_contract_command(
            source_root=source_context.source_root,
            contract=contract,
            key="validate_command",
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
                "VALIDATOR_REQUEST_ID": item.request_id,
                "VALIDATOR_REQUEST_FILE": str(item.request_file),
                "VALIDATOR_OUTPUT_DIR": str(result_dir),
            },
        )
        result_path = result_dir / "validation_result.json"
        if rc != 0 and not result_path.is_file():
            write_fallback_validation_result(result_dir, item.request_id, item.request_file, rc, "adapter validate command failed before emitting validation_result.json")
        result_data = load_json(result_path) if result_path.is_file() else {"status": "error", "exit_code": rc}
        status = str(result_data.get("status", "error"))
        exit_code = int(result_data.get("exit_code", rc) or rc)
        if status != "ok" or exit_code != 0:
            failed = True
        manifest_entries.append(
            {
                "request_id": item.request_id,
                "request_file": str(item.request_file),
                "generated_request": item.generated,
                "result_dir": str(result_dir),
                "validation_result": str(result_path),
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

    capabilities_path = output_root / "validation_capabilities.json"
    if len(context_cache) == 1:
        _, _, only_capabilities = next(iter(context_cache.values()))
        write_json(capabilities_path, load_json(only_capabilities))
    else:
        write_json(
            capabilities_path,
            {
                "format": "generic_validator_capabilities_index_v1",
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
        "format": "generic_validator_manifest_v1",
        "timestamp_utc": utc_now(),
        "source_root": str(fallback_source_root),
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
    write_json(output_root / "validator_manifest.json", manifest)
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
