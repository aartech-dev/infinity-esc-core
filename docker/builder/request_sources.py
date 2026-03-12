#!/usr/bin/env python3
"""Request-driven source materialization helpers for Docker runtimes."""

from __future__ import annotations

import hashlib
import json
import os
import re
import shutil
import shlex
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path, PurePosixPath
from typing import Any


@dataclass(frozen=True)
class SourceContext:
    context_id: str
    mode: str
    workspace_root: Path
    source_root: Path
    primary_mount_as: str
    request_has_sources: bool
    sources: list[dict[str, Any]]


@dataclass(frozen=True)
class SourceCopyPlan:
    include_prefixes: tuple[str, ...]


def load_json(path: Path) -> dict[str, Any]:
    with path.open("r", encoding="utf-8") as handle:
        data = json.load(handle)
    if not isinstance(data, dict):
        raise ValueError(f"JSON object expected in {path}")
    return data


def _env_placeholder_map(request_file: Path) -> dict[str, str]:
    mapping = {
        key: value
        for key, value in os.environ.items()
        if isinstance(value, str)
    }
    mapping.setdefault("LOCAL_ROOT", "/mnt/local")
    mapping["REQUEST_ROOT"] = str(request_file.parent.resolve())
    mapping["REQUEST_DIR"] = mapping["REQUEST_ROOT"]
    return mapping


def expand_placeholders(value: str, request_file: Path) -> str:
    out = value
    for key, replacement in _env_placeholder_map(request_file).items():
        out = out.replace("${" + key + "}", replacement)
    return out


def _normalize_mount_as(value: str) -> str:
    if not value.strip():
        raise ValueError("sources[].mount_as is required")
    normalized = PurePosixPath(value.replace("\\", "/"))
    if normalized.is_absolute():
        raise ValueError(f"sources[].mount_as must be relative: {value}")
    parts = [part for part in normalized.parts if part not in ("", ".")]
    if not parts or any(part == ".." for part in parts):
        raise ValueError(f"sources[].mount_as escapes workspace root: {value}")
    return "/".join(parts)


def _resolve_workspace_dest(workspace_root: Path, mount_as: str) -> Path:
    target = (workspace_root / mount_as).resolve()
    workspace_resolved = workspace_root.resolve()
    if target == workspace_resolved or workspace_resolved in target.parents:
        return target
    raise ValueError(f"sources[].mount_as escapes workspace root: {mount_as}")


def _log_copy(message: str) -> None:
    print(f"[request_sources] {message}", file=sys.stderr, flush=True)


def _normalize_rel_path(value: str) -> str:
    normalized = PurePosixPath(value.replace("\\", "/"))
    parts = [part for part in normalized.parts if part not in ("", ".")]
    if any(part == ".." for part in parts):
        raise ValueError(f"relative path escapes source root: {value}")
    return "/".join(parts)


def _request_build(request: dict[str, Any]) -> dict[str, Any]:
    build = request.get("build")
    return build if isinstance(build, dict) else {}


def _request_cmake_cache(request: dict[str, Any]) -> dict[str, Any]:
    cache = _request_build(request).get("cmake_cache")
    return cache if isinstance(cache, dict) else {}


def _request_bool(value: Any) -> bool:
    if isinstance(value, bool):
        return value
    if isinstance(value, str):
        return value.strip().lower() in {"1", "on", "true", "yes"}
    if isinstance(value, (int, float)):
        return bool(value)
    return False


def _force_context_refresh() -> bool:
    return _request_bool(os.environ.get("FORCE_CONTEXT_REFRESH", "0"))


def _unique_prefixes(values: list[str]) -> tuple[str, ...]:
    normalized = sorted({_normalize_rel_path(value) for value in values if value})
    selected: list[str] = []
    for value in normalized:
        if any(value == existing or value.startswith(existing + "/") for existing in selected):
            continue
        selected.append(value)
    return tuple(selected)


