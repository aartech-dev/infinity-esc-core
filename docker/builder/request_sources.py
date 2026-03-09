#!/usr/bin/env python3
"""Request-driven source materialization helpers for Docker runtimes."""

from __future__ import annotations

import hashlib
import json
import os
import shutil
import subprocess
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


def _copy_local_tree(source: Path, dest: Path) -> None:
    if not source.is_dir():
        raise FileNotFoundError(f"local source path not found or not a directory: {source}")
    if dest.exists():
        shutil.rmtree(dest)

    def _ignore(_: str, names: list[str]) -> set[str]:
        ignored: set[str] = set()
        for name in names:
            if (
                name in {".git", ".venv", "__pycache__", "build"}
                or name.startswith("build-")
                or name.startswith("build_")
            ):
                ignored.add(name)
        return ignored

    shutil.copytree(source, dest, ignore=_ignore)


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


def _source_signature(normalized_sources: list[dict[str, Any]]) -> str:
    payload = json.dumps(normalized_sources, indent=None, sort_keys=True).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()[:16]


def _materialize_sources(normalized_sources: list[dict[str, Any]], workspace_root: Path) -> list[dict[str, Any]]:
    materialized: list[dict[str, Any]] = []
    workspace_root.mkdir(parents=True, exist_ok=True)
    for spec in normalized_sources:
        dest = _resolve_workspace_dest(workspace_root, str(spec["mount_as"]))
        dest.parent.mkdir(parents=True, exist_ok=True)
        if spec["type"] == "local":
            source_path = Path(str(spec["path"])).expanduser().resolve()
            _copy_local_tree(source_path, dest)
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

    context_id = _source_signature(normalized_sources)
    context_root = (cache_root / context_id).resolve()
    workspace_root = context_root / "workspace"
    primary_mount_as = str(normalized_sources[0]["mount_as"])
    source_root = _resolve_workspace_dest(workspace_root, primary_mount_as)

    if not source_root.exists():
        if context_root.exists():
            shutil.rmtree(context_root)
        context_root.mkdir(parents=True, exist_ok=True)
        materialized_sources = _materialize_sources(normalized_sources, workspace_root)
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

