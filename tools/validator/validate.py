#!/usr/bin/env python3
"""Validation adapter for the generic Docker validator."""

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
        current = Path(path)
        for name in names:
            if name in {".git", ".venv", "__pycache__"}:
                ignored.add(name)
                continue
            candidate = current / name
            # Keep source-controlled config/build files, but skip generated build directories.
            if candidate.is_dir() and (name.startswith("cmake-build-") or name.startswith("build-") or name.startswith("build_")):
                ignored.add(name)
                continue
            if name in {"CMakeFiles", ".cmake"}:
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


def _schema_repo_root_from_id(repo_id: str, workspace_copy_root: Path) -> Path:
    normalized = repo_id.strip().lower()
    mapping = {
        "infinity-esc-core": workspace_copy_root / "core",
        "infinity-esc-engine": workspace_copy_root / "engine",
        "boards/common/remora": workspace_copy_root / "boards.common.remora",
        "boards/public/infinity-esc-board-public-remora": workspace_copy_root / "boards.public.remora",
        "boards/private/infinity-esc-board-private-remora": workspace_copy_root / "boards.private.remora",
        "infinity-esc-tools": workspace_copy_root / "tools",
    }
    return mapping.get(normalized, workspace_copy_root)


def _schema_validate_relative_paths(
    payload: dict[str, Any],
    workspace_copy_root: Path,
    errors: list[str],
) -> None:
    repo_root = _schema_repo_root_from_id(str(payload.get("repo", "")), workspace_copy_root)
    path_fields = ("cmake_entrypoints", "source_files")
    for field_name in path_fields:
        values = payload.get(field_name, [])
        if not isinstance(values, list):
            errors.append(f"{payload.get('schema_id', '<unknown>')} field {field_name} must be a list")
            continue
        for item in values:
            text = str(item).strip()
            if (
                not text
                or " " in text
                or text.startswith("artifact:")
                or text.startswith("file:")
                or ("/" not in text and "\\" not in text and "." not in Path(text).name)
            ):
                continue
            candidate = (repo_root / text).resolve()
            if not candidate.exists():
                errors.append(
                    f"{payload.get('schema_id', '<unknown>')} references missing {field_name} path "
                    f"{text} under {rel(repo_root, workspace_copy_root)}"
                )


def run_schema_governance_gate(
    gate_cfg: dict[str, Any],
    request_file: Path,
    workspace_copy_root: Path,
    placeholder_map: dict[str, str],
) -> dict[str, Any]:
    schema_roots_cfg = gate_cfg.get("schema_roots", [])
    minimum_fields = split_tokens(gate_cfg.get("minimum_fields", []))
    required_docs_cfg = gate_cfg.get("required_docs", [])
    required_schema_files_cfg = gate_cfg.get("required_schema_files", [])
    if not isinstance(schema_roots_cfg, list) or not schema_roots_cfg:
        raise ValueError("schema_governance_gate.schema_roots must be a non-empty list")
    if not minimum_fields:
        raise ValueError("schema_governance_gate.minimum_fields must be a non-empty list")
    if not isinstance(required_docs_cfg, list):
        raise ValueError("schema_governance_gate.required_docs must be a list")
    if not isinstance(required_schema_files_cfg, list):
        raise ValueError("schema_governance_gate.required_schema_files must be a list")

    schema_files: list[Path] = []
    schema_reports: list[dict[str, Any]] = []
    doc_reports: list[dict[str, Any]] = []
    required_schema_reports: list[dict[str, Any]] = []
    errors: list[str] = []
    for item in schema_roots_cfg:
        root = resolve_input_path(expand_placeholders(str(item), placeholder_map), request_file, workspace_copy_root)
        if not root.is_dir():
            errors.append(f"schema_governance root not found: {rel(root, workspace_copy_root)}")
            continue
        schema_files.extend(sorted(root.rglob("*.json")))

    for path in schema_files:
        payload = load_json(path)
        missing_fields = [field for field in minimum_fields if field not in payload]
        if missing_fields:
            errors.append(f"{rel(path, workspace_copy_root)} missing fields: {', '.join(missing_fields)}")
        _schema_validate_relative_paths(payload, workspace_copy_root, errors)
        schema_reports.append(
            {
                "path": rel(path, workspace_copy_root),
                "schema_id": str(payload.get("schema_id", "")),
                "missing_fields": missing_fields,
            }
        )

    for item in required_schema_files_cfg:
        path = resolve_input_path(expand_placeholders(str(item), placeholder_map), request_file, workspace_copy_root)
        exists = path.is_file()
        if not exists:
            errors.append(f"required schema file missing: {rel(path, workspace_copy_root)}")
        required_schema_reports.append({"path": rel(path, workspace_copy_root), "exists": exists})

    for item in required_docs_cfg:
        path_value = ""
        must_contain: list[str] = []
        if isinstance(item, dict):
            path_value = str(item.get("path", "")).strip()
            must_contain = split_tokens(item.get("must_contain", []))
        else:
            path_value = str(item).strip()
        path = resolve_input_path(expand_placeholders(path_value, placeholder_map), request_file, workspace_copy_root)
        exists = path.is_file()
        missing_terms: list[str] = []
        if exists and must_contain:
            text = path.read_text(encoding="utf-8", errors="ignore")
            missing_terms = [token for token in must_contain if token not in text]
            if missing_terms:
                errors.append(f"required doc {rel(path, workspace_copy_root)} missing terms: {', '.join(missing_terms)}")
        elif not exists:
            errors.append(f"required doc missing: {rel(path, workspace_copy_root)}")
        doc_reports.append(
            {
                "path": rel(path, workspace_copy_root),
                "exists": exists,
                "required_terms": must_contain,
                "missing_terms": missing_terms,
            }
        )

    return {
        "schema_files": schema_reports,
        "required_schema_files": required_schema_reports,
        "docs": doc_reports,
        "minimum_fields": minimum_fields,
        "error_count": len(errors),
        "errors": errors,
    }


def parse_int_value(value: Any) -> int:
    if isinstance(value, int):
        return value
    text = str(value).strip()
    if not text:
        raise ValueError("integer value expected")
    return int(text, 0)


def find_artifact(payload: dict[str, Any], artifact_id: str) -> dict[str, Any]:
    artifacts = payload.get("artifacts", [])
    if not isinstance(artifacts, list):
        return {}
    for item in artifacts:
        if isinstance(item, dict) and str(item.get("artifact_id", "")).strip() == artifact_id:
            return item
    return {}


