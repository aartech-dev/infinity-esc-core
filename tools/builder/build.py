#!/usr/bin/env python3
"""Build adapter for the generic Docker builder."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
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


def load_json(path: Path) -> dict[str, Any]:
    with path.open("r", encoding="utf-8") as handle:
        data = json.load(handle)
    if not isinstance(data, dict):
        raise ValueError(f"JSON object expected in {path}")
    return data


def safe_request_id(value: str) -> str:
    out = []
    for char in value.strip():
        if char.isalnum() or char in ("-", "_", "."):
            out.append(char)
        else:
            out.append("-")
    return "".join(out).strip("-") or "request"


def rel(path: Path, root: Path) -> str:
    try:
        return str(path.relative_to(root)).replace("\\", "/")
    except ValueError:
        return str(path).replace("\\", "/")


def copy_source_tree(workspace_root: Path, workspace_copy_root: Path) -> None:
    if workspace_copy_root.exists():
        shutil.rmtree(workspace_copy_root)

    def _ignore(path: str, names: list[str]) -> set[str]:
        ignored: set[str] = set()
        for name in names:
            if name in {".git", ".venv", "__pycache__"}:
                ignored.add(name)
                continue
            if name.startswith("build"):
                ignored.add(name)
        return ignored

    shutil.copytree(workspace_root, workspace_copy_root, ignore=_ignore)


def resolve_dest(base: Path, dest: str) -> Path:
    target = (base / dest).resolve()
    base_resolved = base.resolve()
    if target == base_resolved or base_resolved in target.parents:
        return target
    raise ValueError(f"Overlay destination escapes workspace root: {dest}")


def apply_attachments(
    request: dict[str, Any],
    request_file: Path,
    workspace_source: Path,
) -> list[dict[str, str]]:
    applied: list[dict[str, str]] = []
    attachments = request.get("attachments", [])
    if not isinstance(attachments, list):
        raise ValueError("attachments must be a list")

    for item in attachments:
        if not isinstance(item, dict):
            raise ValueError("attachments entries must be objects")
        source_value = str(item.get("source", "")).strip()
        dest_value = str(item.get("dest", "")).strip()
        if not source_value or not dest_value:
            raise ValueError("attachments entries require source and dest")
        source_path = Path(source_value)
        if not source_path.is_absolute():
            source_path = (request_file.parent / source_path).resolve()
        if not source_path.exists():
            raise FileNotFoundError(f"attachment source not found: {source_path}")
        dest_path = resolve_dest(workspace_source, dest_value)
        dest_path.parent.mkdir(parents=True, exist_ok=True)
        if source_path.is_dir():
            shutil.copytree(source_path, dest_path, dirs_exist_ok=True)
        else:
            shutil.copy2(source_path, dest_path)
        applied.append(
            {
                "source": str(source_path),
                "dest": rel(dest_path, workspace_source),
            }
        )
    return applied


def apply_generated_files(
    request: dict[str, Any],
    workspace_source: Path,
) -> list[dict[str, str]]:
    applied: list[dict[str, str]] = []
    generated_files = request.get("generated_files", [])
    if not isinstance(generated_files, list):
        raise ValueError("generated_files must be a list")

    for item in generated_files:
        if not isinstance(item, dict):
            raise ValueError("generated_files entries must be objects")
        dest_value = str(item.get("dest", "")).strip()
        if not dest_value:
            raise ValueError("generated_files entries require dest")
        dest_path = resolve_dest(workspace_source, dest_value)
        dest_path.parent.mkdir(parents=True, exist_ok=True)
        if "json" in item:
            with dest_path.open("w", encoding="utf-8", newline="\n") as handle:
                json.dump(item["json"], handle, indent=2, sort_keys=False)
                handle.write("\n")
            applied.append({"dest": rel(dest_path, workspace_source), "mode": "json"})
        elif "content" in item:
            dest_path.write_text(str(item["content"]), encoding="utf-8", newline="\n")
            applied.append({"dest": rel(dest_path, workspace_source), "mode": "text"})
        else:
            raise ValueError("generated_files entries require json or content")
    return applied


def cmake_value(value: Any) -> str:
    if isinstance(value, bool):
        return "ON" if value else "OFF"
    if value is None:
        return ""
    if isinstance(value, list):
        return ";".join(str(item) for item in value)
    return str(value)


def collect_cmake_args(build_cfg: dict[str, Any]) -> list[str]:
    args: list[str] = []
    raw_args = build_cfg.get("cmake_args", [])
    if raw_args:
        if not isinstance(raw_args, list):
            raise ValueError("build.cmake_args must be a list")
        args.extend(str(item) for item in raw_args)
    cache_values = build_cfg.get("cmake_cache", {})
    if cache_values:
        if not isinstance(cache_values, dict):
            raise ValueError("build.cmake_cache must be an object")
        for key, value in cache_values.items():
            args.append(f"-D{key}={cmake_value(value)}")
    return args


def expand_placeholders(value: str, mapping: dict[str, str]) -> str:
    out = value
    for key, replacement in mapping.items():
        out = out.replace("${" + key + "}", replacement)
    return out


def split_targets(value: Any, build_examples: bool) -> list[str]:
    if isinstance(value, list):
        out = [str(item).strip() for item in value if str(item).strip()]
        return out or (["firmware_elf"] if build_examples else ["all"])
    if isinstance(value, str):
        tokens = [token.strip() for token in value.replace(",", " ").split() if token.strip()]
        return tokens or (["firmware_elf"] if build_examples else ["all"])
    return ["firmware_elf"] if build_examples else ["all"]


def run_streaming(command: list[str], cwd: Path, log_path: Path, env: dict[str, str]) -> None:
    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("a", encoding="utf-8", newline="\n") as handle:
        handle.write(f"$ {' '.join(command)}\n")
        handle.flush()
        process = subprocess.Popen(
            command,
            cwd=cwd,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
            env=env,
        )
        assert process.stdout is not None
        for line in process.stdout:
            sys.stdout.write(line)
            handle.write(line)
        return_code = process.wait()
        if return_code != 0:
            raise subprocess.CalledProcessError(return_code, command)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def maybe_copy(src: Path, dest: Path) -> Path | None:
    if not src.is_file():
        return None
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dest)
    return dest


def collect_artifacts(
    build_dir: Path,
    output_dir: Path,
    firmware_name: str,
    output_files_mode: str,
) -> list[dict[str, Any]]:
    artifacts: list[Path] = []
    firmware_dir = build_dir / "examples" / "firmware"
    if firmware_dir.is_dir():
        if output_files_mode == "full":
            for path in sorted(firmware_dir.iterdir()):
                if path.is_file():
                    dest_name = firmware_name if path.name == "firmware.bin" else path.name
                    copied = maybe_copy(path, output_dir / dest_name)
                    if copied:
                        artifacts.append(copied)
        else:
            selected = [
                ("firmware.bin", firmware_name),
                ("firmware.elf", "firmware.elf"),
                ("firmware.hex", "firmware.hex"),
                ("firmware_layout.txt", "firmware_layout.txt"),
            ]
            for src_name, dest_name in selected:
                copied = maybe_copy(firmware_dir / src_name, output_dir / dest_name)
                if copied:
                    artifacts.append(copied)

    if output_files_mode == "full":
        copied = maybe_copy(build_dir / "CMakeCache.txt", output_dir / "CMakeCache.txt")
        if copied:
            artifacts.append(copied)

    result: list[dict[str, Any]] = []
    for path in artifacts:
        result.append(
            {
                "name": path.name,
                "path": path.name,
                "size_bytes": path.stat().st_size,
                "sha256": sha256_file(path),
            }
        )
    return result


def git_commit(source_root: Path) -> str:
    if not (source_root / ".git").exists():
        return ""
    try:
        completed = subprocess.run(
            ["git", "-C", str(source_root), "rev-parse", "HEAD"],
            check=False,
            capture_output=True,
            text=True,
            encoding="utf-8",
        )
    except FileNotFoundError:
        return ""
    if completed.returncode != 0:
        return ""
    return completed.stdout.strip()


def write_status_file(output_dir: Path, request_id: str, status: str, exit_code: int, status_file_name: str) -> None:
    data = {
        "format": "builder_status_v1",
        "timestamp_utc": utc_now(),
        "request_id": request_id,
        "status": status,
        "exit_code": exit_code,
        "log_file": "build.log",
        "result_file": "build_result.json",
    }
    write_json(output_dir / status_file_name, data)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--workspace-root", required=False)
    parser.add_argument("--source-root", required=True)
    parser.add_argument("--request-file", required=True)
    parser.add_argument("--output-dir", required=True)
    parser.add_argument("--work-root", required=True)
    args = parser.parse_args()

    workspace_root_input = Path(args.workspace_root or args.source_root).resolve()
    source_root = Path(args.source_root).resolve()
    request_file = Path(args.request_file).resolve()
    output_dir = Path(args.output_dir).resolve()
    work_root = Path(args.work_root).resolve()

    request = load_json(request_file)
    if request.get("format") != "builder_request_v1":
        raise ValueError(f"Unsupported request format in {request_file}")

    request_id = safe_request_id(str(request.get("request_id") or os.environ.get("BUILDER_REQUEST_ID") or request_file.stem))
    build_cfg = request.get("build", {})
    if not isinstance(build_cfg, dict):
        raise ValueError("build must be an object")

    output_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(request_file, output_dir / "request.json")

    request_work_root = work_root / request_id
    workspace_copy_root = request_work_root / "workspace"
    try:
        source_subpath = source_root.relative_to(workspace_root_input)
    except ValueError:
        source_subpath = Path(".")
    workspace_source = workspace_copy_root / source_subpath
    build_dir = request_work_root / "build"
    log_path = output_dir / "build.log"
    status_file_name = os.environ.get("BUILD_STATUS_FILE", "build_status.json")

    build_examples = bool(build_cfg.get("infinity_build_examples", True))
    build_mcu = bool(build_cfg.get("infinity_build_mcu", True))
    enable_tests = bool(build_cfg.get("infinity_enable_tests", False))
    emit_debug_artifacts = bool(build_cfg.get("emit_debug_artifacts", False))
    build_type = str(build_cfg.get("type", os.environ.get("BUILD_TYPE", "Release")))
    generator = str(build_cfg.get("generator", os.environ.get("CMAKE_GENERATOR", "Ninja")))
    toolchain_file = str(build_cfg.get("toolchain_file", os.environ.get("CMAKE_TOOLCHAIN_FILE", "")))
    firmware_name = str(build_cfg.get("firmware_name", os.environ.get("FW_OUTPUT_NAME", "firmware.bin")))
    output_files_mode = str(build_cfg.get("output_files_mode", os.environ.get("OUTPUT_FILES_MODE", "firmware_only")))
    try_compile_target_type = str(build_cfg.get("cmake_try_compile_target_type", "STATIC_LIBRARY"))
    jobs = int(build_cfg.get("jobs") or os.environ.get("BUILD_JOBS", "1"))
    targets = split_targets(build_cfg.get("targets"), build_examples)
    cmake_args = collect_cmake_args(build_cfg)

    command_env = os.environ.copy()
    for key, value in dict(build_cfg.get("env", {})).items():
        command_env[str(key)] = str(value)

    exit_code = 0
    artifacts: list[dict[str, Any]] = []
    overlays: dict[str, Any] = {"attachments": [], "generated_files": []}
    error_message = ""

    try:
        if request_work_root.exists():
            shutil.rmtree(request_work_root)
        request_work_root.mkdir(parents=True, exist_ok=True)
        copy_source_tree(workspace_root_input, workspace_copy_root)
        overlays["attachments"] = apply_attachments(request, request_file, workspace_copy_root)
        overlays["generated_files"] = apply_generated_files(request, workspace_copy_root)
        placeholder_map = {
            "WORKSPACE_ROOT": str(workspace_copy_root),
            "SOURCE_ROOT": str(workspace_source),
        }
        toolchain_file = expand_placeholders(toolchain_file, placeholder_map)
        cmake_args = [expand_placeholders(arg, placeholder_map) for arg in cmake_args]
        for key, value in list(command_env.items()):
            command_env[key] = expand_placeholders(str(value), placeholder_map)

        configure_cmd = [
            "cmake",
            "-S",
            str(workspace_source),
            "-B",
            str(build_dir),
            "-G",
            generator,
            f"-DCMAKE_BUILD_TYPE={build_type}",
            f"-DINFINITY_BUILD_MCU={'ON' if build_mcu else 'OFF'}",
            f"-DINFINITY_ENABLE_TESTS={'ON' if enable_tests else 'OFF'}",
            f"-DINFINITY_BUILD_EXAMPLES={'ON' if build_examples else 'OFF'}",
            f"-DEMIT_DEBUG_ARTIFACTS={'ON' if emit_debug_artifacts else 'OFF'}",
        ]
        if try_compile_target_type:
            configure_cmd.append(f"-DCMAKE_TRY_COMPILE_TARGET_TYPE={try_compile_target_type}")
        if toolchain_file:
            configure_cmd.append(f"-DCMAKE_TOOLCHAIN_FILE={toolchain_file}")
        configure_cmd.extend(cmake_args)

        build_env = command_env.copy()
        build_env["CMAKE_BUILD_PARALLEL_LEVEL"] = str(max(1, jobs))

        run_streaming(configure_cmd, cwd=workspace_source, log_path=log_path, env=build_env)

        for target in targets:
            build_cmd = [
                "cmake",
                "--build",
                str(build_dir),
                "--target",
                target,
                "-j",
                str(max(1, jobs)),
            ]
            run_streaming(build_cmd, cwd=workspace_source, log_path=log_path, env=build_env)

        artifacts = collect_artifacts(
            build_dir=build_dir,
            output_dir=output_dir,
            firmware_name=firmware_name,
            output_files_mode=output_files_mode,
        )
        status = "ok"
    except Exception as exc:
        exit_code = getattr(exc, "returncode", 1) or 1
        error_message = str(exc)
        status = "error"

    result = {
        "format": "builder_build_result_v1",
        "timestamp_utc": utc_now(),
        "request_id": request_id,
        "request_file": str(request_file),
        "status": status,
        "exit_code": exit_code,
        "source": {
            "workspace_root": str(workspace_root_input),
            "source_root": str(source_root),
            "workspace_copy_root": str(workspace_copy_root),
            "workspace_source": str(workspace_source),
            "git_commit": git_commit(source_root),
        },
        "build": {
            "type": build_type,
            "generator": generator,
            "toolchain_file": toolchain_file,
            "targets": targets,
            "jobs": max(1, jobs),
            "infinity_build_examples": build_examples,
            "infinity_build_mcu": build_mcu,
            "infinity_enable_tests": enable_tests,
            "emit_debug_artifacts": emit_debug_artifacts,
            "output_files_mode": output_files_mode,
            "firmware_name": firmware_name,
            "cmake_args": cmake_args,
        },
        "overlays": overlays,
        "artifacts": artifacts,
        "metadata": request.get("metadata", {}),
    }
    if error_message:
        result["error"] = {"message": error_message}

    write_json(output_dir / "build_result.json", result)
    write_status_file(output_dir, request_id, status, exit_code, status_file_name)
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
