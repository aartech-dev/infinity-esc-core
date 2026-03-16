#!/usr/bin/env python3
"""Validation adapter for the generic Docker validator."""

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
            if name == "build" or name.startswith("build-") or name.startswith("build_"):
                ignored.add(name)
        return ignored

    shutil.copytree(workspace_root, workspace_copy_root, ignore=_ignore)


def resolve_dest(base: Path, dest: str) -> Path:
    target = (base / dest).resolve()
    base_resolved = base.resolve()
    if target == base_resolved or base_resolved in target.parents:
        return target
    raise ValueError(f"Overlay destination escapes workspace root: {dest}")


def resolve_input_path(raw: str, request_file: Path, workspace_copy_root: Path) -> Path:
    path = Path(raw)
    if path.is_absolute():
        return path.resolve()
    candidate = (request_file.parent / path).resolve()
    if candidate.exists():
        return candidate
    return (workspace_copy_root / path).resolve()


def apply_attachments(request: dict[str, Any], request_file: Path, workspace_source: Path) -> list[dict[str, str]]:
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
        applied.append({"source": str(source_path), "dest": rel(dest_path, workspace_source)})
    return applied


def apply_generated_files(request: dict[str, Any], workspace_source: Path) -> list[dict[str, str]]:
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


def expand_placeholders(value: str, mapping: dict[str, str]) -> str:
    out = value
    for key, replacement in mapping.items():
        out = out.replace("${" + key + "}", replacement)
    return out


def expand_data(value: Any, mapping: dict[str, str]) -> Any:
    if isinstance(value, str):
        return expand_placeholders(value, mapping)
    if isinstance(value, list):
        return [expand_data(item, mapping) for item in value]
    if isinstance(value, dict):
        return {str(key): expand_data(item, mapping) for key, item in value.items()}
    return value


def split_tokens(value: Any) -> list[str]:
    if isinstance(value, list):
        return [str(item).strip() for item in value if str(item).strip()]
    if isinstance(value, str):
        return [token.strip() for token in value.replace(",", " ").split() if token.strip()]
    return []


def _iter_audit_files(path: Path) -> list[Path]:
    if path.is_file():
        return [path]
    if path.is_dir():
        return sorted(item for item in path.rglob("*") if item.is_file())
    raise FileNotFoundError(f"workspace_audit root not found: {path}")


def run_workspace_audit(
    audit_cfg: dict[str, Any],
    request_file: Path,
    workspace_copy_root: Path,
    placeholder_map: dict[str, str],
) -> dict[str, Any]:
    raw_roots = audit_cfg.get("roots", [])
    if not isinstance(raw_roots, list) or not raw_roots:
        raise ValueError("workspace_audit.roots must be a non-empty list")

    forbidden_tokens = split_tokens(audit_cfg.get("forbidden_tokens", []))
    if not forbidden_tokens:
        raise ValueError("workspace_audit.forbidden_tokens must be a non-empty list")

    ignore_case = bool(audit_cfg.get("ignore_case", True))
    max_hits = int(audit_cfg.get("max_hits", 50) or 50)
    resolved_roots: list[Path] = []
    hits: list[dict[str, Any]] = []

    for item in raw_roots:
        expanded = expand_placeholders(str(item), placeholder_map)
        resolved_roots.append(resolve_input_path(expanded, request_file, workspace_copy_root))

    token_pairs = [
        (token, token.lower() if ignore_case else token)
        for token in forbidden_tokens
    ]

    for root in resolved_roots:
        for path in _iter_audit_files(root):
            lines = path.read_text(encoding="utf-8", errors="ignore").splitlines()
            for line_number, line in enumerate(lines, start=1):
                haystack = line.lower() if ignore_case else line
                for raw_token, token in token_pairs:
                    if token in haystack:
                        hits.append(
                            {
                                "file": rel(path, workspace_copy_root),
                                "line": line_number,
                                "token": raw_token,
                                "text": line.strip(),
                            }
                        )
                        break
                if len(hits) >= max_hits:
                    break
            if len(hits) >= max_hits:
                break
        if len(hits) >= max_hits:
            break

    return {
        "enabled": True,
        "ignore_case": ignore_case,
        "roots": [rel(path, workspace_copy_root) for path in resolved_roots],
        "forbidden_tokens": forbidden_tokens,
        "hit_count": len(hits),
        "hits": hits,
    }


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
            try:
                sys.stdout.write(line)
            except UnicodeEncodeError:
                encoding = getattr(sys.stdout, "encoding", None) or "utf-8"
                sys.stdout.buffer.write(line.encode(encoding, errors="replace"))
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