def validate_flash_layout_family_artifact(artifact: dict[str, Any], errors: list[str]) -> None:
    family = str(artifact.get("family", "")).strip()
    example = artifact.get("example", {})
    if not isinstance(example, dict):
        errors.append(f"flash layout family {family or '<unknown>'} is missing an example object")
        return

    try:
        flash_base = parse_int_value(example.get("flash_base", 0))
        flash_bytes = parse_int_value(example.get("flash_bytes", 0))
        page_bytes = parse_int_value(example.get("page_bytes", 0))
        boot_base = parse_int_value(example.get("boot_base", 0))
        boot_bytes = parse_int_value(example.get("boot_bytes", 0))
        appa_base = parse_int_value(example.get("appa_base", 0))
        appa_bytes = parse_int_value(example.get("appa_bytes", 0))
        appb_base = parse_int_value(example.get("appb_base", 0))
        appb_bytes = parse_int_value(example.get("appb_bytes", 0))
        cfg_base = parse_int_value(example.get("cfg_base", 0))
        cfg_bytes = parse_int_value(example.get("cfg_bytes", 0))
        vtor_app_offset = parse_int_value(example.get("vtor_app_offset", 0))
    except ValueError as exc:
        errors.append(f"flash layout family {family or '<unknown>'} has unreadable numeric fields: {exc}")
        return

    flash_end = flash_base + flash_bytes
    if page_bytes < 1:
        errors.append(f"flash layout family {family or '<unknown>'} has invalid page_bytes={page_bytes}")
    if boot_base > appa_base:
        errors.append(f"flash layout family {family or '<unknown>'} has boot_base after appa_base")
    if cfg_bytes > 0 and (cfg_base + cfg_bytes) != flash_end:
        errors.append(f"flash layout family {family or '<unknown>'} must pin cfg at flash end")
    if (appa_base + appa_bytes + cfg_bytes) > flash_end:
        errors.append(f"flash layout family {family or '<unknown>'} overflows flash budget")
    if (vtor_app_offset % 4) != 0:
        errors.append(f"flash layout family {family or '<unknown>'} has non-word-aligned vtor_app_offset")
    if boot_bytes < 1 or appa_bytes < 1:
        errors.append(f"flash layout family {family or '<unknown>'} must keep boot/app spans positive")

    if family == "single_slot_latch":
        if appb_base != 0 or appb_bytes != 0:
            errors.append("single_slot_latch family must keep appb_base/appb_bytes at zero")
    elif family == "dual_ab":
        if appa_bytes != appb_bytes:
            errors.append("dual_ab family must keep appa_bytes and appb_bytes equal")
        if appb_base != (appa_base + appa_bytes):
            errors.append("dual_ab family must place appb_base immediately after appa_bytes")
        if (appb_base + appb_bytes + cfg_bytes) > flash_end:
            errors.append("dual_ab family overflows flash budget")


def load_json_or_kv(path: Path) -> dict[str, Any]:
    if path.suffix.lower() == ".json":
        return load_json(path)
    values: dict[str, Any] = {}
    for raw_line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        line = raw_line.strip()
        if not line or "=" not in line:
            continue
        key, value = line.split("=", 1)
        values[key.strip()] = value.strip()
    return values


def _parse_symbol_address(text: str, symbol: str) -> int | None:
    escaped = re.escape(symbol)
    patterns = [
        rf"(?im)^\s*(0x[0-9a-f]+)\s+{escaped}\b",
        rf"(?im)^\s*{escaped}\s+(0x[0-9a-f]+)\b",
        rf"(?im)\b(0x[0-9a-f]+)\b[^\n]*\b{escaped}\b",
    ]
    for pattern in patterns:
        match = re.search(pattern, text)
        if match:
            return int(match.group(1), 16)
    return None


def _parse_section_address(text: str, section_name: str) -> int | None:
    escaped = re.escape(section_name)
    patterns = [
        rf"(?im)^\s*{escaped}\s+(0x[0-9a-f]+)\b",
        rf"(?im)\b{escaped}\b[^\n]*\b(0x[0-9a-f]+)\b",
    ]
    for pattern in patterns:
        match = re.search(pattern, text)
        if match:
            return int(match.group(1), 16)
    return None


def _parse_flash_origin(text: str) -> int | None:
    patterns = [
        r"(?im)^\s*FLASH\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\b",
        r"(?im)\bFLASH\b[^\n]*\bORIGIN\s*=\s*(0x[0-9a-f]+)\b",
    ]
    for pattern in patterns:
        match = re.search(pattern, text)
        if match:
            return int(match.group(1), 16)
    return None


def run_bootloader_artifact_contract(
    artifact_cfg: dict[str, Any],
    request_file: Path,
    workspace_copy_root: Path,
    placeholder_map: dict[str, str],
    startup_artifact: dict[str, Any],
    board_vector_artifact: dict[str, Any],
) -> dict[str, Any]:
    files_cfg = artifact_cfg.get("files", {})
    if not isinstance(files_cfg, dict):
        raise ValueError("bootloader_contract_gate.artifact_contract.files must be an object")

    resolved_files: dict[str, Path] = {}
    for key in ("cmake_cache", "layout", "map"):
        raw_value = str(files_cfg.get(key, "")).strip()
        if not raw_value:
            raise ValueError(f"bootloader_contract_gate.artifact_contract.files.{key} is required")
        resolved_files[key] = resolve_input_path(expand_placeholders(raw_value, placeholder_map), request_file, workspace_copy_root)

    cache_report = parse_cmake_cache(resolved_files["cmake_cache"], set())
    interesting = cache_report.get("interesting", {})
    if not isinstance(interesting, dict):
        interesting = {}
    layout = load_json_or_kv(resolved_files["layout"])
    map_text = resolved_files["map"].read_text(encoding="utf-8", errors="ignore")
    errors: list[str] = []

    required_symbols = startup_artifact.get("required_symbols", [])
    if not isinstance(required_symbols, list):
        required_symbols = []

    image_layout = str(layout.get("image_layout", "")).strip()
    artifact_role = str(layout.get("artifact_role", "")).strip()
    flash_base_text = str(layout.get("flash_base", "")).strip()
    release_name = str(layout.get("official_release_filename", "")).strip()

    expected_image_layout = str(interesting.get("INF_ESC_FIRMWARE_IMAGE_LAYOUT", "")).strip()
    expected_artifact_role = str(interesting.get("INF_ESC_FIRMWARE_ARTIFACT_ROLE", "")).strip()
    expected_flash_base_text = str(interesting.get("INF_ESC_FIRMWARE_FLASH_BASE_ADDR", "")).strip()
    expected_release_name = str(interesting.get("INF_ESC_FIRMWARE_RELEASE_FILENAME", "")).strip()
    boot_base_text = str(interesting.get("INF_ESC_BOOT_BOOT_BASE", "")).strip()
    app_base_text = str(interesting.get("INF_ESC_BOOT_APP_BASE", "")).strip()
    vtor_offset_text = str(interesting.get("INF_ESC_BOOT_VTOR_APP_OFFSET", "")).strip()

    if expected_image_layout and image_layout != expected_image_layout:
        errors.append(f"artifact layout image_layout mismatch: expected {expected_image_layout}, got {image_layout or '<missing>'}")
    if expected_artifact_role and artifact_role != expected_artifact_role:
        errors.append(f"artifact layout artifact_role mismatch: expected {expected_artifact_role}, got {artifact_role or '<missing>'}")
    if expected_flash_base_text and flash_base_text != expected_flash_base_text:
        errors.append(f"artifact layout flash_base mismatch: expected {expected_flash_base_text}, got {flash_base_text or '<missing>'}")
    if expected_release_name and release_name != expected_release_name:
        errors.append(f"artifact layout official_release_filename mismatch: expected {expected_release_name}, got {release_name or '<missing>'}")

    expected_flash_origin = parse_int_value(expected_flash_base_text) if expected_flash_base_text else 0
    flash_origin = _parse_flash_origin(map_text)
    if flash_origin is None:
        errors.append("artifact map is missing FLASH origin")
    elif expected_flash_origin and flash_origin != expected_flash_origin:
        errors.append(
            f"artifact map FLASH origin mismatch: expected 0x{expected_flash_origin:08X}, got 0x{flash_origin:08X}"
        )

    isr_vector_address = _parse_section_address(map_text, ".isr_vector")
    if isr_vector_address is None:
        errors.append("artifact map is missing .isr_vector section address")
    elif expected_flash_origin and isr_vector_address != expected_flash_origin:
        errors.append(
            f"artifact map .isr_vector address mismatch: expected 0x{expected_flash_origin:08X}, got 0x{isr_vector_address:08X}"
        )

    symbol_addresses: dict[str, str] = {}
    for symbol in required_symbols:
        address = _parse_symbol_address(map_text, str(symbol))
        if address is None:
            errors.append(f"artifact map is missing required symbol {symbol}")
            continue
        symbol_addresses[str(symbol)] = f"0x{address:08X}"

    vector_symbol = str(board_vector_artifact.get("vector_symbol", "")).strip()
    vector_symbol_address = _parse_symbol_address(map_text, vector_symbol) if vector_symbol else None
    if vector_symbol and vector_symbol_address is None:
        errors.append(f"artifact map is missing vector symbol {vector_symbol}")

    try:
        vtor_offset = parse_int_value(vtor_offset_text) if vtor_offset_text else 0
        if isr_vector_address is not None and vector_symbol_address is not None and vector_symbol_address != isr_vector_address + vtor_offset:
            errors.append(
                f"artifact map vector symbol mismatch: expected {vector_symbol} at 0x{isr_vector_address + vtor_offset:08X}, "
                f"got 0x{vector_symbol_address:08X}"
            )
    except ValueError as exc:
        errors.append(f"artifact cache has unreadable VTOR offset: {exc}")

    map_text_upper = map_text.upper()
    expected_boot_base = parse_int_value(boot_base_text) if boot_base_text else 0
    expected_app_base = parse_int_value(app_base_text) if app_base_text else 0
    if expected_boot_base and f"0x{expected_boot_base:08X}".upper() not in map_text_upper:
        errors.append(f"artifact map does not mention boot base 0x{expected_boot_base:08X}")
    if expected_app_base and f"0x{expected_app_base:08X}".upper() not in map_text_upper:
        errors.append(f"artifact map does not mention app base 0x{expected_app_base:08X}")

    return {
        "enabled": True,
        "status": "error" if errors else "ok",
        "files": {key: rel(path, workspace_copy_root) for key, path in resolved_files.items()},
        "image_layout": image_layout,
        "artifact_role": artifact_role,
        "flash_base": flash_base_text,
        "flash_origin": f"0x{flash_origin:08X}" if flash_origin is not None else "",
        "isr_vector_address": f"0x{isr_vector_address:08X}" if isr_vector_address is not None else "",
        "symbol_addresses": symbol_addresses,
        "vector_symbol": vector_symbol,
        "vector_symbol_address": f"0x{vector_symbol_address:08X}" if vector_symbol_address is not None else "",
        "boot_base": boot_base_text,
        "app_base": app_base_text,
        "vtor_app_offset": vtor_offset_text,
        "error_count": len(errors),
        "errors": errors,
    }


