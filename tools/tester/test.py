#!/usr/bin/env python3
"""Test adapter for the generic Docker tester."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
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


def collect_cmake_args(test_cfg: dict[str, Any]) -> list[str]:
    args: list[str] = []
    raw_args = test_cfg.get("cmake_args", [])
    if raw_args:
        if not isinstance(raw_args, list):
            raise ValueError("test.cmake_args must be a list")
        args.extend(str(item) for item in raw_args)
    cache_values = test_cfg.get("cmake_cache", {})
    if cache_values:
        if not isinstance(cache_values, dict):
            raise ValueError("test.cmake_cache must be an object")
        for key, value in cache_values.items():
            args.append(f"-D{key}={cmake_value(value)}")
    return args


def expand_placeholders(value: str, mapping: dict[str, str]) -> str:
    out = value
    for key, replacement in mapping.items():
        out = out.replace("${" + key + "}", replacement)
    return out


def split_tokens(value: Any, default: list[str]) -> list[str]:
    if isinstance(value, list):
        out = [str(item).strip() for item in value if str(item).strip()]
        return out or list(default)
    if isinstance(value, str):
        tokens = [token.strip() for token in value.replace(",", " ").split() if token.strip()]
        return tokens or list(default)
    return list(default)


def split_ctest_args(value: Any) -> list[str]:
    if isinstance(value, list):
        return [str(item) for item in value]
    if isinstance(value, str):
        return value.split() if value.strip() else []
    return []


def should_skip_path(path: Path) -> bool:
    for part in path.parts:
        if part in {".git", ".venv", "__pycache__"}:
            return True
        if part.startswith("build"):
            return True
    return False


def discover_workspace_test_chains(workspace_root: Path) -> list[dict[str, str]]:
    entries: list[dict[str, str]] = []
    for path in sorted(workspace_root.rglob("run_*.py")):
        if should_skip_path(path):
            continue
        if path.parent.name not in {"tester", "validator"}:
            continue
        if path.parent.parent.name != "tests":
            continue
        repo_root = path.parent.parent.parent
        entries.append(
            {
                "id": rel(path, workspace_root).replace("/", "__").removesuffix(".py"),
                "kind": path.parent.name,
                "runner": str(path),
                "repo_root": rel(repo_root, workspace_root),
            }
        )
    return entries


def select_workspace_test_chains(
    discovered: list[dict[str, str]],
    selected_ids: list[str],
    auto_discover: bool,
) -> list[dict[str, str]]:
    if selected_ids:
        selected_set = set(selected_ids)
        out = [item for item in discovered if item["id"] in selected_set]
        missing = [item for item in selected_ids if item not in {chain["id"] for chain in out}]
        if missing:
            raise ValueError("requested workspace chains not found: " + ", ".join(missing))
        return out
    if auto_discover:
        return discovered
    return []


def copy_tree_contents(src: Path, dest: Path) -> list[Path]:
    copied: list[Path] = []
    if not src.exists():
        return copied
    for path in sorted(src.rglob("*")):
        if not path.is_file():
            continue
        target = dest / path.relative_to(src)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, target)
        copied.append(target)
    return copied


def run_workspace_test_chains(
    chains: list[dict[str, str]],
    workspace_copy_root: Path,
    log_path: Path,
    env: dict[str, str],
    request_work_root: Path,
    output_dir: Path,
) -> list[dict[str, Any]]:
    results: list[dict[str, Any]] = []
    chain_output_root = request_work_root / "workspace_chain_outputs"
    chain_work_root = request_work_root / "workspace_chain_work"
    copied_root = output_dir / "workspace_chains"

    for chain in chains:
        chain_id = chain["id"]
        runner_rel = chain["runner"]
        runner_path = workspace_copy_root / runner_rel
        if not runner_path.is_file():
            raise FileNotFoundError(f"workspace chain runner not found: {runner_path}")

        output_root = chain_output_root / chain_id
        work_root = chain_work_root / chain_id
        output_root.mkdir(parents=True, exist_ok=True)
        work_root.mkdir(parents=True, exist_ok=True)

        command = [sys.executable, str(runner_path), "--output-root", str(output_root), "--work-root", str(work_root)]
        run_streaming(command, cwd=workspace_copy_root, log_path=log_path, env=env)

        copied = copy_tree_contents(output_root, copied_root / chain_id)
        results.append(
            {
                "id": chain_id,
                "kind": chain["kind"],
                "runner": runner_rel,
                "repo_root": chain["repo_root"],
                "output_dir": rel(copied_root / chain_id, output_dir),
                "artifacts": [
                    {
                        "name": path.name,
                        "path": rel(path, output_dir),
                        "size_bytes": path.stat().st_size,
                        "sha256": sha256_file(path),
                    }
                    for path in copied
                ],
            }
        )

    return results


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


def maybe_copy(src: Path, dest: Path) -> Path | None:
    if not src.is_file():
        return None
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dest)
    return dest


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def collect_artifacts(build_dir: Path, output_dir: Path) -> list[dict[str, Any]]:
    copied: list[Path] = []
    for src, dest_name in [
        (build_dir / "CMakeCache.txt", "CMakeCache.txt"),
        (build_dir / "Testing" / "Temporary" / "LastTest.log", "LastTest.log"),
        (build_dir / "Testing" / "Temporary" / "LastTestsFailed.log", "LastTestsFailed.log"),
    ]:
        copied_path = maybe_copy(src, output_dir / dest_name)
        if copied_path:
            copied.append(copied_path)

    result: list[dict[str, Any]] = []
    for path in copied:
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


def write_status_file(output_dir: Path, request_id: str, status: str, exit_code: int) -> None:
    data = {
        "format": "tester_status_v1",
        "timestamp_utc": utc_now(),
        "request_id": request_id,
        "status": status,
        "exit_code": exit_code,
        "log_file": "test.log",
        "result_file": "test_result.json",
    }
    write_json(output_dir / "test_status.json", data)


def is_multi_config_generator(generator: str) -> bool:
    lowered = generator.lower()
    return (
        "visual studio" in lowered
        or "xcode" in lowered
        or "multi-config" in lowered
    )


def list_ctest_tests(build_dir: Path, build_type: str, multi_config: bool, env: dict[str, str]) -> list[str]:
    command = ["ctest", "--test-dir", str(build_dir), "--show-only=json-v1"]
    if multi_config:
        command.extend(["-C", build_type])
    completed = subprocess.run(
        command,
        cwd=build_dir,
        env=env,
        check=False,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if completed.returncode != 0:
        return []
    try:
        payload = json.loads(completed.stdout)
    except json.JSONDecodeError:
        return []
    tests = payload.get("tests", [])
    if not isinstance(tests, list):
        return []
    out: list[str] = []
    for item in tests:
        if isinstance(item, dict):
            name = str(item.get("name", "")).strip()
            if name:
                out.append(name)
    return out


def find_test_executable(build_dir: Path, build_type: str, multi_config: bool, test_name: str) -> Path:
    candidates: list[Path] = []
    if multi_config:
        candidates.append(build_dir / "tests" / build_type / f"{test_name}.exe")
        candidates.append(build_dir / build_type / f"{test_name}.exe")
    candidates.append(build_dir / "tests" / f"{test_name}.exe")
    candidates.append(build_dir / "tests" / test_name)
    candidates.append(build_dir / f"{test_name}.exe")
    candidates.append(build_dir / test_name)

    for candidate in candidates:
        if candidate.is_file():
            return candidate

    pattern = f"{test_name}.exe"
    matches = sorted(build_dir.rglob(pattern))
    if matches:
        return matches[0]

    raise FileNotFoundError(f"test executable not found for {test_name}")


def run_direct_tests(
    build_dir: Path,
    build_type: str,
    multi_config: bool,
    test_names: list[str],
    log_path: Path,
    env: dict[str, str],
) -> None:
    for test_name in test_names:
        exe_path = find_test_executable(build_dir, build_type, multi_config, test_name)
        run_streaming([str(exe_path)], cwd=build_dir, log_path=log_path, env=env)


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
    if request.get("format") != "tester_request_v1":
        raise ValueError(f"Unsupported request format in {request_file}")

    request_id = safe_request_id(str(request.get("request_id") or os.environ.get("TESTER_REQUEST_ID") or request_file.stem))
    test_cfg = request.get("test", {})
    if not isinstance(test_cfg, dict):
        raise ValueError("test must be an object")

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
    log_path = output_dir / "test.log"

    build_type = str(test_cfg.get("type", os.environ.get("BUILD_TYPE", "Release")))
    generator = str(test_cfg.get("generator", os.environ.get("CMAKE_GENERATOR", "Ninja")))
    toolchain_file = str(test_cfg.get("toolchain_file", os.environ.get("CMAKE_TOOLCHAIN_FILE", "")))
    try_compile_target_type = str(test_cfg.get("cmake_try_compile_target_type", ""))
    build_mcu = bool(test_cfg.get("infinity_build_mcu", False))
    build_host_tests = bool(test_cfg.get("infinity_build_host_tests", True))
    jobs = int(test_cfg.get("jobs") or os.environ.get("BUILD_JOBS", "1"))
    build_targets = split_tokens(test_cfg.get("build_targets"), ["all"])
    selected_tests = split_tokens(test_cfg.get("tests"), [])
    include_native_ctest = bool(test_cfg.get("include_native_ctest", True))
    auto_workspace_chains = bool(test_cfg.get("auto_workspace_chains", True))
    selected_workspace_chains = split_tokens(test_cfg.get("workspace_chains"), [])
    ctest_args = split_ctest_args(test_cfg.get("ctest_args", ["--output-on-failure"]))
    cmake_args = collect_cmake_args(test_cfg)
    multi_config = is_multi_config_generator(generator)

    command_env = os.environ.copy()
    for key, value in dict(test_cfg.get("env", {})).items():
        command_env[str(key)] = str(value)

    exit_code = 0
    artifacts: list[dict[str, Any]] = []
    overlays: dict[str, Any] = {"attachments": [], "generated_files": []}
    error_message = ""
    available_tests: list[str] = []
    discovered_workspace_chains: list[dict[str, str]] = []
    executed_workspace_chains: list[dict[str, Any]] = []
    executed_regex = ""
    execution_mode = "ctest"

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
        cmake_args = [expand_placeholders(arg, placeholder_map) for arg in cmake_args]
        for key, value in list(command_env.items()):
            command_env[key] = expand_placeholders(str(value), placeholder_map)
        discovered_workspace_chains = discover_workspace_test_chains(workspace_copy_root)
        chains_to_run = select_workspace_test_chains(
            discovered=discovered_workspace_chains,
            selected_ids=selected_workspace_chains,
            auto_discover=auto_workspace_chains,
        )

        test_env = command_env.copy()
        test_env["CMAKE_BUILD_PARALLEL_LEVEL"] = str(max(1, jobs))

        if include_native_ctest:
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
                f"-DINFINITY_BUILD_HOST_TESTS={'ON' if build_host_tests else 'OFF'}",
            ]
            if try_compile_target_type:
                configure_cmd.append(f"-DCMAKE_TRY_COMPILE_TARGET_TYPE={try_compile_target_type}")
            if toolchain_file:
                configure_cmd.append(f"-DCMAKE_TOOLCHAIN_FILE={toolchain_file}")
            configure_cmd.extend(cmake_args)

            run_streaming(configure_cmd, cwd=workspace_source, log_path=log_path, env=test_env)

            for target in build_targets:
                build_cmd = [
                    "cmake",
                    "--build",
                    str(build_dir),
                    "--target",
                    target,
                    "-j",
                    str(max(1, jobs)),
                ]
                if multi_config:
                    build_cmd.extend(["--config", build_type])
                run_streaming(build_cmd, cwd=workspace_source, log_path=log_path, env=test_env)

            available_tests = list_ctest_tests(build_dir, build_type, multi_config, test_env)

            if not available_tests and selected_tests:
                execution_mode = "direct"
                run_direct_tests(
                    build_dir=build_dir,
                    build_type=build_type,
                    multi_config=multi_config,
                    test_names=selected_tests,
                    log_path=log_path,
                    env=test_env,
                )
            else:
                if not available_tests and not selected_tests and not chains_to_run:
                    raise RuntimeError("ctest discovered no tests")

                if available_tests or selected_tests:
                    ctest_cmd = ["ctest", "--test-dir", str(build_dir)]
                    if multi_config:
                        ctest_cmd.extend(["-C", build_type])
                    if selected_tests:
                        executed_regex = "^(" + "|".join(re.escape(name) for name in selected_tests) + ")$"
                        ctest_cmd.extend(["-R", executed_regex])
                    ctest_cmd.extend(ctest_args)
                    run_streaming(ctest_cmd, cwd=workspace_source, log_path=log_path, env=test_env)
        elif not chains_to_run:
            raise RuntimeError("tester request disabled native ctest and discovered no workspace test chains")

        if chains_to_run:
            executed_workspace_chains = run_workspace_test_chains(
                chains=chains_to_run,
                workspace_copy_root=workspace_copy_root,
                log_path=log_path,
                env=test_env,
                request_work_root=request_work_root,
                output_dir=output_dir,
            )

        artifacts = collect_artifacts(build_dir=build_dir, output_dir=output_dir)
        status = "ok"
    except Exception as exc:
        exit_code = getattr(exc, "returncode", 1) or 1
        error_message = str(exc)
        status = "error"

    result = {
        "format": "tester_test_result_v1",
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
        "test": {
            "type": build_type,
            "generator": generator,
            "toolchain_file": toolchain_file,
            "jobs": max(1, jobs),
            "build_targets": build_targets,
            "tests": selected_tests,
            "ctest_args": ctest_args,
            "ctest_regex": executed_regex,
            "execution_mode": execution_mode,
            "include_native_ctest": include_native_ctest,
            "auto_workspace_chains": auto_workspace_chains,
            "infinity_build_mcu": build_mcu,
            "infinity_build_host_tests": build_host_tests,
            "cmake_args": cmake_args,
            "available_tests": available_tests,
            "available_workspace_chains": discovered_workspace_chains,
            "executed_workspace_chains": executed_workspace_chains,
        },
        "overlays": overlays,
        "artifacts": artifacts,
        "metadata": request.get("metadata", {}),
    }
    if error_message:
        result["error"] = {"message": error_message}

    write_json(output_dir / "test_result.json", result)
    write_status_file(output_dir, request_id, status, exit_code)
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