def _extract_mount_relative_path(path_value: str, mount_as: str) -> str | None:
    mount_norm = _normalize_rel_path(mount_as)
    text = path_value.replace("\\", "/")
    markers = (f"/{mount_norm}/", f"{mount_norm}/")
    for marker in markers:
        index = text.find(marker)
        if index < 0:
            continue
        start = index + len(marker)
        return _normalize_rel_path(text[start:])
    return None


def _selected_board_repo_prefix(request: dict[str, Any], board_mount_as: str) -> str | None:
    board_entry = _request_cmake_cache(request).get("INF_ESC_CORE_BOARD_ENTRY")
    if not isinstance(board_entry, str) or not board_entry.strip():
        return None
    rel_path = _extract_mount_relative_path(board_entry.strip(), board_mount_as)
    if not rel_path:
        return None
    parts = rel_path.split("/")
    if len(parts) < 3:
        return None
    return "/".join(parts[:2])


def _board_repo_include_prefixes(repo_prefix: str) -> tuple[str, ...]:
    repo_name = PurePosixPath(repo_prefix).name
    if repo_name == "infinity-esc-board-public-remora":
        return _unique_prefixes(
            [
                f"{repo_prefix}/board.cmake",
                f"{repo_prefix}/boards",
                f"{repo_prefix}/cmake",
                f"{repo_prefix}/include",
                f"{repo_prefix}/src",
            ]
        )
    if repo_name == "infinity-esc-board-private-remora":
        return _unique_prefixes(
            [
                f"{repo_prefix}/board.cmake",
                f"{repo_prefix}/cmake",
                f"{repo_prefix}/include",
                f"{repo_prefix}/linker",
                f"{repo_prefix}/src",
            ]
        )
    return (repo_prefix,)


def _expand_mapping(value: str, mapping: dict[str, str]) -> str:
    out = value
    for key, replacement in mapping.items():
        out = out.replace("${" + key + "}", replacement)
    return out


def _expand_request_value(value: Any, mapping: dict[str, str]) -> Any:
    if isinstance(value, str):
        return _expand_mapping(value, mapping)
    if isinstance(value, list):
        return [_expand_request_value(item, mapping) for item in value]
    if isinstance(value, dict):
        return {key: _expand_request_value(item, mapping) for key, item in value.items()}
    return value


def _cmake_value(value: Any) -> str:
    if isinstance(value, bool):
        return "ON" if value else "OFF"
    if value is None:
        return ""
    if isinstance(value, list):
        return ";".join(str(item) for item in value)
    return str(value)


def _common_local_workspace_root(normalized_sources: list[dict[str, Any]]) -> Path | None:
    local_paths = [str(Path(str(spec["path"])).expanduser().resolve()) for spec in normalized_sources if spec["type"] == "local"]
    if not local_paths:
        return None
    return Path(os.path.commonpath(local_paths)).resolve()


def _probe_placeholder_mapping(
    request_file: Path,
    workspace_root: Path,
    source_root: Path,
) -> dict[str, str]:
    mapping = _env_placeholder_map(request_file)
    mapping["LOCAL_ROOT"] = str(workspace_root)
    mapping["WORKSPACE_ROOT"] = str(workspace_root)
    mapping["SOURCE_ROOT"] = str(source_root)
    return mapping


def _probe_signature(normalized_sources: list[dict[str, Any]], request: dict[str, Any]) -> str:
    payload = json.dumps(
        {
            "sources": normalized_sources,
            "build": _request_build(request),
            "attachments": request.get("attachments", []),
            "generated_files": request.get("generated_files", []),
        },
        indent=None,
        sort_keys=True,
    ).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()[:16]


def _strings_in_payload(value: Any) -> list[str]:
    out: list[str] = []
    if isinstance(value, str):
        out.append(value)
    elif isinstance(value, list):
        for item in value:
            out.extend(_strings_in_payload(item))
    elif isinstance(value, dict):
        for item in value.values():
            out.extend(_strings_in_payload(item))
    return out