def run_bootloader_contract_gate(
    gate_cfg: dict[str, Any],
    request_file: Path,
    workspace_copy_root: Path,
    placeholder_map: dict[str, str],
) -> dict[str, Any]:
    json_files = gate_cfg.get("json_files", [])
    if not isinstance(json_files, list) or not json_files:
        raise ValueError("bootloader_contract_gate.json_files must be a non-empty list")

    docs_cfg = gate_cfg.get("docs", [])
    if not isinstance(docs_cfg, list) or not docs_cfg:
        raise ValueError("bootloader_contract_gate.docs must be a non-empty list")

    schema_ids = gate_cfg.get("schema_ids", {})
    if not isinstance(schema_ids, dict) or not schema_ids:
        raise ValueError("bootloader_contract_gate.schema_ids must be an object")

    artifact_ids = gate_cfg.get("artifact_ids", {})
    if not isinstance(artifact_ids, dict) or not artifact_ids:
        raise ValueError("bootloader_contract_gate.artifact_ids must be an object")

    expectations = gate_cfg.get("expectations", {})
    if not isinstance(expectations, dict):
        raise ValueError("bootloader_contract_gate.expectations must be an object")

    policy_cfg = gate_cfg.get("policy", {})
    if policy_cfg is not None and not isinstance(policy_cfg, dict):
        raise ValueError("bootloader_contract_gate.policy must be an object when provided")
    board_label = str(policy_cfg.get("board_label", "board")).strip() if isinstance(policy_cfg, dict) else "board"
    required_relocation = bool(policy_cfg.get("relocation_required", True)) if isinstance(policy_cfg, dict) else True
    min_vector_alignment_bytes = int(policy_cfg.get("min_vector_alignment_bytes", 128) or 128) if isinstance(policy_cfg, dict) else 128
    required_record_bytes = int(policy_cfg.get("parameter_record_bytes", 32) or 32) if isinstance(policy_cfg, dict) else 32
    required_format_revision = int(policy_cfg.get("parameter_format_revision", 1) or 1) if isinstance(policy_cfg, dict) else 1
    required_bootloader_validator_token = str(policy_cfg.get("bootloader_validator_token", "B5.7")).strip() if isinstance(policy_cfg, dict) else "B5.7"

    loaded_json: list[dict[str, Any]] = []
    by_schema_id: dict[str, dict[str, Any]] = {}
    docs_report: list[dict[str, Any]] = []
    artifact_contract_report: dict[str, Any] | None = None
    errors: list[str] = []

    for item in json_files:
        expanded = expand_placeholders(str(item), placeholder_map)
        path = resolve_input_path(expanded, request_file, workspace_copy_root)
        payload = load_json(path)
        schema_id = str(payload.get("schema_id", "")).strip()
        if not schema_id:
            errors.append(f"bootloader gate JSON is missing schema_id: {rel(path, workspace_copy_root)}")
            continue
        by_schema_id[schema_id] = payload
        loaded_json.append({"path": rel(path, workspace_copy_root), "schema_id": schema_id})

    for raw_doc in docs_cfg:
        if not isinstance(raw_doc, dict):
            raise ValueError("bootloader_contract_gate.docs entries must be objects")
        path_value = str(raw_doc.get("path", "")).strip()
        if not path_value:
            raise ValueError("bootloader_contract_gate.docs entries require path")
        expanded = expand_placeholders(path_value, placeholder_map)
        path = resolve_input_path(expanded, request_file, workspace_copy_root)
        text = path.read_text(encoding="utf-8", errors="ignore")
        must_contain = split_tokens(raw_doc.get("must_contain", []))
        missing_terms = [token for token in must_contain if token not in text]
        if missing_terms:
            errors.append(
                f"bootloader gate doc {rel(path, workspace_copy_root)} is missing terms: {', '.join(missing_terms)}"
            )
        docs_report.append(
            {
                "path": rel(path, workspace_copy_root),
                "required_terms": must_contain,
                "missing_terms": missing_terms,
            }
        )

    required_schema_keys = [
        "core_header_family",
        "core_vector_relocation",
        "core_parameter_storage",
        "board_bootstrap",
        "board_startup_symbols",
        "board_bootloader_headers",
        "board_flash_layout_families",
        "board_vector_relocation",
        "board_parameter_storage",
    ]
    optional_schema_keys = [
        "core_identity_security",
        "board_identity_security",
        "board_programmer_contract",
        "board_connector_contract",
        "board_reference_boundary",
    ]
    resolved_schemas: dict[str, dict[str, Any]] = {}
    for key in required_schema_keys:
        schema_id = str(schema_ids.get(key, "")).strip()
        if not schema_id:
            errors.append(f"bootloader gate schema_ids.{key} is missing")
            continue
        payload = by_schema_id.get(schema_id)
        if not payload:
            errors.append(f"bootloader gate could not load required schema_id {schema_id}")
            continue
        resolved_schemas[key] = payload
    for key in optional_schema_keys:
        schema_id = str(schema_ids.get(key, "")).strip()
        if not schema_id:
            continue
        payload = by_schema_id.get(schema_id)
        if not payload:
            errors.append(f"bootloader gate could not load optional schema_id {schema_id}")
            continue
        resolved_schemas[key] = payload

    core_header_family = resolved_schemas.get("core_header_family", {})
    core_header_artifact = find_artifact(core_header_family, str(artifact_ids.get("core_header_family", "")).strip())
    supported_headers = core_header_artifact.get("supported_headers", [])
    if not isinstance(supported_headers, list):
        supported_headers = []
    for header_name in split_tokens(expectations.get("supported_headers", [])):
        if header_name not in supported_headers:
            errors.append(f"core header family is missing supported header {header_name}")

    core_vector = resolved_schemas.get("core_vector_relocation", {})
    core_vector_artifact = find_artifact(core_vector, str(artifact_ids.get("core_vector_relocation", "")).strip())
    expected_vector_policies = expectations.get("vector_policy_ids", {})
    if isinstance(expected_vector_policies, dict):
        actual_policies = core_vector_artifact.get("policy_ids", {})
        if not isinstance(actual_policies, dict):
            actual_policies = {}
        for name, expected_value in expected_vector_policies.items():
            if str(actual_policies.get(str(name), "")) != str(expected_value):
                errors.append(f"core vector relocation policy id mismatch for {name}")

    core_parameter = resolved_schemas.get("core_parameter_storage", {})
    core_parameter_artifact = find_artifact(core_parameter, str(artifact_ids.get("core_parameter_storage", "")).strip())
    actual_storage_kinds = core_parameter_artifact.get("storage_kinds", {})
    if not isinstance(actual_storage_kinds, dict):
        actual_storage_kinds = {}
    expected_storage_kinds = expectations.get("parameter_storage_kinds", {})
    if isinstance(expected_storage_kinds, dict):
        for name, expected_value in expected_storage_kinds.items():
            if str(actual_storage_kinds.get(str(name), "")) != str(expected_value):
                errors.append(f"core parameter storage kind mismatch for {name}")

    board_bootstrap = resolved_schemas.get("board_bootstrap", {})
    board_bootstrap_artifact = find_artifact(board_bootstrap, str(artifact_ids.get("board_bootstrap", "")).strip())
    expected_vector_policy = str(expectations.get("bootstrap_vector_policy", "")).strip()
    if expected_vector_policy and str(board_bootstrap_artifact.get("vector_policy", "")).strip() != expected_vector_policy:
        errors.append(
            f"board bootstrap vector_policy mismatch: expected {expected_vector_policy}, "
            f"got {board_bootstrap_artifact.get('vector_policy', '')}"
        )

    board_startup = resolved_schemas.get("board_startup_symbols", {})
    startup_artifact = find_artifact(board_startup, str(artifact_ids.get("board_startup_symbols", "")).strip())
    startup_symbols = startup_artifact.get("required_symbols", [])
    if not isinstance(startup_symbols, list):
        startup_symbols = []
    for symbol in split_tokens(expectations.get("startup_required_symbols", [])):
        if symbol not in startup_symbols:
            errors.append(f"startup symbol contract is missing required symbol {symbol}")

    board_vector = resolved_schemas.get("board_vector_relocation", {})
    board_vector_artifact = find_artifact(board_vector, str(artifact_ids.get("board_vector_relocation", "")).strip())
    if bool(board_vector_artifact.get("relocation_required", False)) != required_relocation:
        errors.append(f"{board_label} vector relocation contract relocation_required mismatch")
    try:
        vector_alignment_bytes = parse_int_value(board_vector_artifact.get("vector_alignment_bytes", 0))
        vtor_app_offset = parse_int_value(board_vector_artifact.get("vtor_app_offset", 0))
        if vector_alignment_bytes < min_vector_alignment_bytes:
            errors.append(f"{board_label} vector relocation contract must keep vector_alignment_bytes >= {min_vector_alignment_bytes}")
        if (vtor_app_offset % 4) != 0:
            errors.append(f"{board_label} vector relocation contract must keep vtor_app_offset word-aligned")
    except ValueError as exc:
        errors.append(f"{board_label} vector relocation contract has unreadable numeric fields: {exc}")

    board_flash_layout = resolved_schemas.get("board_flash_layout_families", {})
    flash_artifacts = board_flash_layout.get("artifacts", [])
    if not isinstance(flash_artifacts, list):
        flash_artifacts = []
    actual_families = {
        str(item.get("family", "")).strip(): item
        for item in flash_artifacts
        if isinstance(item, dict) and str(item.get("family", "")).strip()
    }
    for family_name in split_tokens(expectations.get("flash_layout_family_names", [])):
        if family_name not in actual_families:
            errors.append(f"flash layout family contract is missing family {family_name}")
    for artifact in actual_families.values():
        validate_flash_layout_family_artifact(artifact, errors)

    board_parameter = resolved_schemas.get("board_parameter_storage", {})
    board_parameter_artifact = find_artifact(board_parameter, str(artifact_ids.get("board_parameter_storage", "")).strip())
    storage_modes = board_parameter_artifact.get("storage_modes", [])
    if not isinstance(storage_modes, list):
        storage_modes = []
    for mode_name in split_tokens(expectations.get("parameter_storage_modes", [])):
        if mode_name not in storage_modes:
            errors.append(f"{board_label} parameter storage contract is missing mode {mode_name}")
    try:
        if parse_int_value(board_parameter_artifact.get("record_bytes", 0)) != required_record_bytes:
            errors.append(f"{board_label} parameter storage contract must keep record_bytes={required_record_bytes}")
        if parse_int_value(board_parameter_artifact.get("format_revision", 0)) != required_format_revision:
            errors.append(f"{board_label} parameter storage contract must keep format_revision={required_format_revision}")
    except ValueError as exc:
        errors.append(f"{board_label} parameter storage contract has unreadable numeric fields: {exc}")

    board_bootloader_headers = resolved_schemas.get("board_bootloader_headers", {})
    validators = board_bootloader_headers.get("validators", [])
    if not isinstance(validators, list) or not any(required_bootloader_validator_token in str(item) for item in validators):
        errors.append(f"{board_label} bootloader headers schema must declare the {required_bootloader_validator_token} readability gate")

    core_identity = resolved_schemas.get("core_identity_security", {})
    if core_identity:
        core_identity_artifact = find_artifact(core_identity, str(artifact_ids.get("core_identity_security", "")).strip())
        checksum_kinds = core_identity_artifact.get("checksum_kinds", [])
        if not isinstance(checksum_kinds, list):
            checksum_kinds = []
        for checksum_kind in split_tokens(expectations.get("identity_checksum_kinds", [])):
            if checksum_kind not in checksum_kinds:
                errors.append(f"core identity/security contract is missing checksum kind {checksum_kind}")
        hash_kinds = core_identity_artifact.get("hash_kinds", [])
        if not isinstance(hash_kinds, list):
            hash_kinds = []
        for hash_kind in split_tokens(expectations.get("identity_hash_kinds", [])):
            if hash_kind not in hash_kinds:
                errors.append(f"core identity/security contract is missing hash kind {hash_kind}")
        authority_kinds = core_identity_artifact.get("authority_kinds", [])
        if not isinstance(authority_kinds, list):
            authority_kinds = []
        for authority_kind in split_tokens(expectations.get("identity_authority_kinds", [])):
            if authority_kind not in authority_kinds:
                errors.append(f"core identity/security contract is missing authority kind {authority_kind}")
        binding_policies = core_identity_artifact.get("binding_policies", [])
        if not isinstance(binding_policies, list):
            binding_policies = []
        for binding_policy in split_tokens(expectations.get("identity_binding_policies", [])):
            if binding_policy not in binding_policies:
                errors.append(f"core identity/security contract is missing binding policy {binding_policy}")

    board_identity = resolved_schemas.get("board_identity_security", {})
    if board_identity:
        board_identity_artifact = find_artifact(board_identity, str(artifact_ids.get("board_identity_security", "")).strip())
        expected_binding_policy = str(expectations.get("board_binding_policy", "")).strip()
        if expected_binding_policy and str(board_identity_artifact.get("binding_policy", "")).strip() != expected_binding_policy:
            errors.append(
                f"{board_label} identity/security contract binding_policy mismatch: expected {expected_binding_policy}, "
                f"got {board_identity_artifact.get('binding_policy', '')}"
            )
        expected_signature_source = str(expectations.get("board_signature_source", "")).strip()
        if expected_signature_source and str(board_identity_artifact.get("signature_source", "")).strip() != expected_signature_source:
            errors.append(
                f"{board_label} identity/security contract signature_source mismatch: expected {expected_signature_source}, "
                f"got {board_identity_artifact.get('signature_source', '')}"
            )

    board_programmer = resolved_schemas.get("board_programmer_contract", {})
    if board_programmer:
        board_programmer_artifact = find_artifact(board_programmer, str(artifact_ids.get("board_programmer_contract", "")).strip())
        expected_official_route = str(expectations.get("programmer_official_route", "")).strip()
        if expected_official_route and str(board_programmer_artifact.get("official_route", "")).strip() != expected_official_route:
            errors.append(
                f"{board_label} programmer contract official_route mismatch: expected {expected_official_route}, "
                f"got {board_programmer_artifact.get('official_route', '')}"
            )
        expected_recovery_route = str(expectations.get("programmer_recovery_route", "")).strip()
        if expected_recovery_route and str(board_programmer_artifact.get("recovery_route", "")).strip() != expected_recovery_route:
            errors.append(
                f"{board_label} programmer contract recovery_route mismatch: expected {expected_recovery_route}, "
                f"got {board_programmer_artifact.get('recovery_route', '')}"
            )
        slot_layout_modes = board_programmer_artifact.get("slot_layout_modes", [])
        if not isinstance(slot_layout_modes, list):
            slot_layout_modes = []
        for slot_layout_mode in split_tokens(expectations.get("programmer_slot_layout_modes", [])):
            if slot_layout_mode not in slot_layout_modes:
                errors.append(f"{board_label} programmer contract is missing slot layout mode {slot_layout_mode}")

    board_connector = resolved_schemas.get("board_connector_contract", {})
    if board_connector:
        board_connector_artifact = find_artifact(board_connector, str(artifact_ids.get("board_connector_contract", "")).strip())
        expected_board_connector = str(expectations.get("board_connector_name", "")).strip()
        if expected_board_connector and str(board_connector_artifact.get("board_specific_connector", "")).strip() != expected_board_connector:
            errors.append(
                f"{board_label} connector contract board_specific_connector mismatch: expected {expected_board_connector}, "
                f"got {board_connector_artifact.get('board_specific_connector', '')}"
            )
        protocol_family = board_connector_artifact.get("protocol_family", [])
        if not isinstance(protocol_family, list):
            protocol_family = []
        for protocol_name in split_tokens(expectations.get("connector_protocol_family", [])):
            if protocol_name not in protocol_family:
                errors.append(f"{board_label} connector contract is missing protocol family {protocol_name}")

    board_reference_boundary = resolved_schemas.get("board_reference_boundary", {})
    if board_reference_boundary:
        board_reference_artifact = find_artifact(board_reference_boundary, str(artifact_ids.get("board_reference_boundary", "")).strip())
        reference_repo_ids = board_reference_artifact.get("reference_repo_ids", [])
        if not isinstance(reference_repo_ids, list):
            reference_repo_ids = []
        for repo_id in split_tokens(expectations.get("reference_repo_ids", [])):
            if repo_id not in reference_repo_ids:
                errors.append(f"{board_label} reference boundary contract is missing repo id {repo_id}")
        reference_topics = board_reference_artifact.get("reference_topics", [])
        if not isinstance(reference_topics, list):
            reference_topics = []
        for topic in split_tokens(expectations.get("reference_topics", [])):
            if topic not in reference_topics:
                errors.append(f"{board_label} reference boundary contract is missing topic {topic}")

    artifact_cfg = gate_cfg.get("artifact_contract")
    if artifact_cfg is not None:
        if not isinstance(artifact_cfg, dict):
            raise ValueError("bootloader_contract_gate.artifact_contract must be an object")
        artifact_contract_report = run_bootloader_artifact_contract(
            artifact_cfg,
            request_file,
            workspace_copy_root,
            placeholder_map,
            startup_artifact,
            board_vector_artifact,
        )
        errors.extend(str(item) for item in artifact_contract_report.get("errors", []))

    return {
        "enabled": True,
        "status": "error" if errors else "ok",
        "json_files": loaded_json,
        "docs": docs_report,
        "artifact_contract": artifact_contract_report,
        "error_count": len(errors),
        "errors": errors,
    }