def command_output(command: list[str], cwd: Path) -> dict[str, Any]:
    completed = subprocess.run(command, cwd=cwd, check=False, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return {
        "command": command,
        "exit_code": completed.returncode,
        "stdout": completed.stdout.strip(),
        "stderr": completed.stderr.strip(),
    }


def parse_cmake_cache(path: Path, route_policy_keys: set[str]) -> dict[str, Any]:
    entries: dict[str, str] = {}
    for raw_line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#") or line.startswith("//"):
            continue
        if ":" not in line or "=" not in line:
            continue
        key_type, value = line.split("=", 1)
        key, _type = key_type.split(":", 1)
        entries[key] = value
    interesting = {
        key: value
        for key, value in entries.items()
        if key.startswith("INF_ESC_")
        or key.startswith("BOARD_")
        or key in {"CMAKE_BUILD_TYPE", "CMAKE_TOOLCHAIN_FILE"}
        or key in route_policy_keys
    }
    return {"entry_count": len(entries), "interesting": interesting}


def should_skip_path(path: Path) -> bool:
    for part in path.parts:
        if part in {".git", ".venv", "__pycache__"}:
            return True
        if part.startswith("build"):
            return True
    return False


def normalize_text(value: str) -> str:
    return value.replace("\\", "/").strip().lower()


def to_string_list(value: Any) -> list[str]:
    if isinstance(value, list):
        return [str(item) for item in value]
    if value is None:
        return []
    return [str(value)]


def load_route_policy_sources(workspace_root: Path) -> list[dict[str, Any]]:
    sources: list[dict[str, Any]] = []
    for path in sorted(workspace_root.rglob("route_policy.json")):
        if should_skip_path(path):
            continue
        if path.parent.name != "validator" or path.parent.parent.name != "tests":
            continue
        payload = load_json(path)
        if payload.get("format") != "validator_route_policy_v1":
            raise ValueError(f"Unsupported validator route policy format in {path}")
        policies = payload.get("policies", [])
        if not isinstance(policies, list):
            raise ValueError(f"validator route policy file must contain a policies array: {path}")
        owner = str(payload.get("owner", rel(path.parent.parent.parent, workspace_root)))
        for index, raw_policy in enumerate(policies):
            if not isinstance(raw_policy, dict):
                raise ValueError(f"validator route policy entry must be an object: {path}")
            policy = dict(raw_policy)
            policy.setdefault("policy_id", policy.get("id") or f"{owner}:{index + 1}")
            policy["owner"] = owner
            policy["policy_file"] = rel(path, workspace_root)
            sources.append(policy)
    return sources


def collect_route_policy_keys(route_policy_sources: list[dict[str, Any]]) -> set[str]:
    keys: set[str] = set()
    for policy in route_policy_sources:
        route_key = str(policy.get("route_key", "")).strip()
        if route_key:
            keys.add(route_key)
        match = policy.get("match", {})
        if isinstance(match, dict):
            keys.update(str(key) for key in match.keys())
        route_constraints = policy.get("route_constraints", {})
        if isinstance(route_constraints, dict):
            for item in route_constraints.values():
                if not isinstance(item, dict):
                    continue
                for key in dict(item.get("equals", {})).keys():
                    keys.add(str(key))
                for key, other_key in dict(item.get("field_equals", {})).items():
                    keys.add(str(key))
                    keys.add(str(other_key))
    return keys


def match_field_value(actual: str, rule: Any) -> bool:
    actual_norm = normalize_text(actual)
    if isinstance(rule, str):
        return actual_norm == normalize_text(rule)
    if not isinstance(rule, dict):
        return False
    equals = to_string_list(rule.get("equals"))
    contains = to_string_list(rule.get("contains"))
    present = rule.get("present")
    if present is True and not actual.strip():
        return False
    if present is False and actual.strip():
        return False
    if equals and actual_norm not in {normalize_text(item) for item in equals}:
        return False
    if contains and not any(normalize_text(item) in actual_norm for item in contains):
        return False
    return True


def policy_matches(interesting: dict[str, str], policy: dict[str, Any]) -> bool:
    match = policy.get("match", {})
    if not isinstance(match, dict) or not match:
        return False
    for key, rule in match.items():
        if not match_field_value(str(interesting.get(str(key), "")), rule):
            return False
    return True


def apply_route_constraints(
    interesting: dict[str, str],
    route_value: str,
    policy: dict[str, Any],
    errors: list[str],
) -> None:
    route_constraints = policy.get("route_constraints", {})
    if not isinstance(route_constraints, dict):
        return
    constraint = route_constraints.get(route_value)
    if not isinstance(constraint, dict):
        return
    for field, expected in dict(constraint.get("equals", {})).items():
        actual = str(interesting.get(str(field), ""))
        if actual != str(expected):
            errors.append(
                f"policy {policy.get('policy_id', 'unknown')} requires {field}={expected} for route {route_value} (got {actual or '<missing>'})"
            )
    for field, other_field in dict(constraint.get("field_equals", {})).items():
        actual = str(interesting.get(str(field), ""))
        other_value = str(interesting.get(str(other_field), ""))
        if actual != other_value:
            errors.append(
                f"policy {policy.get('policy_id', 'unknown')} requires {field} to match {other_field} for route {route_value} "
                f"(got {actual or '<missing>'} vs {other_value or '<missing>'})"
            )


def derive_route_policy(interesting: dict[str, str], route_policy_sources: list[dict[str, Any]]) -> dict[str, Any]:
    matches = [policy for policy in route_policy_sources if policy_matches(interesting, policy)]
    if not matches:
        return {}
    if len(matches) > 1:
        return {
            "policy_id": "ambiguous",
            "policy_file": "",
            "owner": "",
            "board_lane": "unknown",
            "route_key": "",
            "update_route": "",
            "route_class": "unknown",
            "status": "error",
            "allowed_routes": [],
            "errors": [
                "multiple validator route policies matched the same artifact: "
                + ", ".join(str(item.get("policy_id", "unknown")) for item in matches)
            ],
        }

    policy = matches[0]
    route_key = str(policy.get("route_key", "")).strip()
    route_value = str(interesting.get(route_key, "")) if route_key else ""
    route_classes_raw = policy.get("route_classes", {})
    route_classes = dict(route_classes_raw) if isinstance(route_classes_raw, dict) else {}
    allowed_routes = to_string_list(policy.get("allowed_routes"))
    if not allowed_routes:
        allowed_routes = [str(key) for key in route_classes.keys()]
    board_lane = str(policy.get("board_lane", policy.get("policy_id", "unknown")))

    result: dict[str, Any] = {
        "policy_id": str(policy.get("policy_id", "unknown")),
        "policy_file": str(policy.get("policy_file", "")),
        "owner": str(policy.get("owner", "")),
        "board_lane": board_lane,
        "board_entry": str(interesting.get("INF_ESC_CORE_BOARD_ENTRY", "")),
        "route_key": route_key,
        "update_route": route_value,
        "route_class": str(route_classes.get(route_value, "unknown")),
        "status": "unknown",
        "allowed_routes": allowed_routes,
        "errors": [],
    }
    errors: list[str] = result["errors"]

    if not route_key:
        errors.append(f"policy {result['policy_id']} is missing route_key")
    elif not route_value:
        errors.append(f"policy {result['policy_id']} matched but route key {route_key} is missing from build metadata")
    elif allowed_routes and route_value not in allowed_routes:
        errors.append(
            f"policy {result['policy_id']} allows only {', '.join(allowed_routes)} for {route_key} (got {route_value})"
        )

    if not errors and route_classes and result["route_class"] == "unknown":
        errors.append(f"policy {result['policy_id']} matched route {route_value} but route_class mapping is missing")
    if not errors:
        apply_route_constraints(interesting, route_value, policy, errors)

    result["status"] = "error" if errors else "ok"
    return result


def collect_route_policies(inspected_reports: list[dict[str, Any]]) -> list[dict[str, Any]]:
    out: list[dict[str, Any]] = []
    for item in inspected_reports:
        cmake_cache = item.get("cmake_cache")
        if isinstance(cmake_cache, dict):
            route_policy = cmake_cache.get("route_policy")
            if isinstance(route_policy, dict) and route_policy:
                out.append(route_policy)
    return out


def route_policy_errors(route_policies: list[dict[str, Any]]) -> list[str]:
    errors: list[str] = []
    signatures: set[tuple[str, str, str, str]] = set()
    for policy in route_policies:
        for item in list(policy.get("errors", [])):
            errors.append(str(item))
        status = str(policy.get("status", "unknown"))
        policy_id = str(policy.get("policy_id", "unknown"))
        route_class = str(policy.get("route_class", "unknown"))
        board_lane = str(policy.get("board_lane", "unknown"))
        update_route = str(policy.get("update_route", ""))
        if status == "ok" and route_class != "unknown":
            signatures.add((policy_id, board_lane, route_class, update_route))
    if len(signatures) > 1:
        errors.append("validation request mixes multiple update-route policies; route classes from different board-owned validator policies must stay separate")
    return errors


def inspect_file(path: Path, cwd: Path, route_policy_sources: list[dict[str, Any]], route_policy_keys: set[str]) -> dict[str, Any]:
    report: dict[str, Any] = {
        "name": path.name,
        "path": str(path),
        "suffix": path.suffix,
        "size_bytes": path.stat().st_size,
        "sha256": sha256_file(path),
    }
    if shutil.which("file"):
        report["file_tool"] = command_output(["file", "-b", str(path)], cwd=cwd)
    if path.name == "CMakeCache.txt":
        cmake_cache = parse_cmake_cache(path, route_policy_keys)
        route_policy = derive_route_policy(dict(cmake_cache.get("interesting", {})), route_policy_sources)
        if route_policy:
            cmake_cache["route_policy"] = route_policy
        report["cmake_cache"] = cmake_cache
    if path.suffix.lower() == ".json":
        try:
            payload = load_json(path)
            report["json"] = {"format": payload.get("format", ""), "keys": sorted(payload.keys())}
        except Exception:
            report["json"] = {"format": "invalid"}
    if path.suffix.lower() in {".elf", ".exe"}:
        if shutil.which("readelf") and path.suffix.lower() == ".elf":
            report["readelf"] = command_output(["readelf", "-h", str(path)], cwd=cwd)
        if shutil.which("objdump"):
            report["objdump_sections"] = command_output(["objdump", "-h", str(path)], cwd=cwd)
    return report


def collect_manifest_artifacts(manifest_path: Path) -> list[Path]:
    payload = load_json(manifest_path)
    artifacts = payload.get("artifacts", [])
    if not isinstance(artifacts, list):
        return []
    out: list[Path] = []
    for item in artifacts:
        if not isinstance(item, dict):
            continue
        raw = str(item.get("path", "")).strip()
        if not raw:
            continue
        candidate = (manifest_path.parent / raw).resolve()
        if candidate.is_file():
            out.append(candidate)
    return out


def collect_directory_artifacts(directory: Path, expected: list[str]) -> tuple[list[Path], list[str]]:
    missing: list[str] = []
    if expected:
        found: list[Path] = []
        for item in expected:
            candidate = (directory / item).resolve()
            if candidate.is_file():
                found.append(candidate)
            else:
                missing.append(item)
        return found, missing
    return sorted(path for path in directory.iterdir() if path.is_file()), missing


def materialize_build_request(validation_cfg: dict[str, Any], request_work_root: Path, placeholder_map: dict[str, str], request_file: Path) -> Path:
    build_request_file_value = str(validation_cfg.get("build_request_file", "")).strip()
    if build_request_file_value:
        expanded = expand_placeholders(build_request_file_value, placeholder_map)
        path = resolve_input_path(expanded, request_file, request_work_root)
        if not path.is_file():
            raise FileNotFoundError(f"build_request_file not found: {path}")
        return path

    inline_build_request = validation_cfg.get("build_request")
    if isinstance(inline_build_request, dict) and inline_build_request:
        request_path = request_work_root / "build_request.json"
        expanded_request = expand_data(inline_build_request, placeholder_map)
        request_path.write_text(
            json.dumps(expanded_request, indent=2, sort_keys=False) + "\n",
            encoding="utf-8",
            newline="\n",
        )
        return request_path

    raise ValueError("build_inspect requires validation.build_request_file or validation.build_request")


def run_builder_stage(source_root: Path, workspace_root_input: Path, request_work_root: Path, validation_cfg: dict[str, Any], placeholder_map: dict[str, str], output_dir: Path, log_path: Path, request_file: Path) -> dict[str, Any]:
    build_request_path = materialize_build_request(validation_cfg, request_work_root, placeholder_map, request_file)
    build_output_dir = output_dir / "build_stage"
    build_output_dir.mkdir(parents=True, exist_ok=True)
    build_work_root = request_work_root / "builder_work"
    build_work_root.mkdir(parents=True, exist_ok=True)
    builder_script = source_root / "tools" / "builder" / "build.py"
    if not builder_script.is_file():
        raise FileNotFoundError(f"builder adapter not found: {builder_script}")
    env = os.environ.copy()
    env["BUILD_STATUS_FILE"] = "builder_status.json"
    command = [sys.executable, str(builder_script), "--workspace-root", str(workspace_root_input), "--source-root", str(source_root), "--request-file", str(build_request_path), "--output-dir", str(build_output_dir), "--work-root", str(build_work_root)]
    run_streaming(command, cwd=source_root, log_path=log_path, env=env)
    result_path = build_output_dir / "meta" / "build_result.json"
    if not result_path.is_file():
        legacy_result_path = build_output_dir / "build_result.json"
        if legacy_result_path.is_file():
            result_path = legacy_result_path
    if not result_path.is_file():
        raise FileNotFoundError(f"builder stage did not emit build_result.json: {result_path}")
    return {"request_file": str(build_request_path), "result_file": str(result_path), "result": load_json(result_path)}


def write_summary(
    output_dir: Path,
    request_id: str,
    mode: str,
    status: str,
    inspected: list[dict[str, Any]],
    missing_expected: list[str],
    build_stage: dict[str, Any] | None,
    workspace_audit: dict[str, Any] | None,
) -> None:
    lines = [f"# Validation Summary: {request_id}", "", f"- mode: `{mode}`", f"- status: `{status}`", f"- inspected artifacts: `{len(inspected)}`"]
    if missing_expected:
        lines.append(f"- missing expected artifacts: `{len(missing_expected)}`")
    if build_stage:
        lines.append(f"- builder stage: `{build_stage.get('status', 'unknown')}`")
    if workspace_audit:
        lines.append(f"- workspace audit hits: `{workspace_audit.get('hit_count', 0)}`")
    route_policies = collect_route_policies(inspected)
    if route_policies:
        lines.append(f"- route policies: `{len(route_policies)}`")
    lines.append("")
    if inspected:
        lines.append("## Artifacts")
        lines.append("")
        for item in inspected:
            lines.append(f"- `{item['name']}` size=`{item['size_bytes']}` sha256=`{item['sha256']}`")
    if route_policies:
        lines.append("")
        lines.append("## Route Policy")
        lines.append("")
        for item in route_policies:
            lines.append(
                f"- policy=`{item.get('policy_id', 'unknown')}` lane=`{item.get('board_lane', 'unknown')}` "
                f"class=`{item.get('route_class', 'unknown')}` route=`{item.get('update_route', '')}` "
                f"status=`{item.get('status', 'unknown')}`"
                )
    if workspace_audit:
        lines.append("")
        lines.append("## Workspace Audit")
        lines.append("")
        lines.append(f"- scanned roots: `{len(workspace_audit.get('roots', []))}`")
        for item in workspace_audit.get("roots", []):
            lines.append(f"- root: `{item}`")
        if workspace_audit.get("hits"):
            lines.append("")
            for item in workspace_audit["hits"]:
                lines.append(
                    f"- hit: token=`{item.get('token', '')}` file=`{item.get('file', '')}` line=`{item.get('line', 0)}`"
                )
    if missing_expected:
        lines.append("")
        lines.append("## Missing Expected Artifacts")
        lines.append("")
        for item in missing_expected:
            lines.append(f"- `{item}`")
    (output_dir / "summary.md").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


def write_status_file(output_dir: Path, request_id: str, status: str, exit_code: int) -> None:
    data = {
        "format": "validator_status_v1",
        "timestamp_utc": utc_now(),
        "request_id": request_id,
        "status": status,
        "exit_code": exit_code,
        "log_file": "validation.log",
        "result_file": "validation_result.json",
    }
    write_json(output_dir / "validation_status.json", data)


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
    if request.get("format") != "validator_request_v1":
        raise ValueError(f"Unsupported request format in {request_file}")

    request_id = safe_request_id(str(request.get("request_id") or os.environ.get("VALIDATOR_REQUEST_ID") or request_file.stem))
    validation_cfg = request.get("validation", {})
    if not isinstance(validation_cfg, dict):
        raise ValueError("validation must be an object")

    output_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(request_file, output_dir / "request.json")

    request_work_root = work_root / request_id
    workspace_copy_root = request_work_root / "workspace"
    try:
        source_subpath = source_root.relative_to(workspace_root_input)
    except ValueError:
        source_subpath = Path(".")
    workspace_source = workspace_copy_root / source_subpath
    log_path = output_dir / "validation.log"

    mode = str(validation_cfg.get("mode", "artifact_inspect")).strip() or "artifact_inspect"
    expected_artifacts = split_tokens(validation_cfg.get("expected_artifacts", []))
    execution_scope = "ci_safe" if mode in {"artifact_inspect", "build_inspect"} else "host_helper_required"
    command_env = os.environ.copy()
    for key, value in dict(validation_cfg.get("env", {})).items():
        command_env[str(key)] = str(value)

    exit_code = 0
    status = "ok"
    error_message = ""
    missing_expected: list[str] = []
    build_stage_info: dict[str, Any] | None = None
    overlays: dict[str, Any] = {"attachments": [], "generated_files": []}
    inspected_reports: list[dict[str, Any]] = []
    route_policy_sources: list[dict[str, Any]] = []
    route_policy_keys: set[str] = set()
    workspace_audit_report: dict[str, Any] | None = None

    try:
        if request_work_root.exists():
            shutil.rmtree(request_work_root)
        request_work_root.mkdir(parents=True, exist_ok=True)
        copy_source_tree(workspace_root_input, workspace_copy_root)
        overlays["attachments"] = apply_attachments(request, request_file, workspace_copy_root)
        overlays["generated_files"] = apply_generated_files(request, workspace_copy_root)
        route_policy_sources = load_route_policy_sources(workspace_copy_root)
        route_policy_keys = collect_route_policy_keys(route_policy_sources)
        placeholder_map = {"WORKSPACE_ROOT": str(workspace_copy_root), "SOURCE_ROOT": str(workspace_source)}
        for key, value in list(command_env.items()):
            command_env[key] = expand_placeholders(str(value), placeholder_map)

        artifacts_to_inspect: list[Path] = []
        manifest_path_value = str(validation_cfg.get("artifact_manifest", "")).strip()
        artifact_path_value = str(validation_cfg.get("artifact_path", "")).strip()
        workspace_audit_cfg = validation_cfg.get("workspace_audit")
        if workspace_audit_cfg is not None and not isinstance(workspace_audit_cfg, dict):
            raise ValueError("workspace_audit must be an object when provided")

        if mode == "artifact_inspect":
            if manifest_path_value:
                manifest_path = resolve_input_path(expand_placeholders(manifest_path_value, placeholder_map), request_file, workspace_copy_root)
                if not manifest_path.is_file():
                    raise FileNotFoundError(f"artifact_manifest not found: {manifest_path}")
                artifacts_to_inspect.extend(collect_manifest_artifacts(manifest_path))
                if not artifacts_to_inspect:
                    raise ValueError(f"artifact_manifest lists no inspectable artifacts: {manifest_path}")
            elif artifact_path_value:
                artifact_path = resolve_input_path(expand_placeholders(artifact_path_value, placeholder_map), request_file, workspace_copy_root)
                if artifact_path.is_file():
                    artifacts_to_inspect.append(artifact_path)
                    if expected_artifacts and artifact_path.name not in expected_artifacts:
                        missing_expected.extend(item for item in expected_artifacts if item != artifact_path.name)
                elif artifact_path.is_dir():
                    files, missing = collect_directory_artifacts(artifact_path, expected_artifacts)
                    artifacts_to_inspect.extend(files)
                    missing_expected.extend(missing)
                else:
                    raise FileNotFoundError(f"artifact_path not found: {artifact_path}")
            elif not workspace_audit_cfg:
                raise ValueError("artifact_inspect requires validation.artifact_path or validation.artifact_manifest")
        elif mode == "build_inspect":
            build_stage_info = run_builder_stage(source_root, workspace_root_input, request_work_root, validation_cfg, placeholder_map, output_dir, log_path, request_file)
            build_result = build_stage_info["result"]
            build_stage_info["status"] = str(build_result.get("status", "error"))
            build_stage_info["exit_code"] = int(build_result.get("exit_code", 1))
            if build_stage_info["status"] != "ok" or build_stage_info["exit_code"] != 0:
                raise RuntimeError("builder stage failed during build_inspect")
            artifacts_to_inspect.extend(collect_manifest_artifacts(Path(build_stage_info["result_file"])))
            if expected_artifacts:
                artifact_names = {path.name for path in artifacts_to_inspect}
                missing_expected.extend(item for item in expected_artifacts if item not in artifact_names)
            if not artifacts_to_inspect:
                raise ValueError("builder stage emitted no inspectable artifacts")
        elif mode in {"existing_artifact_flash", "build_flash_observe"}:
            raise ValueError(
                f"validation mode not implemented in first-phase validator: {mode}. "
                "Use artifact_inspect/build_inspect inside the container. "
                "Hardware-backed flash/observe needs a host-helper, USB/IP, or native Linux path."
            )
        else:
            raise ValueError(f"unsupported validation mode: {mode}")

        if workspace_audit_cfg:
            workspace_audit_report = run_workspace_audit(workspace_audit_cfg, request_file, workspace_copy_root, placeholder_map)
            if workspace_audit_report.get("hit_count", 0):
                preview = [
                    f"{item.get('token', '')}@{item.get('file', '')}:{item.get('line', 0)}"
                    for item in workspace_audit_report.get("hits", [])[:5]
                ]
                raise ValueError("workspace audit found forbidden tokens: " + ", ".join(preview))

        for artifact in artifacts_to_inspect:
            inspected_reports.append(
                inspect_file(
                    artifact,
                    cwd=source_root,
                    route_policy_sources=route_policy_sources,
                    route_policy_keys=route_policy_keys,
                )
            )

        policy_errors = route_policy_errors(collect_route_policies(inspected_reports))
        if policy_errors:
            raise ValueError("; ".join(policy_errors))
        if missing_expected:
            raise ValueError("missing expected artifacts: " + ", ".join(missing_expected))
    except Exception as exc:
        exit_code = getattr(exc, "returncode", 1) or 1
        error_message = str(exc)
        status = "error"

    artifact_report = {
        "format": "validator_artifact_report_v1",
        "timestamp_utc": utc_now(),
        "request_id": request_id,
        "mode": mode,
        "inspected_artifacts": inspected_reports,
        "route_policies": collect_route_policies(inspected_reports),
        "workspace_audit": workspace_audit_report,
        "missing_expected": missing_expected,
        "route_policy_sources": [
            {
                "policy_id": str(item.get("policy_id", "unknown")),
                "policy_file": str(item.get("policy_file", "")),
                "owner": str(item.get("owner", "")),
            }
            for item in route_policy_sources
        ],
    }
    write_json(output_dir / "artifact_report.json", artifact_report)
    write_summary(output_dir, request_id, mode, status, inspected_reports, missing_expected, build_stage_info, workspace_audit_report)

    result = {
        "format": "validator_validation_result_v1",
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
        },
        "validation": {
            "mode": mode,
            "execution_scope": execution_scope,
            "implemented_modes": ["artifact_inspect", "build_inspect"],
            "reserved_modes": ["existing_artifact_flash", "build_flash_observe"],
            "artifact_report": "artifact_report.json",
            "summary_file": "summary.md",
            "expected_artifacts": expected_artifacts,
            "inspected_count": len(inspected_reports),
            "workspace_audit": workspace_audit_report,
            "route_policies": collect_route_policies(inspected_reports),
            "route_policy_sources": [
                {
                    "policy_id": str(item.get("policy_id", "unknown")),
                    "policy_file": str(item.get("policy_file", "")),
                    "owner": str(item.get("owner", "")),
                }
                for item in route_policy_sources
            ],
        },
        "build_stage": build_stage_info,
        "overlays": overlays,
        "artifacts": [{"name": item["name"], "path": item["path"], "size_bytes": item["size_bytes"], "sha256": item["sha256"]} for item in inspected_reports],
        "metadata": request.get("metadata", {}),
    }
    if error_message:
        result["error"] = {"message": error_message}

    write_json(output_dir / "validation_result.json", result)
    write_status_file(output_dir, request_id, status, exit_code)
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