def _trim_candidate_path(value: str) -> str:
    trimmed = value.strip().strip("\"'`")
    while trimmed and trimmed[-1] in ",;:)":
        trimmed = trimmed[:-1]
    return trimmed


def _coerce_source_path(candidate: str, source_roots: list[Path], *, allow_directories: bool) -> Path | None:
    raw = _trim_candidate_path(candidate)
    if not raw:
        return None
    if len(raw) > 1024 or "\n" in raw or "\r" in raw or "\t" in raw:
        return None
    for prefix in ("-I", "-isystem", "-T", "-include"):
        if raw.startswith(prefix):
            raw = _trim_candidate_path(raw[len(prefix):])
            break
    if not raw.startswith("/"):
        return None
    allowed_root: Path | None = None
    for root in source_roots:
        root_text = str(root)
        if raw == root_text or raw.startswith(root_text + "/"):
            allowed_root = root
            break
    if allowed_root is None:
        return None
    path = Path(raw)
    try:
        if not path.exists():
            return None
        path_resolved = path.resolve()
    except OSError:
        return None
    if path_resolved.is_dir() and not allow_directories:
        return None
    if path_resolved == allowed_root or allowed_root in path_resolved.parents:
        return path_resolved
    return None


def _extract_source_paths_from_text(text: str, source_roots: list[Path], *, allow_directories: bool) -> set[Path]:
    discovered: set[Path] = set()
    for root in source_roots:
        root_text = re.escape(str(root))
        pattern = re.compile(root_text + r'[^ \t\r\n"\'`;)]*')
        for match in pattern.finditer(text):
            candidate = _coerce_source_path(match.group(0), source_roots, allow_directories=allow_directories)
            if candidate is not None:
                discovered.add(candidate)
    return discovered


def _collect_trace_paths(trace_path: Path, source_roots: list[Path]) -> set[Path]:
    discovered: set[Path] = set()
    if not trace_path.is_file():
        return discovered
    for raw_line in trace_path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw_line.strip()
        if not line or not line.startswith("{"):
            continue
        try:
            payload = json.loads(line)
        except json.JSONDecodeError:
            continue
        for text in _strings_in_payload(payload):
            candidate = _coerce_source_path(text, source_roots, allow_directories=False)
            if candidate is not None:
                discovered.add(candidate)
                continue
            discovered.update(_extract_source_paths_from_text(text, source_roots, allow_directories=False))
    return discovered


def _collect_compile_command_paths(compile_commands_path: Path, source_roots: list[Path]) -> set[Path]:
    discovered: set[Path] = set()
    if not compile_commands_path.is_file():
        return discovered
    try:
        payload = load_json(compile_commands_path)
    except ValueError:
        raw = json.loads(compile_commands_path.read_text(encoding="utf-8"))
        if not isinstance(raw, list):
            return discovered
        payload_list = raw
    else:
        payload_list = payload if isinstance(payload, list) else []
    if not isinstance(payload_list, list):
        return discovered

    for entry in payload_list:
        if not isinstance(entry, dict):
            continue
        file_value = entry.get("file")
        if isinstance(file_value, str):
            candidate = _coerce_source_path(file_value, source_roots, allow_directories=False)
            if candidate is not None:
                discovered.add(candidate)
        tokens: list[str] = []
        if isinstance(entry.get("arguments"), list):
            tokens = [str(item) for item in entry["arguments"]]
        elif isinstance(entry.get("command"), str):
            try:
                tokens = shlex.split(str(entry["command"]))
            except ValueError:
                tokens = str(entry["command"]).split()
        take_next = False
        for token in tokens:
            if take_next:
                candidate = _coerce_source_path(token, source_roots, allow_directories=True)
                if candidate is not None:
                    discovered.add(candidate)
                take_next = False
                continue
            if token in {"-I", "-isystem", "-include", "-T"}:
                take_next = True
                continue
            candidate = _coerce_source_path(token, source_roots, allow_directories=True)
            if candidate is not None:
                discovered.add(candidate)
    return discovered