def run_docs_parity_gate(
    gate_cfg: dict[str, Any],
    request_file: Path,
    workspace_copy_root: Path,
    placeholder_map: dict[str, str],
) -> dict[str, Any]:
    rules_value = str(gate_cfg.get("rules_file", "")).strip()
    if not rules_value:
        raise ValueError("docs_parity_gate.rules_file is required")
    rules_path = resolve_input_path(expand_placeholders(rules_value, placeholder_map), request_file, workspace_copy_root)
    rules_payload = load_json(rules_path)

    artifact_id = str(gate_cfg.get("artifact_id", "")).strip()
    if not artifact_id:
        raise ValueError("docs_parity_gate.artifact_id is required")
    artifact = find_artifact(rules_payload, artifact_id)
    if not artifact:
        raise ValueError(f"docs_parity_gate artifact_id not found: {artifact_id}")

    file_rules = artifact.get("files", [])
    if not isinstance(file_rules, list) or not file_rules:
        raise ValueError("docs parity artifact must contain a non-empty files list")

    reports: list[dict[str, Any]] = []
    errors: list[str] = []
    for raw_rule in file_rules:
        if not isinstance(raw_rule, dict):
            raise ValueError("docs parity file rules must be objects")
        path_value = str(raw_rule.get("path", "")).strip()
        if not path_value:
            raise ValueError("docs parity file rules require path")
        path = resolve_input_path(expand_placeholders(path_value, placeholder_map), request_file, workspace_copy_root)
        exists = path.is_file()
        must_contain = split_tokens(raw_rule.get("must_contain", []))
        text = path.read_text(encoding="utf-8", errors="ignore") if exists else ""
        missing_terms = [token for token in must_contain if token not in text]
        if not exists:
            errors.append(f"docs parity file missing: {rel(path, workspace_copy_root)}")
        elif missing_terms:
            errors.append(f"docs parity file {rel(path, workspace_copy_root)} is missing terms: {', '.join(missing_terms)}")
        reports.append(
            {
                "path": rel(path, workspace_copy_root),
                "exists": exists,
                "required_terms": must_contain,
                "missing_terms": missing_terms,
                "area": str(raw_rule.get("area", "")).strip(),
            }
        )

    required_ledgers = gate_cfg.get("required_ledgers", [])
    if not isinstance(required_ledgers, list):
        raise ValueError("docs_parity_gate.required_ledgers must be a list when provided")
    ledger_reports: list[dict[str, Any]] = []
    for raw_item in required_ledgers:
        path = resolve_input_path(expand_placeholders(str(raw_item), placeholder_map), request_file, workspace_copy_root)
        exists = path.is_file()
        if not exists:
            errors.append(f"docs parity ledger missing: {rel(path, workspace_copy_root)}")
        ledger_reports.append({"path": rel(path, workspace_copy_root), "exists": exists})

    return {
        "enabled": True,
        "status": "error" if errors else "ok",
        "rules_file": rel(rules_path, workspace_copy_root),
        "artifact_id": artifact_id,
        "files": reports,
        "required_ledgers": ledger_reports,
        "error_count": len(errors),
        "errors": errors,
    }


def run_release_checklist_gate(
    gate_cfg: dict[str, Any],
    request_file: Path,
    workspace_copy_root: Path,
    placeholder_map: dict[str, str],
) -> dict[str, Any]:
    checklist_value = str(gate_cfg.get("checklist_file", "")).strip()
    artifact_id = str(gate_cfg.get("artifact_id", "")).strip()
    todo_value = str(gate_cfg.get("todo_file", "")).strip()
    if not checklist_value or not artifact_id or not todo_value:
        raise ValueError("release_checklist_gate.checklist_file, artifact_id and todo_file are required")

    checklist_path = resolve_input_path(expand_placeholders(checklist_value, placeholder_map), request_file, workspace_copy_root)
    todo_path = resolve_input_path(expand_placeholders(todo_value, placeholder_map), request_file, workspace_copy_root)
    checklist_payload = load_json(checklist_path)
    artifact = find_artifact(checklist_payload, artifact_id)
    if not artifact:
        raise ValueError(f"release_checklist_gate artifact_id not found: {artifact_id}")

    items = artifact.get("checklist_items", [])
    if not isinstance(items, list) or not items:
        raise ValueError("release checklist artifact must contain a non-empty checklist_items list")

    todo_text = todo_path.read_text(encoding="utf-8", errors="ignore")
    required_codes = split_tokens(gate_cfg.get("required_todo_codes", []))
    errors: list[str] = []
    item_reports: list[dict[str, Any]] = []
    seen_codes: set[str] = set()
    for raw_item in items:
        if not isinstance(raw_item, dict):
            raise ValueError("release checklist items must be objects")
        todo_code = str(raw_item.get("todo_code", "")).strip()
        blocking = bool(raw_item.get("blocking", False))
        references = split_tokens(raw_item.get("references", []))
        if not todo_code:
            errors.append("release checklist item is missing todo_code")
            continue
        seen_codes.add(todo_code)
        todo_present = todo_code in todo_text
        if not todo_present:
            errors.append(f"release checklist todo_code missing from TODO doc: {todo_code}")
        if not blocking:
            errors.append(f"release checklist item must remain blocking=true: {todo_code}")
        item_reports.append(
            {
                "todo_code": todo_code,
                "blocking": blocking,
                "todo_present": todo_present,
                "references": references,
            }
        )
    for todo_code in required_codes:
        if todo_code not in seen_codes:
            errors.append(f"release checklist is missing required todo_code {todo_code}")

    required_files = gate_cfg.get("required_files", [])
    if not isinstance(required_files, list):
        raise ValueError("release_checklist_gate.required_files must be a list when provided")
    file_reports: list[dict[str, Any]] = []
    for raw_item in required_files:
        path = resolve_input_path(expand_placeholders(str(raw_item), placeholder_map), request_file, workspace_copy_root)
        exists = path.is_file()
        if not exists:
            errors.append(f"release checklist required file missing: {rel(path, workspace_copy_root)}")
        file_reports.append({"path": rel(path, workspace_copy_root), "exists": exists})

    return {
        "enabled": True,
        "status": "error" if errors else "ok",
        "checklist_file": rel(checklist_path, workspace_copy_root),
        "artifact_id": artifact_id,
        "todo_file": rel(todo_path, workspace_copy_root),
        "items": item_reports,
        "required_files": file_reports,
        "error_count": len(errors),
        "errors": errors,
    }