def _collect_generated_build_paths(build_dir: Path, source_roots: list[Path]) -> set[Path]:
    discovered: set[Path] = set()
    if not build_dir.is_dir():
        return discovered
    for path in build_dir.rglob("*"):
        if not path.is_file():
            continue
        if path.suffix.lower() not in {".cmake", ".json", ".make", ".ninja", ".txt"} and path.name not in {"link.txt", "flags.make"}:
            continue
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        discovered.update(_extract_source_paths_from_text(text, source_roots, allow_directories=False))
    return discovered


def _prefix_for_discovered_file(rel_path: str, is_dir: bool) -> str:
    normalized = _normalize_rel_path(rel_path)
    parts = normalized.split("/")
    if not parts:
        return normalized
    if normalized in {"CMakeLists.txt", "board.cmake"}:
        return normalized
    top = parts[0]
    if is_dir:
        return normalized
    if top == "src" and len(parts) > 1:
        return "/".join(parts[:-1])
    if top == "examples" and len(parts) > 1:
        return "/".join(parts[:-1])
    if top == "legacy" and len(parts) > 1:
        return "/".join(parts[:-1])
    if top == "boards":
        for marker in ("include", "linker", "startup"):
            if marker in parts:
                return "/".join(parts[: parts.index(marker) + 1])
        if len(parts) > 1:
            return "/".join(parts[:-1])
    return normalized


def _merge_copy_plans(*plans: SourceCopyPlan | None) -> SourceCopyPlan | None:
    prefixes: list[str] = []
    found = False
    for plan in plans:
        if plan is None:
            continue
        found = True
        prefixes.extend(plan.include_prefixes)
    if not found:
        return None
    return SourceCopyPlan(include_prefixes=_unique_prefixes(prefixes))


def _discovered_copy_plan(
    mount_as: str,
    source_root: Path,
    discovered_paths: set[Path],
) -> SourceCopyPlan | None:
    prefixes: list[str] = []
    for path in sorted(discovered_paths):
        try:
            rel_path = path.relative_to(source_root).as_posix()
        except ValueError:
            continue
        prefixes.append(_prefix_for_discovered_file(rel_path, path.is_dir()))
    if not prefixes:
        return None
    return SourceCopyPlan(include_prefixes=_unique_prefixes(prefixes))


def _run_cmake_probe(
    normalized_sources: list[dict[str, Any]],
    request: dict[str, Any],
    request_file: Path,
    cache_root: Path,
) -> dict[str, SourceCopyPlan] | None:
    if any(spec["type"] != "local" for spec in normalized_sources):
        _log_copy("cmake probe skipped: non-local sources present")
        return None
    if request.get("attachments") or request.get("generated_files"):
        _log_copy("cmake probe skipped: attachments/generated_files require overlay workspace")
        return None

    workspace_root = _common_local_workspace_root(normalized_sources)
    if workspace_root is None:
        return None
    primary_source_root = Path(str(normalized_sources[0]["path"])).expanduser().resolve()
    if not (primary_source_root / "CMakeLists.txt").is_file():
        _log_copy(f"cmake probe skipped: top-level CMakeLists.txt missing in {primary_source_root}")
        return None

    probe_id = _probe_signature(normalized_sources, request)
    probe_root = (cache_root / "_cmake_probe" / probe_id).resolve()
    manifest_path = probe_root / "copy_plan.json"
    if manifest_path.is_file():
        data = load_json(manifest_path)
        plans_raw = data.get("copy_plans", {})
        if isinstance(plans_raw, dict):
            return {
                str(mount_as): SourceCopyPlan(include_prefixes=tuple(str(item) for item in prefixes))
                for mount_as, prefixes in plans_raw.items()
                if isinstance(prefixes, list)
            }

    build_cfg = _expand_request_value(_request_build(request), _probe_placeholder_mapping(request_file, workspace_root, primary_source_root))
    probe_build_dir = probe_root / "build"
    trace_path = probe_root / "cmake_trace.jsonl"
    probe_log_path = probe_root / "cmake_probe.log"
    if probe_build_dir.exists():
        shutil.rmtree(probe_build_dir)
    probe_build_dir.mkdir(parents=True, exist_ok=True)
    probe_root.mkdir(parents=True, exist_ok=True)

    generator = str(build_cfg.get("generator", "Ninja"))
    build_type = str(build_cfg.get("type", "Release"))
    toolchain_file = str(build_cfg.get("toolchain_file", "")).strip()
    try_compile_target_type = str(build_cfg.get("cmake_try_compile_target_type", "STATIC_LIBRARY"))
    cmake_command = [
        "cmake",
        "-S",
        str(primary_source_root),
        "-B",
        str(probe_build_dir),
        "-G",
        generator,
        f"-DCMAKE_BUILD_TYPE={build_type}",
        f"-DCMAKE_TRY_COMPILE_TARGET_TYPE={try_compile_target_type}",
        "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
        f"--trace-redirect={trace_path}",
        "--trace-expand",
        "--trace-format=json-v1",
    ]
    if toolchain_file:
        cmake_command.append(f"-DCMAKE_TOOLCHAIN_FILE={toolchain_file}")
    for key, value in dict(build_cfg.get("cmake_cache", {})).items():
        cmake_command.append(f"-D{key}={_cmake_value(value)}")
    for item in list(build_cfg.get("cmake_args", [])):
        cmake_command.append(str(item))

    _log_copy(f"cmake probe configure {primary_source_root}")
    completed = subprocess.run(
        cmake_command,
        cwd=probe_root,
        check=False,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    probe_log_path.write_text(
        completed.stdout + ("\n" if completed.stdout and completed.stderr else "") + completed.stderr,
        encoding="utf-8",
        newline="\n",
    )
    if completed.returncode != 0:
        detail = completed.stderr.strip() or completed.stdout.strip() or "unknown cmake probe error"
        _log_copy(f"cmake probe failed; fallback to static plan: {detail.splitlines()[-1]}")
        return None

    source_roots = [Path(str(spec["path"])).expanduser().resolve() for spec in normalized_sources if spec["type"] == "local"]
    discovered_paths: set[Path] = set()
    discovered_paths.update(_collect_trace_paths(trace_path, source_roots))
    discovered_paths.update(_collect_compile_command_paths(probe_build_dir / "compile_commands.json", source_roots))
    discovered_paths.update(_collect_generated_build_paths(probe_build_dir, source_roots))

    plans: dict[str, SourceCopyPlan] = {}
    for spec in normalized_sources:
        if spec["type"] != "local":
            continue
        mount_as = str(spec["mount_as"])
        source_root = Path(str(spec["path"])).expanduser().resolve()
        local_paths = {
            path
            for path in discovered_paths
            if path == source_root or source_root in path.parents
        }
        plan = _discovered_copy_plan(mount_as, source_root, local_paths)
        if plan is not None:
            plans[mount_as] = plan

    with manifest_path.open("w", encoding="utf-8", newline="\n") as handle:
        json.dump(
            {
                "format": "request_sources_copy_plan_v1",
                "workspace_root": str(workspace_root),
                "source_root": str(primary_source_root),
                "copy_plans": {
                    mount_as: list(plan.include_prefixes)
                    for mount_as, plan in plans.items()
                },
            },
            handle,
            indent=2,
            sort_keys=False,
        )
        handle.write("\n")
    return plans


def _copy_plan_for_local_source(spec: dict[str, Any], request: dict[str, Any]) -> SourceCopyPlan | None:
    source_path = Path(str(spec["path"])).expanduser()
    source_name = source_path.name
    mount_as = str(spec["mount_as"])
    build = _request_build(request)
    board_repo_prefix = _selected_board_repo_prefix(request, "boards")

    if source_name == "infinity-esc-core":
        prefixes = [
            "CMakeLists.txt",
            "cmake",
            "include",
            "src",
            "toolchains",
            "tools/builder",
        ]
        if _request_bool(build.get("infinity_build_examples")):
            prefixes.append("examples")
        if _request_bool(build.get("infinity_enable_tests")):
            prefixes.append("tests")
        if board_repo_prefix == "private/infinity-esc-board-private-remora":
            prefixes.append("legacy/boards/mcu/at32f421/firmware/startup")
        return SourceCopyPlan(include_prefixes=_unique_prefixes(prefixes))

    if source_name == "infinity-esc-engine":
        prefixes = [
            "config",
            "include",
            "src",
        ]
        if _request_bool(build.get("infinity_enable_tests")):
            prefixes.append("tests")
        return SourceCopyPlan(include_prefixes=_unique_prefixes(prefixes))

    if mount_as == "boards" or source_name == "boards":
        if not board_repo_prefix:
            return SourceCopyPlan(include_prefixes=tuple())
        return SourceCopyPlan(include_prefixes=_board_repo_include_prefixes(board_repo_prefix))

    return None


def _path_is_requested(rel_path: str, include_prefixes: tuple[str, ...]) -> bool:
    if not include_prefixes:
        return False
    for prefix in include_prefixes:
        if rel_path == prefix:
            return True
        if rel_path.startswith(prefix + "/"):
            return True
        if prefix.startswith(rel_path + "/"):
            return True
    return False


def _should_ignore_local_name(name: str) -> bool:
    if name in {
        ".git",
        ".gitlab",
        ".idea",
        ".venv",
        ".vs",
        ".vscode",
        "__pycache__",
        "artifacts",
        "build",
    }:
        return True
    return (
        name.startswith("artifacts_")
        or name.startswith("audit-")
        or name.startswith("build-")
        or name.startswith("build_")
        or name.startswith("cmake-build-")
    )


def _copy_local_tree(source: Path, dest: Path, copy_plan: SourceCopyPlan | None) -> None:
    if not source.is_dir():
        raise FileNotFoundError(f"local source path not found or not a directory: {source}")
    if dest.exists():
        shutil.rmtree(dest)

    output_root_raw = os.environ.get("OUTPUT_DIR", "").strip()
    output_root = Path(output_root_raw).expanduser().resolve() if output_root_raw else None
    source_root = source.resolve()
    include_prefixes = copy_plan.include_prefixes if copy_plan is not None else tuple()

    def _ignore(current_dir: str, names: list[str]) -> set[str]:
        ignored: set[str] = set()
        current_path = Path(current_dir).resolve()
        try:
            current_rel = current_path.relative_to(source_root)
            current_rel_text = "" if str(current_rel) == "." else str(current_rel).replace("\\", "/")
        except ValueError:
            current_rel_text = ""
        for name in names:
            candidate = (current_path / name).resolve()
            rel_candidate = name if not current_rel_text else f"{current_rel_text}/{name}"
            rel_candidate = _normalize_rel_path(rel_candidate)
            if copy_plan is not None and not _path_is_requested(rel_candidate, include_prefixes):
                ignored.add(name)
                continue
            if output_root and (candidate == output_root or output_root in candidate.parents):
                ignored.add(name)
                continue
            if _should_ignore_local_name(name):
                ignored.add(name)
        return ignored

    def _copy_file(src: str, dst: str) -> str:
        src_path = Path(src)
        try:
            rel_path = src_path.resolve().relative_to(source.resolve())
        except ValueError:
            rel_path = src_path.name
        _log_copy(f"copy {source.name}/{str(rel_path).replace(chr(92), '/')}")
        return shutil.copy2(src, dst)

    _log_copy(f"materialize local tree {source} -> {dest}")
    shutil.copytree(source, dest, ignore=_ignore, copy_function=_copy_file)


def _run_git(command: list[str], cwd: Path | None = None) -> None:
    completed = subprocess.run(
        command,
        cwd=cwd,
        check=False,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if completed.returncode != 0:
        detail = completed.stderr.strip() or completed.stdout.strip() or "unknown git error"
        raise RuntimeError(f"git command failed ({' '.join(command)}): {detail}")


def _clone_git_source(spec: dict[str, Any], dest: Path) -> None:
    if dest.exists():
        shutil.rmtree(dest)

    url = str(spec["url"])
    branch = str(spec.get("branch", "") or "").strip()
    tag = str(spec.get("tag", "") or "").strip()
    commit = str(spec.get("commit", "") or "").strip()
    depth = int(spec.get("depth", 1) or 1)

    clone_cmd = ["git", "clone"]
    if commit:
        clone_cmd.extend([url, str(dest)])
        _run_git(clone_cmd)
        _run_git(["git", "-C", str(dest), "checkout", "-f", commit])
        return

    if tag:
        clone_cmd.extend(["--depth", str(max(1, depth)), "--branch", tag, url, str(dest)])
        _run_git(clone_cmd)
        return

    if branch:
        clone_cmd.extend(["--depth", str(max(1, depth)), "--branch", branch, url, str(dest)])
        _run_git(clone_cmd)
        return

    clone_cmd.extend(["--depth", str(max(1, depth)), url, str(dest)])
    _run_git(clone_cmd)


def _normalized_source_record(index: int, raw: dict[str, Any], request_file: Path) -> dict[str, Any]:
    if not isinstance(raw, dict):
        raise ValueError("sources[] entries must be objects")

    source_type = str(raw.get("type", raw.get("source_type", ""))).strip().lower()
    if source_type not in {"local", "git"}:
        raise ValueError("sources[] type must be local or git")

    mount_as = _normalize_mount_as(str(raw.get("mount_as", "")).strip())
    record: dict[str, Any] = {
        "id": str(raw.get("id") or f"source-{index + 1}"),
        "type": source_type,
        "mount_as": mount_as,
        "role": "primary" if index == 0 else str(raw.get("role", "dependency")).strip().lower() or "dependency",
    }

    if raw.get("primary") and index != 0:
        raise ValueError("sources[] primary source must be the first entry")

    if index == 0 and record["role"] not in {"", "primary"}:
        raise ValueError("sources[] first entry must be the primary source")
    if index > 0 and record["role"] == "primary":
        raise ValueError("sources[] primary source must be the first entry")

    if source_type == "local":
        path_value = expand_placeholders(str(raw.get("path", "")).strip(), request_file)
        if not path_value:
            raise ValueError("local sources require path")
        record["path"] = str(Path(path_value).expanduser())
    else:
        url_value = expand_placeholders(str(raw.get("url", "")).strip(), request_file)
        if not url_value:
            raise ValueError("git sources require url")
        record["url"] = url_value
        for key in ("branch", "tag", "commit"):
            value = expand_placeholders(str(raw.get(key, "")).strip(), request_file)
            if value:
                record[key] = value
        if "depth" in raw and str(raw["depth"]).strip():
            record["depth"] = int(raw["depth"])
    return record


def _source_signature(normalized_sources: list[dict[str, Any]], copy_plans: dict[str, SourceCopyPlan | None]) -> str:
    payload = json.dumps(
        {
            "sources": normalized_sources,
            "copy_plans": {
                mount_as: list(plan.include_prefixes) if plan is not None else None
                for mount_as, plan in copy_plans.items()
            },
        },
        indent=None,
        sort_keys=True,
    ).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()[:16]


def _materialize_sources(
    normalized_sources: list[dict[str, Any]],
    workspace_root: Path,
    copy_plans: dict[str, SourceCopyPlan | None],
) -> list[dict[str, Any]]:
    materialized: list[dict[str, Any]] = []
    workspace_root.mkdir(parents=True, exist_ok=True)
    for spec in normalized_sources:
        dest = _resolve_workspace_dest(workspace_root, str(spec["mount_as"]))
        dest.parent.mkdir(parents=True, exist_ok=True)
        if spec["type"] == "local":
            source_path = Path(str(spec["path"])).expanduser().resolve()
            copy_plan = copy_plans.get(str(spec["mount_as"]))
            _copy_local_tree(source_path, dest, copy_plan)
            materialized.append(
                {
                    "id": spec["id"],
                    "type": "local",
                    "mount_as": spec["mount_as"],
                    "path": str(source_path),
                    "role": spec["role"],
                }
            )
            continue

        _clone_git_source(spec, dest)
        item: dict[str, Any] = {
            "id": spec["id"],
            "type": "git",
            "mount_as": spec["mount_as"],
            "url": spec["url"],
            "role": spec["role"],
        }
        for key in ("branch", "tag", "commit", "depth"):
            if key in spec:
                item[key] = spec[key]
        materialized.append(item)
    return materialized


def _context_is_complete(context_root: Path, workspace_root: Path, normalized_sources: list[dict[str, Any]]) -> bool:
    manifest_path = context_root / "sources_manifest.json"
    if not manifest_path.is_file():
        return False
    for spec in normalized_sources:
        if not _resolve_workspace_dest(workspace_root, str(spec["mount_as"])).exists():
            return False
    return True


def resolve_source_context(
    request: dict[str, Any],
    request_file: Path,
    fallback_workspace_root: Path,
    fallback_source_root: Path,
    cache_root: Path,
) -> SourceContext:
    raw_sources = request.get("sources")
    if raw_sources is None:
        return SourceContext(
            context_id="env-source-root",
            mode="env",
            workspace_root=fallback_workspace_root.resolve(),
            source_root=fallback_source_root.resolve(),
            primary_mount_as=str(fallback_source_root.resolve().relative_to(fallback_workspace_root.resolve())).replace("\\", "/")
            if fallback_source_root.resolve() != fallback_workspace_root.resolve()
            and fallback_workspace_root.resolve() in fallback_source_root.resolve().parents
            else ".",
            request_has_sources=False,
            sources=[],
        )

    if not isinstance(raw_sources, list) or not raw_sources:
        raise ValueError("sources must be a non-empty list when present")

    normalized_sources = [
        _normalized_source_record(index=index, raw=item, request_file=request_file)
        for index, item in enumerate(raw_sources)
    ]

    fallback_copy_plans = {
        str(spec["mount_as"]): _copy_plan_for_local_source(spec, request) if spec["type"] == "local" else None
        for spec in normalized_sources
    }
    discovered_copy_plans = _run_cmake_probe(normalized_sources, request, request_file, cache_root) or {}
    copy_plans = {
        str(spec["mount_as"]): _merge_copy_plans(
            discovered_copy_plans.get(str(spec["mount_as"])),
            fallback_copy_plans.get(str(spec["mount_as"])),
        )
        if spec["type"] == "local"
        else None
        for spec in normalized_sources
    }

    context_id = _source_signature(normalized_sources, copy_plans)
    context_root = (cache_root / context_id).resolve()
    workspace_root = context_root / "workspace"
    primary_mount_as = str(normalized_sources[0]["mount_as"])
    source_root = _resolve_workspace_dest(workspace_root, primary_mount_as)

    if _force_context_refresh() and context_root.exists():
        _log_copy(f"refresh context {context_id}")
        shutil.rmtree(context_root)

    if not _context_is_complete(context_root, workspace_root, normalized_sources):
        if context_root.exists():
            shutil.rmtree(context_root)
        context_root.mkdir(parents=True, exist_ok=True)
        materialized_sources = _materialize_sources(normalized_sources, workspace_root, copy_plans)
        with (context_root / "sources_manifest.json").open("w", encoding="utf-8", newline="\n") as handle:
            json.dump(
                {
                    "format": "request_sources_manifest_v1",
                    "context_id": context_id,
                    "workspace_root": str(workspace_root),
                    "source_root": str(source_root),
                    "sources": materialized_sources,
                },
                handle,
                indent=2,
                sort_keys=False,
            )
            handle.write("\n")

    return SourceContext(
        context_id=context_id,
        mode="request_sources",
        workspace_root=workspace_root,
        source_root=source_root,
        primary_mount_as=primary_mount_as,
        request_has_sources=True,
        sources=normalized_sources,
    )