def extract_todo_statuses(todo_file: Path) -> dict[str, str]:
    statuses: dict[str, str] = {}
    pattern = re.compile(r"^- `(?P<status>todo|doing|done)` (?P<code>B\d+\.\d+):", re.IGNORECASE)
    for raw_line in todo_file.read_text(encoding="utf-8", errors="ignore").splitlines():
        match = pattern.match(raw_line.strip())
        if not match:
            continue
        statuses[match.group("code")] = match.group("status").lower()
    return statuses


def run_release_completion_gate(
    gate_cfg: dict[str, Any],
    request_file: Path,
    workspace_copy_root: Path,
    placeholder_map: dict[str, str],
) -> dict[str, Any]:
    readiness_value = str(gate_cfg.get("readiness_file", "")).strip()
    artifact_id = str(gate_cfg.get("artifact_id", "")).strip()
    todo_value = str(gate_cfg.get("todo_file", "")).strip()
    if not readiness_value or not artifact_id or not todo_value:
        raise ValueError("release_completion_gate.readiness_file, artifact_id and todo_file are required")

    readiness_path = resolve_input_path(expand_placeholders(readiness_value, placeholder_map), request_file, workspace_copy_root)
    todo_path = resolve_input_path(expand_placeholders(todo_value, placeholder_map), request_file, workspace_copy_root)
    readiness_payload = load_json(readiness_path)
    artifact = find_artifact(readiness_payload, artifact_id)
    if not artifact:
        raise ValueError(f"release_completion_gate artifact_id not found: {artifact_id}")

    claim_status = str(artifact.get("claim_status", "")).strip().lower()
    if claim_status not in {"blocked", "candidate", "ready"}:
        raise ValueError("release completion artifact claim_status must be blocked, candidate or ready")

    groups = artifact.get("blocking_groups", [])
    if not isinstance(groups, list) or not groups:
        raise ValueError("release completion artifact must contain a non-empty blocking_groups list")

    todo_statuses = extract_todo_statuses(todo_path)
    group_reports: list[dict[str, Any]] = []
    errors: list[str] = []
    for raw_group in groups:
        if not isinstance(raw_group, dict):
            raise ValueError("release completion groups must be objects")
        group_id = str(raw_group.get("group_id", "")).strip() or "group"
        members = split_tokens(raw_group.get("members", []))
        if not members:
            raise ValueError(f"release completion group {group_id} is missing members")
        member_reports = [{"todo_code": code, "status": todo_statuses.get(code, "missing")} for code in members]
        all_done = all(item["status"] == "done" for item in member_reports)
        if claim_status in {"candidate", "ready"} and not all_done:
            errors.append(
                f"release readiness claim {claim_status} is blocked by incomplete group {group_id}: "
                + ", ".join(f"{item['todo_code']}={item['status']}" for item in member_reports)
            )
        group_reports.append(
            {
                "group_id": group_id,
                "description": str(raw_group.get("description", "")).strip(),
                "shortcut_examples": to_string_list(raw_group.get("shortcut_examples", [])),
                "members": member_reports,
                "all_done": all_done,
            }
        )

    return {
        "enabled": True,
        "status": "error" if errors else "ok",
        "readiness_file": rel(readiness_path, workspace_copy_root),
        "artifact_id": artifact_id,
        "claim_status": claim_status,
        "todo_file": rel(todo_path, workspace_copy_root),
        "groups": group_reports,
        "error_count": len(errors),
        "errors": errors,
    }


def run_contract_bundle_gate(
    gate_cfg: dict[str, Any],
    request_file: Path,
    workspace_copy_root: Path,
    placeholder_map: dict[str, str],
) -> dict[str, Any]:
    rules_value = str(gate_cfg.get("rules_file", "")).strip()
    artifact_id = str(gate_cfg.get("artifact_id", "")).strip()
    if not rules_value or not artifact_id:
        raise ValueError("contract_bundle_gate.rules_file and artifact_id are required")

    rules_path = resolve_input_path(expand_placeholders(rules_value, placeholder_map), request_file, workspace_copy_root)
    rules_payload = load_json(rules_path)
    artifact = find_artifact(rules_payload, artifact_id)
    if not artifact:
        raise ValueError(f"contract_bundle_gate artifact_id not found: {artifact_id}")

    file_rules = artifact.get("files", [])
    if not isinstance(file_rules, list) or not file_rules:
        raise ValueError("contract bundle artifact must contain a non-empty files list")

    reports: list[dict[str, Any]] = []
    errors: list[str] = []
    for raw_rule in file_rules:
        if not isinstance(raw_rule, dict):
            raise ValueError("contract bundle file rules must be objects")
        path_value = str(raw_rule.get("path", "")).strip()
        if not path_value:
            raise ValueError("contract bundle file rules require path")
        path = resolve_input_path(expand_placeholders(path_value, placeholder_map), request_file, workspace_copy_root)
        exists = path.is_file()
        must_contain = split_tokens(raw_rule.get("must_contain", []))
        must_not_contain = split_tokens(raw_rule.get("must_not_contain", []))
        text = path.read_text(encoding="utf-8", errors="ignore") if exists else ""
        missing_terms = [token for token in must_contain if token not in text]
        present_forbidden_terms = [token for token in must_not_contain if token in text]
        if not exists:
            errors.append(f"contract bundle file missing: {rel(path, workspace_copy_root)}")
        elif missing_terms:
            errors.append(f"contract bundle file {rel(path, workspace_copy_root)} is missing terms: {', '.join(missing_terms)}")
        elif present_forbidden_terms:
            errors.append(
                f"contract bundle file {rel(path, workspace_copy_root)} contains forbidden terms: {', '.join(present_forbidden_terms)}"
            )
        reports.append(
            {
                "path": rel(path, workspace_copy_root),
                "exists": exists,
                "required_terms": must_contain,
                "missing_terms": missing_terms,
                "forbidden_terms": must_not_contain,
                "present_forbidden_terms": present_forbidden_terms,
                "area": str(raw_rule.get("area", "")).strip(),
            }
        )

    required_ledgers = gate_cfg.get("required_ledgers", [])
    if not isinstance(required_ledgers, list):
        raise ValueError("contract_bundle_gate.required_ledgers must be a list when provided")
    ledger_reports: list[dict[str, Any]] = []
    for raw_item in required_ledgers:
        path = resolve_input_path(expand_placeholders(str(raw_item), placeholder_map), request_file, workspace_copy_root)
        exists = path.is_file()
        if not exists:
            errors.append(f"contract bundle ledger missing: {rel(path, workspace_copy_root)}")
        ledger_reports.append({"path": rel(path, workspace_copy_root), "exists": exists})

    return {
        "enabled": True,
        "status": "error" if errors else "ok",
        "rules_file": rel(rules_path, workspace_copy_root),
        "artifact_id": artifact_id,
        "files": reports,
        "required_ledgers": ledger_reports,
        "error_count": len(errors),
        "errors": errors,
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
        if part in {".git", ".venv", "__pycache__", "_builder_work"}:
            return True
        if part.startswith("build") and part != "build-validator":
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
    builder_candidates = [
        source_root / "core" / "tools" / "builder" / "build.py",
        source_root / "tools" / "builder" / "build.py",
    ]
    builder_script = next((path for path in builder_candidates if path.is_file()), None)
    if builder_script is None:
        raise FileNotFoundError(f"builder adapter not found in expected paths: {builder_candidates}")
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
    bootloader_contract_gate: dict[str, Any] | None,
    schema_governance_gate: dict[str, Any] | None,
    docs_parity_gate: dict[str, Any] | None,
    release_checklist_gate: dict[str, Any] | None,
    release_completion_gate: dict[str, Any] | None,
    contract_bundle_gate: dict[str, Any] | None,
) -> None:
    lines = [f"# Validation Summary: {request_id}", "", f"- mode: `{mode}`", f"- status: `{status}`", f"- inspected artifacts: `{len(inspected)}`"]
    if missing_expected:
        lines.append(f"- missing expected artifacts: `{len(missing_expected)}`")
    if build_stage:
        lines.append(f"- builder stage: `{build_stage.get('status', 'unknown')}`")
    if workspace_audit:
        lines.append(f"- workspace audit hits: `{workspace_audit.get('hit_count', 0)}`")
    if bootloader_contract_gate:
        lines.append(f"- bootloader contract gate errors: `{bootloader_contract_gate.get('error_count', 0)}`")
        artifact_contract = bootloader_contract_gate.get("artifact_contract")
        if isinstance(artifact_contract, dict):
            lines.append(f"- bootloader artifact contract errors: `{artifact_contract.get('error_count', 0)}`")
    if schema_governance_gate:
        lines.append(f"- schema governance gate errors: `{schema_governance_gate.get('error_count', 0)}`")
    if docs_parity_gate:
        lines.append(f"- docs parity gate errors: `{docs_parity_gate.get('error_count', 0)}`")
    if release_checklist_gate:
        lines.append(f"- release checklist gate errors: `{release_checklist_gate.get('error_count', 0)}`")
    if release_completion_gate:
        lines.append(f"- release completion gate errors: `{release_completion_gate.get('error_count', 0)}`")
    if contract_bundle_gate:
        lines.append(f"- contract bundle gate errors: `{contract_bundle_gate.get('error_count', 0)}`")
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
    if bootloader_contract_gate:
        lines.append("")
        lines.append("## Bootloader Contract Gate")
        lines.append("")
        for item in bootloader_contract_gate.get("json_files", []):
            lines.append(f"- schema: `{item.get('schema_id', '')}` file=`{item.get('path', '')}`")
        for item in bootloader_contract_gate.get("docs", []):
            lines.append(f"- doc: `{item.get('path', '')}` missing=`{len(item.get('missing_terms', []))}`")
        artifact_contract = bootloader_contract_gate.get("artifact_contract")
        if isinstance(artifact_contract, dict):
            lines.append(f"- artifact contract status: `{artifact_contract.get('status', 'unknown')}`")
            for key, value in artifact_contract.get("files", {}).items():
                lines.append(f"- artifact file `{key}`: `{value}`")
        for item in bootloader_contract_gate.get("errors", []):
            lines.append(f"- error: {item}")
    if schema_governance_gate:
        lines.append("")
        lines.append("## Schema Governance Gate")
        lines.append("")
        lines.append(f"- schema files: `{len(schema_governance_gate.get('schema_files', []))}`")
        for item in schema_governance_gate.get("required_schema_files", []):
            lines.append(f"- required schema: `{item.get('path', '')}` exists=`{item.get('exists', False)}`")
        for item in schema_governance_gate.get("docs", []):
            lines.append(f"- doc: `{item.get('path', '')}` missing=`{len(item.get('missing_terms', []))}`")
        for item in schema_governance_gate.get("errors", []):
            lines.append(f"- error: {item}")
    if docs_parity_gate:
        lines.append("")
        lines.append("## Docs Parity Gate")
        lines.append("")
        lines.append(f"- rules file: `{docs_parity_gate.get('rules_file', '')}`")
        for item in docs_parity_gate.get("files", []):
            lines.append(f"- file: `{item.get('path', '')}` missing=`{len(item.get('missing_terms', []))}` exists=`{item.get('exists', False)}`")
        for item in docs_parity_gate.get("required_ledgers", []):
            lines.append(f"- ledger: `{item.get('path', '')}` exists=`{item.get('exists', False)}`")
        for item in docs_parity_gate.get("errors", []):
            lines.append(f"- error: {item}")
    if release_checklist_gate:
        lines.append("")
        lines.append("## Release Checklist Gate")
        lines.append("")
        lines.append(f"- checklist file: `{release_checklist_gate.get('checklist_file', '')}`")
        for item in release_checklist_gate.get("items", []):
            lines.append(f"- item: `{item.get('todo_code', '')}` blocking=`{item.get('blocking', False)}` present=`{item.get('todo_present', False)}`")
        for item in release_checklist_gate.get("required_files", []):
            lines.append(f"- required file: `{item.get('path', '')}` exists=`{item.get('exists', False)}`")
        for item in release_checklist_gate.get("errors", []):
            lines.append(f"- error: {item}")
    if release_completion_gate:
        lines.append("")
        lines.append("## Release Completion Gate")
        lines.append("")
        lines.append(f"- readiness file: `{release_completion_gate.get('readiness_file', '')}`")
        lines.append(f"- claim status: `{release_completion_gate.get('claim_status', '')}`")
        for item in release_completion_gate.get("groups", []):
            lines.append(f"- group: `{item.get('group_id', '')}` all_done=`{item.get('all_done', False)}`")
        for item in release_completion_gate.get("errors", []):
            lines.append(f"- error: {item}")
    if contract_bundle_gate:
        lines.append("")
        lines.append("## Contract Bundle Gate")
        lines.append("")
        lines.append(f"- rules file: `{contract_bundle_gate.get('rules_file', '')}`")
        for item in contract_bundle_gate.get("files", []):
            lines.append(
                f"- file: `{item.get('path', '')}` missing=`{len(item.get('missing_terms', []))}` forbidden=`{len(item.get('present_forbidden_terms', []))}` exists=`{item.get('exists', False)}`"
            )
        for item in contract_bundle_gate.get("required_ledgers", []):
            lines.append(f"- ledger: `{item.get('path', '')}` exists=`{item.get('exists', False)}`")
        for item in contract_bundle_gate.get("errors", []):
            lines.append(f"- error: {item}")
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
    bootloader_contract_gate_report: dict[str, Any] | None = None
    schema_governance_gate_report: dict[str, Any] | None = None
    docs_parity_gate_report: dict[str, Any] | None = None
    release_checklist_gate_report: dict[str, Any] | None = None
    release_completion_gate_report: dict[str, Any] | None = None
    contract_bundle_gate_report: dict[str, Any] | None = None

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
        bootloader_contract_gate_cfg = validation_cfg.get("bootloader_contract_gate")
        schema_governance_gate_cfg = validation_cfg.get("schema_governance_gate")
        docs_parity_gate_cfg = validation_cfg.get("docs_parity_gate")
        release_checklist_gate_cfg = validation_cfg.get("release_checklist_gate")
        release_completion_gate_cfg = validation_cfg.get("release_completion_gate")
        contract_bundle_gate_cfg = validation_cfg.get("contract_bundle_gate")
        if workspace_audit_cfg is not None and not isinstance(workspace_audit_cfg, dict):
            raise ValueError("workspace_audit must be an object when provided")
        if bootloader_contract_gate_cfg is not None and not isinstance(bootloader_contract_gate_cfg, dict):
            raise ValueError("bootloader_contract_gate must be an object when provided")
        if schema_governance_gate_cfg is not None and not isinstance(schema_governance_gate_cfg, dict):
            raise ValueError("schema_governance_gate must be an object when provided")
        if docs_parity_gate_cfg is not None and not isinstance(docs_parity_gate_cfg, dict):
            raise ValueError("docs_parity_gate must be an object when provided")
        if release_checklist_gate_cfg is not None and not isinstance(release_checklist_gate_cfg, dict):
            raise ValueError("release_checklist_gate must be an object when provided")
        if release_completion_gate_cfg is not None and not isinstance(release_completion_gate_cfg, dict):
            raise ValueError("release_completion_gate must be an object when provided")
        if contract_bundle_gate_cfg is not None and not isinstance(contract_bundle_gate_cfg, dict):
            raise ValueError("contract_bundle_gate must be an object when provided")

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
            elif not workspace_audit_cfg and not bootloader_contract_gate_cfg and not schema_governance_gate_cfg and not docs_parity_gate_cfg and not release_checklist_gate_cfg and not release_completion_gate_cfg and not contract_bundle_gate_cfg:
                raise ValueError(
                    "artifact_inspect requires validation.artifact_path, validation.artifact_manifest, "
                    "workspace_audit, bootloader_contract_gate, schema_governance_gate, docs_parity_gate, "
                    "release_checklist_gate, release_completion_gate or contract_bundle_gate"
                )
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
        if bootloader_contract_gate_cfg:
            bootloader_contract_gate_report = run_bootloader_contract_gate(
                bootloader_contract_gate_cfg,
                request_file,
                workspace_copy_root,
                placeholder_map,
            )
            if bootloader_contract_gate_report.get("error_count", 0):
                preview = [str(item) for item in bootloader_contract_gate_report.get("errors", [])[:5]]
                raise ValueError("bootloader contract gate failed: " + "; ".join(preview))
        if schema_governance_gate_cfg:
            schema_governance_gate_report = run_schema_governance_gate(
                schema_governance_gate_cfg,
                request_file,
                workspace_copy_root,
                placeholder_map,
            )
            if schema_governance_gate_report.get("error_count", 0):
                preview = [str(item) for item in schema_governance_gate_report.get("errors", [])[:5]]
                raise ValueError("schema governance gate failed: " + "; ".join(preview))
        if docs_parity_gate_cfg:
            docs_parity_gate_report = run_docs_parity_gate(
                docs_parity_gate_cfg,
                request_file,
                workspace_copy_root,
                placeholder_map,
            )
            if docs_parity_gate_report.get("error_count", 0):
                preview = [str(item) for item in docs_parity_gate_report.get("errors", [])[:5]]
                raise ValueError("docs parity gate failed: " + "; ".join(preview))
        if release_checklist_gate_cfg:
            release_checklist_gate_report = run_release_checklist_gate(
                release_checklist_gate_cfg,
                request_file,
                workspace_copy_root,
                placeholder_map,
            )
            if release_checklist_gate_report.get("error_count", 0):
                preview = [str(item) for item in release_checklist_gate_report.get("errors", [])[:5]]
                raise ValueError("release checklist gate failed: " + "; ".join(preview))
        if release_completion_gate_cfg:
            release_completion_gate_report = run_release_completion_gate(
                release_completion_gate_cfg,
                request_file,
                workspace_copy_root,
                placeholder_map,
            )
            if release_completion_gate_report.get("error_count", 0):
                preview = [str(item) for item in release_completion_gate_report.get("errors", [])[:5]]
                raise ValueError("release completion gate failed: " + "; ".join(preview))
        if contract_bundle_gate_cfg:
            contract_bundle_gate_report = run_contract_bundle_gate(
                contract_bundle_gate_cfg,
                request_file,
                workspace_copy_root,
                placeholder_map,
            )
            if contract_bundle_gate_report.get("error_count", 0):
                preview = [str(item) for item in contract_bundle_gate_report.get("errors", [])[:5]]
                raise ValueError("contract bundle gate failed: " + "; ".join(preview))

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
        "bootloader_contract_gate": bootloader_contract_gate_report,
        "schema_governance_gate": schema_governance_gate_report,
        "docs_parity_gate": docs_parity_gate_report,
        "release_checklist_gate": release_checklist_gate_report,
        "release_completion_gate": release_completion_gate_report,
        "contract_bundle_gate": contract_bundle_gate_report,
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
    write_summary(
        output_dir,
        request_id,
        mode,
        status,
        inspected_reports,
        missing_expected,
        build_stage_info,
        workspace_audit_report,
        bootloader_contract_gate_report,
        schema_governance_gate_report,
        docs_parity_gate_report,
        release_checklist_gate_report,
        release_completion_gate_report,
        contract_bundle_gate_report,
    )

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
            "bootloader_contract_gate": bootloader_contract_gate_report,
            "schema_governance_gate": schema_governance_gate_report,
            "docs_parity_gate": docs_parity_gate_report,
            "release_checklist_gate": release_checklist_gate_report,
            "release_completion_gate": release_completion_gate_report,
            "contract_bundle_gate": contract_bundle_gate_report,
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
