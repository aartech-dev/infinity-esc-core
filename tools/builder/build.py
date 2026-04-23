#!/usr/bin/env python3
"""Build adapter for the generic Docker builder."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import platform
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


def append_log_line(path: Path, line: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a", encoding="utf-8", newline="\n") as handle:
        handle.write(line + "\n")


def emit_summary(log_path: Path, lines: list[str]) -> None:
    for line in lines:
        print(line, flush=True)
        append_log_line(log_path, line)


def load_json(path: Path) -> dict[str, Any]:
    with path.open("r", encoding="utf-8") as handle:
        data = json.load(handle)
    if not isinstance(data, dict):
        raise ValueError(f"JSON object expected in {path}")
    return data


def load_cmake_cache(path: Path) -> dict[str, str]:
    values: dict[str, str] = {}
    if not path.is_file():
        return values
    for raw_line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("//") or line.startswith("#"):
            continue
        if "=" not in line or ":" not in line.split("=", 1)[0]:
            continue
        left, value = line.split("=", 1)
        key, _type_name = left.split(":", 1)
        values[key] = value
    return values


def load_layout_kv(path: Path) -> dict[str, str]:
    values: dict[str, str] = {}
    if not path.is_file():
        return values
    for raw_line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw_line.strip()
        if not line or "=" not in line:
            continue
        key, value = line.split("=", 1)
        values[key.strip()] = value.strip()
    return values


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


def is_within_path(path: Path, root: Path) -> bool:
    try:
        path.resolve().relative_to(root.resolve())
        return True
    except ValueError:
        return False


def default_output_dir(source_root: Path, build_name: str) -> Path:
    return (source_root / "output" / "builder" / build_name).resolve()


def default_work_root(source_root: Path) -> Path:
    return (source_root / "output" / "_builder_work").resolve()


def validate_builder_paths(
    *,
    workspace_root: Path,
    source_root: Path,
    output_dir: Path,
    work_root: Path,
) -> None:
    if not source_root.exists():
        raise ValueError(f"source_root does not exist: {source_root}")
    if not workspace_root.exists():
        raise ValueError(f"workspace_root does not exist: {workspace_root}")
    if not is_within_path(source_root, workspace_root):
        raise ValueError(
            "source_root must be inside workspace_root so builder can copy one bounded workspace tree."
        )
    if output_dir.resolve() == work_root.resolve():
        raise ValueError("output_dir and work_root must be different directories.")
    if is_within_path(output_dir, work_root) or is_within_path(work_root, output_dir):
        raise ValueError("output_dir and work_root must not be nested inside each other.")

    allowed_workspace_output_root = (source_root / "output").resolve()
    if is_within_path(output_dir, workspace_root) and not is_within_path(output_dir, allowed_workspace_output_root):
        raise ValueError(
            "output_dir may live inside workspace_root only under source_root/output. "
            "Builder refuses arbitrary in-tree artifact paths."
        )
    if is_within_path(work_root, workspace_root) and not is_within_path(work_root, allowed_workspace_output_root):
        raise ValueError(
            "work_root may live inside workspace_root only under source_root/output. "
            "Builder refuses arbitrary in-tree work paths."
        )

    docker_roots = [
        (workspace_root / "docker").resolve(),
        (source_root / "docker").resolve(),
    ]
    for docker_root in docker_roots:
        if docker_root.exists() and (is_within_path(output_dir, docker_root) or is_within_path(work_root, docker_root)):
            raise ValueError(
                "Builder refuses docker/** artifact or work paths. Use source_root/output instead."
            )


def remove_tree(path: Path) -> None:
    if not path.exists():
        return
    if os.name == "nt":
        completed = subprocess.run(
            ["cmd.exe", "/c", "rmdir", "/s", "/q", str(path)],
            check=False,
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
        )
        if completed.returncode == 0 and not path.exists():
            return
        stderr = (completed.stderr or "").strip()
        stdout = (completed.stdout or "").strip()
        try:
            shutil.rmtree(path)
            return
        except Exception as exc:
            details = stderr or stdout or str(exc)
            raise RuntimeError(f"Failed to remove existing work tree '{path}': {details}") from exc
    shutil.rmtree(path)


def _stale_worktree_name(path: Path) -> Path:
    timestamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    candidate = path.with_name(f"{path.name}.stale-{timestamp}")
    suffix = 1
    while candidate.exists():
        candidate = path.with_name(f"{path.name}.stale-{timestamp}-{suffix}")
        suffix += 1
    return candidate


def prepare_request_work_root(path: Path) -> None:
    if path.exists():
        if os.name == "nt":
            stale_path = _stale_worktree_name(path)
            try:
                path.rename(stale_path)
            except OSError:
                remove_tree(path)
            else:
                try:
                    remove_tree(stale_path)
                except Exception:
                    # The renamed stale tree no longer blocks the active build path.
                    pass
        else:
            remove_tree(path)
    path.mkdir(parents=True, exist_ok=True)


def copy_source_tree(
    workspace_root: Path,
    workspace_copy_root: Path,
    ignore_roots: list[Path] | None = None,
    ignore_scope_root: Path | None = None,
) -> None:
    if workspace_copy_root.exists():
        remove_tree(workspace_copy_root)

    resolved_ignore_roots = [item.resolve() for item in (ignore_roots or [])]
    resolved_ignore_scope_root = ignore_scope_root.resolve() if ignore_scope_root else None

    def _ignore(path: str, names: list[str]) -> set[str]:
        ignored: set[str] = set()
        current = Path(path).resolve()
        for name in names:
            if name in {".git", ".venv", "__pycache__"}:
                ignored.add(name)
                continue
            if name.startswith("build"):
                ignored.add(name)
        ignore_scope_active = (
            resolved_ignore_scope_root is None
            or current == resolved_ignore_scope_root
            or is_within_path(current, resolved_ignore_scope_root)
        )
        if not ignore_scope_active:
            return ignored
        for ignore_root in resolved_ignore_roots:
            if current == ignore_root:
                ignored.update(names)
                continue
            try:
                relative_ignore = ignore_root.relative_to(current)
            except ValueError:
                continue
            if relative_ignore.parts:
                ignored.add(relative_ignore.parts[0])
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


def toolchain_declares_arm_gcc(toolchain_file: str) -> bool:
    if not toolchain_file:
        return False
    path = Path(toolchain_file)
    if not path.is_file():
        return False
    text = path.read_text(encoding="utf-8", errors="replace")
    return "arm-none-eabi-gcc" in text or "arm-none-eabi-g++" in text


def validate_toolchain_environment(generator: str, toolchain_file: str) -> None:
    if not toolchain_declares_arm_gcc(toolchain_file):
        return
    if generator.startswith("Visual Studio"):
        raise ValueError(
            "ARM GCC firmware build does not support Visual Studio generator. "
            "Use Ninja or another make-style generator with GNU Arm Embedded toolchain in PATH."
        )
    missing: list[str] = []
    for exe_name in ("arm-none-eabi-gcc", "arm-none-eabi-g++", "arm-none-eabi-objcopy"):
        if shutil.which(exe_name) is None:
            missing.append(exe_name)
    if missing:
        raise ValueError(
            "GNU Arm Embedded toolchain is incomplete in PATH. Missing: " + ", ".join(missing)
        )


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


def parse_required_build_outputs(value: Any) -> list[str]:
    if value is None:
        return []
    if not isinstance(value, list):
        raise ValueError("build.required_build_outputs must be a list")
    outputs: list[str] = []
    for item in value:
        text = str(item).strip().replace("\\", "/")
        if not text:
            continue
        outputs.append(text)
    return outputs


def resolve_required_build_output(build_dir: Path, relative_path: str) -> Path:
    candidate = (build_dir / relative_path).resolve()
    build_dir_resolved = build_dir.resolve()
    if candidate == build_dir_resolved or build_dir_resolved in candidate.parents:
        return candidate
    raise ValueError(f"build.required_build_outputs entry escapes build_dir: {relative_path}")


def validate_required_build_outputs(build_dir: Path, required_outputs: list[str]) -> list[dict[str, Any]]:
    results: list[dict[str, Any]] = []
    missing: list[str] = []
    for relative_path in required_outputs:
        target = resolve_required_build_output(build_dir, relative_path)
        exists = target.is_file()
        results.append(
            {
                "path": relative_path,
                "exists": exists,
                "size_bytes": target.stat().st_size if exists else 0,
            }
        )
        if not exists:
            missing.append(relative_path)
    if missing:
        raise ValueError(
            "Required build outputs missing: " + ", ".join(missing)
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


def artifact_dest_name(src_name: str, firmware_name: str) -> str:
    return artifact_dest_name_for_role(src_name, firmware_name, "release")


def append_role_suffix(filename: str, artifact_role: str) -> str:
    if artifact_role == "release":
        return filename
    path = Path(filename)
    return f"{path.stem}_{artifact_role}{path.suffix}"


def artifact_dest_name_for_role(src_name: str, firmware_name: str, artifact_role: str) -> str:
    if src_name == "firmware.bin":
        return append_role_suffix(firmware_name, artifact_role)
    if src_name == "firmware_elf":
        return append_role_suffix("firmware.elf", artifact_role)
    if src_name == "firmware.elf":
        return append_role_suffix("firmware.elf", artifact_role)
    if src_name == "firmware.hex":
        return append_role_suffix("firmware.hex", artifact_role)
    if src_name == "firmware.map":
        return append_role_suffix("firmware.map", artifact_role)
    if src_name == "firmware.lst":
        return append_role_suffix("firmware.lst", artifact_role)
    if src_name == "firmware_layout.txt":
        return append_role_suffix("firmware_layout.txt", artifact_role)
    return src_name


def official_release_filename(cache: dict[str, str], layout: dict[str, str]) -> str:
    return _summary_value(
        cache,
        "INF_ESC_FIRMWARE_RELEASE_FILENAME",
        layout.get("official_release_filename", ""),
    )


def official_release_filename_template(cache: dict[str, str], layout: dict[str, str]) -> str:
    return _summary_value(
        cache,
        "INF_ESC_FIRMWARE_RELEASE_FILENAME_TEMPLATE",
        layout.get("official_release_filename_template", ""),
    )


def validate_release_filename_contract(filename: str) -> None:
    if not filename:
        raise ValueError("Release-blocking error: official release filename is missing.")
    if not filename.endswith(".bin"):
        raise ValueError(
            f"Release-blocking error: official release filename '{filename}' must end with .bin."
        )
    if "/" in filename or "\\" in filename:
        raise ValueError(
            f"Release-blocking error: official release filename '{filename}' must be a plain filename."
        )


def collect_board_runtime_inspection(
    *,
    build_dir: Path,
    workspace_source: Path,
) -> dict[str, Any]:
    cache = load_cmake_cache(build_dir / "CMakeCache.txt")
    board_entry = Path(_summary_value(cache, "INF_ESC_CORE_BOARD_ENTRY"))
    board_entry_text = ""
    if board_entry.is_file():
        board_entry_text = board_entry.read_text(encoding="utf-8", errors="replace")

    input_backend = _summary_value(cache, "INF_ESC_CORE_INPUT_BACKEND")
    board_mode = _summary_value(cache, "INF_ESC_BOARD_BOUNDARY_PROFILE", "unknown")
    runtime_source_raw = _summary_value(cache, "INF_ESC_BOARD_RUNTIME_INSPECTION_SOURCE")
    runtime_source = Path(runtime_source_raw) if runtime_source_raw else None
    if runtime_source and not runtime_source.is_absolute():
        runtime_source = workspace_source / runtime_source

    runtime_text = ""
    if runtime_source and runtime_source.is_file():
        runtime_text = runtime_source.read_text(encoding="utf-8", errors="replace")

    return {
        "board_mode": board_mode,
        "board_entry": str(board_entry),
        "runtime_inspection_source": str(runtime_source) if runtime_source else "",
        "runtime_inspection_source_exists": bool(runtime_source and runtime_source.is_file()),
        "effective_backend": input_backend,
        "board_entry_mentions_full_duty": "FULL_DUTY" in board_entry_text,
        "runtime_source_mentions_full_duty": "FULL_DUTY" in runtime_text,
    }


def _summary_value(cache: dict[str, str], key: str, fallback: str = "") -> str:
    value = cache.get(key, "").strip()
    return value or fallback


def _cache_bool_true(value: str) -> bool:
    return value.strip().lower() in {"1", "on", "true", "yes", "enabled"}


def _cache_is_release_route(cache: dict[str, str]) -> bool:
    required_route = _summary_value(cache, "INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE", "any").lower()
    if required_route == "release":
        return True
    artifact_role = _summary_value(cache, "INF_ESC_FIRMWARE_ARTIFACT_ROLE", "release").lower()
    return artifact_role == "release"


def _validate_bootloader_policy(cache: dict[str, str]) -> dict[str, Any]:
    required_route = _summary_value(cache, "INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE", "any").lower()
    if required_route and required_route not in {"any", "release"}:
        raise ValueError(
            f"Unsupported INF_ESC_CORE_BOOTLOADER_REQUIRED_ROUTE='{required_route}' (allowed: any, release)."
        )

    bootloader_enabled = _summary_value(cache, "INF_ESC_CORE_BOOTLOADER").lower()
    bootloader_backend = _summary_value(cache, "INF_ESC_CORE_BOOTLOADER_BACKEND").lower()
    allow_stub = _cache_bool_true(_summary_value(cache, "INF_ESC_CORE_BOOTLOADER_ALLOW_STUB"))
    build_mcu = _cache_bool_true(_summary_value(cache, "INFINITY_BUILD_MCU"))
    if (
        build_mcu
        and bootloader_enabled == "on"
        and _cache_is_release_route(cache)
        and bootloader_backend == "stub"
        and not allow_stub
    ):
        raise ValueError(
            "Release-blocking error: release-capable MCU firmware build requires a board bootloader backend."
        )

    return {
        "required_route": required_route,
        "enabled": bootloader_enabled == "on",
        "backend": bootloader_backend,
        "allow_stub": allow_stub,
    }


def _discover_firmware_variants(
    firmware_dir: Path,
    cache: dict[str, str],
) -> list[dict[str, Any]]:
    if not firmware_dir.is_dir():
        return []

    variants: list[dict[str, Any]] = []
    for layout_path in sorted(firmware_dir.glob("firmware*_layout.txt")):
        layout = load_layout_kv(layout_path)
        prefix = layout_path.stem.removesuffix("_layout")
        if not prefix.startswith("firmware"):
            continue
        artifact_role = str(layout.get("artifact_role", "")).strip().lower()
        if not artifact_role:
            if prefix == "firmware":
                artifact_role = "release"
            elif prefix.startswith("firmware_"):
                artifact_role = prefix[len("firmware_") :]
            else:
                artifact_role = "release"
        artifact_role = artifact_role or "release"
        if not artifact_role:
            artifact_role = "release"
        release_filename = official_release_filename(cache, layout)
        variants.append(
            {
                "prefix": prefix,
                "artifact_role": artifact_role,
                "layout_path": layout_path,
                "layout": layout,
                "source_bin": firmware_dir / f"{prefix}.bin",
                "source_elf": firmware_dir / f"{prefix}.elf",
                "source_hex": firmware_dir / f"{prefix}.hex",
                "source_lst": firmware_dir / f"{prefix}.lst",
                "source_map": firmware_dir / f"{prefix}.map",
                "source_layout": firmware_dir / f"{prefix}_layout.txt",
                "release_filename": release_filename,
                "layout_image_layout": _summary_value(layout, "image_layout"),
                "layout_flash_base": _summary_value(layout, "flash_base"),
            }
        )
    return variants


def _select_firmware_variant(
    variants: list[dict[str, Any]],
    cache: dict[str, str],
) -> dict[str, Any]:
    requested_role = _summary_value(cache, "INF_ESC_FIRMWARE_ARTIFACT_ROLE", "release").lower()
    if requested_role:
        for variant in variants:
            if variant["artifact_role"] == requested_role:
                return variant
    for variant in variants:
        if variant["artifact_role"] == "release":
            return variant
    return variants[0]


def validate_board_artifact_contract(
    *,
    build_dir: Path,
    artifacts: list[dict[str, Any]],
) -> dict[str, Any]:
    cache = load_cmake_cache(build_dir / "CMakeCache.txt")
    firmware_dir = build_dir / "examples" / "firmware"
    variants = _discover_firmware_variants(firmware_dir, cache)
    if not variants:
        raise ValueError("Board build did not produce firmware role layout artifacts.")
    bootloader_policy = _validate_bootloader_policy(cache)
    selected_variant = _select_firmware_variant(variants, cache)
    artifact_role = selected_variant["artifact_role"]
    image_layout = selected_variant["layout_image_layout"] or _summary_value(
        cache, "INF_ESC_FIRMWARE_IMAGE_LAYOUT"
    )
    flash_base = selected_variant["layout_flash_base"] or _summary_value(
        cache, "INF_ESC_FIRMWARE_FLASH_BASE_ADDR"
    )
    release_filename = selected_variant["release_filename"]
    release_filename_tmpl = official_release_filename_template(
        cache,
        selected_variant["layout"],
    )
    boot_base = _summary_value(cache, "INF_ESC_BOOT_BOOT_BASE")
    app_base = _summary_value(cache, "INF_ESC_BOOT_APP_BASE")
    boot_addr = _summary_value(cache, "REMORA_BOOT_ADDR", boot_base)
    firmware_addr = _summary_value(cache, "REMORA_FW_ADDR", app_base)

    valid_roles = {"release", "recovery", "factory"}
    for variant in variants:
        variant_role = variant["artifact_role"]
        variant_layout = variant["layout_image_layout"]
        variant_flash_base = variant["layout_flash_base"] or flash_base
        if variant_role not in valid_roles:
            raise ValueError(f"Unsupported firmware artifact role '{variant_role}'.")
        if variant_role == "release":
            if variant_layout != "app":
                raise ValueError(
                    f"Release-blocking error: release artifact must use app layout, got '{variant_layout or 'unknown'}'."
                )
        elif variant_role in {"recovery", "factory"}:
            if variant_layout != "flash":
                raise ValueError(
                    f"{variant_role} artifact must use flash layout, got '{variant_layout or 'unknown'}'."
                )
            if boot_base and variant_flash_base and variant_flash_base != boot_base:
                raise ValueError(
                    f"{variant_role} artifact flash base '{variant_flash_base}' does not match boot base '{boot_base}'."
                )

    if not (selected_variant["source_bin"].is_file()):
        raise ValueError(f"Selected artifact role '{artifact_role}' did not produce a .bin file.")

    if artifact_role == "release":
        validate_release_filename_contract(release_filename)
        if flash_base and app_base and flash_base == boot_base:
            raise ValueError(
                "Release-blocking error: release artifact resolves to bootloader/full-flash base address."
            )
        if flash_base and app_base and flash_base != app_base:
            raise ValueError(
                f"Release-blocking error: release artifact flash base '{flash_base}' does not match app base '{app_base}'."
            )

    accepted_artifact_name = ""
    accepted_artifact_path = ""
    if artifact_role == "release":
        for item in artifacts:
            item_name = str(item.get("name", ""))
            if item_name == release_filename:
                accepted_artifact_name = item_name
                accepted_artifact_path = str(item.get("path", ""))
                break
        if not accepted_artifact_name:
            fallback_release = selected_variant["source_bin"].name
            for item in artifacts:
                item_name = str(item.get("name", ""))
                if item_name == fallback_release:
                    accepted_artifact_name = item_name
                    accepted_artifact_path = str(item.get("path", ""))
                    break
            if not accepted_artifact_name:
                raise ValueError(
                    "Release-blocking error: produced release .bin name does not match board policy."
                )

    return {
        "board_entry": _summary_value(cache, "INF_ESC_CORE_BOARD_ENTRY"),
        "board_boundary_profile": _summary_value(cache, "INF_ESC_BOARD_BOUNDARY_PROFILE"),
        "bootloader_policy": bootloader_policy,
        "artifact_role": artifact_role,
        "image_layout": image_layout,
        "flash_base": flash_base,
        "boot_base": boot_base,
        "app_base": app_base,
        "official_release_filename_template": release_filename_tmpl,
        "official_release_filename": release_filename,
        "accepted_release_artifact_name": accepted_artifact_name,
        "accepted_release_artifact_path": accepted_artifact_path,
        "boot_addr": boot_addr,
        "firmware_addr": firmware_addr,
        "selected_variant": selected_variant["layout_path"].name,
        "variants": [
            {
                "artifact_role": variant["artifact_role"],
                "layout": str(variant["layout_path"]),
                "flash_base": variant["layout_flash_base"],
                "image_layout": variant["layout_image_layout"],
                "has_bin": variant["source_bin"].is_file(),
            }
            for variant in variants
        ],
    }


def build_summary_lines(
    *,
    request_id: str,
    request: dict[str, Any],
    status: str,
    exit_code: int,
    build_dir: Path,
    build_type: str,
    generator: str,
    jobs: int,
    targets: list[str],
    build_examples: bool,
    build_mcu: bool,
    enable_tests: bool,
    emit_debug_artifacts: bool,
    artifacts: list[dict[str, Any]],
    contract: dict[str, Any],
) -> list[str]:
    cache = load_cmake_cache(build_dir / "CMakeCache.txt")
    metadata = request.get("metadata", {})
    matrix_build = str(metadata.get("matrix_build", "")).strip() if isinstance(metadata, dict) else ""
    board_entry = _summary_value(cache, "INF_ESC_CORE_BOARD_ENTRY")
    board_profile = _summary_value(cache, "INF_ESC_BOARD_BOUNDARY_PROFILE")
    motor_comm_model = _summary_value(cache, "MOTOR_COMM_MODEL")
    input_backend = _summary_value(cache, "INF_ESC_CORE_INPUT_BACKEND")
    sensors_backend = _summary_value(cache, "INF_ESC_CORE_SENSORS_BACKEND")
    bootloader = _summary_value(cache, "INF_ESC_CORE_BOOTLOADER")
    startup_sensorless = _summary_value(cache, "INF_ESC_CORE_STARTUP_SENSORLESS")
    flash_base = _summary_value(cache, "INF_ESC_FIRMWARE_FLASH_BASE_ADDR")
    image_layout = _summary_value(cache, "INF_ESC_FIRMWARE_IMAGE_LAYOUT")
    artifact_role = _summary_value(cache, "INF_ESC_FIRMWARE_ARTIFACT_ROLE", "release")
    release_filename_tmpl = _summary_value(cache, "INF_ESC_FIRMWARE_RELEASE_FILENAME_TEMPLATE")
    release_filename = _summary_value(cache, "INF_ESC_FIRMWARE_RELEASE_FILENAME")
    linker_script = _summary_value(cache, "INF_ESC_FIRMWARE_LINKER_SCRIPT")
    control_profile = _summary_value(cache, "INF_ESC_ENGINE_CONTROL_PROFILE_ID")
    host_label = f"{platform.system()} {platform.release()} ({platform.machine()})".strip()
    artifact_names = ", ".join(item["name"] for item in artifacts) if artifacts else "-"

    lines = [
        "------------------------------------------------------------",
        "Infinity ESC Build Summary",
        f"  Request                 : {request_id}",
        f"  Status                  : {status} (exit={exit_code})",
    ]
    if matrix_build:
        lines.append(f"  Matrix build            : {matrix_build}")
    if board_entry:
        lines.append(f"  Board entry             : {board_entry}")
    if board_profile:
        lines.append(f"  Board boundary profile  : {board_profile}")
    if motor_comm_model:
        lines.append(f"  Commutation model       : {motor_comm_model}")
    if input_backend:
        lines.append(f"  Input backend           : {input_backend}")
    if sensors_backend:
        lines.append(f"  Sensors backend         : {sensors_backend}")
    if bootloader:
        lines.append(f"  Update route requires bootloader : {bootloader}")
    if startup_sensorless:
        lines.append(f"  Startup sensorless      : {startup_sensorless}")
    bootloader_policy = contract.get("bootloader_policy", {})
    if isinstance(bootloader_policy, dict):
        if bootloader_policy.get("required_route"):
            lines.append(f"  Bootloader route        : {bootloader_policy.get('required_route')}")
        if bootloader_policy.get("backend"):
            lines.append(f"  Bootloader backend      : {bootloader_policy.get('backend')}")
        if bootloader_policy.get("allow_stub") is not None:
            lines.append(
                f"  Bootloader allow-stub   : {'ON' if bootloader_policy.get('allow_stub') else 'OFF'}"
            )
    if control_profile:
        lines.append(f"  Control profile         : {control_profile}")
    lines.extend(
        [
            f"  CMake targets built     : {', '.join(targets) if targets else '-'}",
            f"  Artifacts emitted       : {artifact_names}",
            f"  MCU build               : {'ON' if build_mcu else 'OFF'}",
            f"  Examples                : {'ON' if build_examples else 'OFF'}",
            f"  Tests                   : {'ON' if enable_tests else 'OFF'}",
            f"  Build type              : {build_type}",
            f"  Generator               : {generator}",
            f"  Parallel jobs           : {max(1, jobs)}",
            f"  Debug artifacts         : {'ON' if emit_debug_artifacts else 'OFF'}",
            f"  Build time (UTC)        : {utc_now()}",
            f"  Host                    : {host_label}",
        ]
    )
    if flash_base:
        lines.append(f"  Flash base              : {flash_base}")
    if artifact_role:
        lines.append(f"  Artifact role           : {artifact_role}")
    if image_layout:
        lines.append(f"  Image layout            : {image_layout}")
    if release_filename_tmpl:
        lines.append(f"  Release name template   : {release_filename_tmpl}")
    if release_filename:
        lines.append(f"  Official release name   : {release_filename}")
    accepted_release_artifact = str(contract.get("accepted_release_artifact_name", "")).strip()
    if accepted_release_artifact:
        lines.append(f"  Accepted release file   : {accepted_release_artifact}")
    if linker_script:
        lines.append(f"  Linker script           : {linker_script}")
    lines.append("------------------------------------------------------------")
    return lines


def collect_artifacts(
    build_dir: Path,
    build_root: Path,
    firmware_output_dir: Path,
    meta_output_dir: Path,
    firmware_name: str,
    output_files_mode: str,
) -> list[dict[str, Any]]:
    artifacts: list[Path] = []
    seen_artifact_names: set[str] = set()
    firmware_dir = build_dir / "examples" / "firmware"
    cache = load_cmake_cache(build_dir / "CMakeCache.txt")
    firmware_variants = _discover_firmware_variants(firmware_dir, cache)
    if not firmware_variants:
        firmware_variants = [
            {
                "prefix": "firmware",
                "artifact_role": _summary_value(cache, "INF_ESC_FIRMWARE_ARTIFACT_ROLE", "release"),
                "layout_path": firmware_dir / "firmware_layout.txt",
                "layout": {},
                "source_bin": firmware_dir / "firmware.bin",
                "source_elf": firmware_dir / "firmware.elf",
                "source_hex": firmware_dir / "firmware.hex",
                "source_lst": firmware_dir / "firmware.lst",
                "source_map": firmware_dir / "firmware.map",
                "source_layout": firmware_dir / "firmware_layout.txt",
                "release_filename": official_release_filename(cache, {}),
                "layout_image_layout": "",
                "layout_flash_base": "",
            }
        ]
    selected_variant = _select_firmware_variant(firmware_variants, cache)
    release_filename = selected_variant["release_filename"]

    def variant_artifact_dest(name: str, variant: dict[str, Any]) -> str:
        variant_role = variant["artifact_role"]
        if variant_role == "release" and name.endswith(".bin"):
            if release_filename:
                return release_filename
            return firmware_name
        return artifact_dest_name_for_role(name, firmware_name, variant_role)

    selected_sources: list[tuple[Path, str]] = []

    for variant in firmware_variants:
        selected_sources.extend(
            [
                (variant["source_bin"], variant_artifact_dest(variant["source_bin"].name, variant)),
                (variant["source_elf"], variant_artifact_dest(variant["source_elf"].name, variant)),
                (variant["source_hex"], variant_artifact_dest(variant["source_hex"].name, variant)),
                (variant["source_layout"], variant_artifact_dest(variant["source_layout"].name, variant)),
            ]
        )
        if output_files_mode == "full":
            selected_sources.extend(
                [
                    (variant["source_lst"], variant_artifact_dest(variant["source_lst"].name, variant)),
                    (variant["source_map"], variant_artifact_dest(variant["source_map"].name, variant)),
                ]
            )

    if firmware_dir.is_dir():
        for src_path, dest_name in selected_sources:
            if not src_path.is_file():
                continue
            if dest_name in seen_artifact_names:
                continue
            copied = maybe_copy(src_path, firmware_output_dir / dest_name)
            if copied:
                artifacts.append(copied)
                seen_artifact_names.add(dest_name)

    if output_files_mode == "full":
        copied = maybe_copy(build_dir / "CMakeCache.txt", meta_output_dir / "CMakeCache.txt")
        if copied:
            artifacts.append(copied)

    result: list[dict[str, Any]] = []
    for path in artifacts:
        result.append(
            {
                "name": path.name,
                "path": rel(path, build_root),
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


def write_status_file(meta_output_dir: Path, request_id: str, build_name: str, status: str, exit_code: int, status_file_name: str) -> None:
    data = {
        "format": "builder_status_v1",
        "timestamp_utc": utc_now(),
        "request_id": request_id,
        "build_name": build_name,
        "status": status,
        "exit_code": exit_code,
        "log_file": "logs/build.log",
        "result_file": "meta/build_result.json",
        "request_file": "meta/request.json",
    }
    write_json(meta_output_dir / status_file_name, data)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--workspace-root", required=False)
    parser.add_argument("--source-root", required=True)
    parser.add_argument("--request-file", required=True)
    parser.add_argument("--output-dir", required=False)
    parser.add_argument("--work-root", required=False)
    args = parser.parse_args()

    workspace_root_input = Path(args.workspace_root or args.source_root).resolve()
    source_root = Path(args.source_root).resolve()
    request_file = Path(args.request_file).resolve()

    request = load_json(request_file)
    if request.get("format") != "builder_request_v1":
        raise ValueError(f"Unsupported request format in {request_file}")

    request_id = safe_request_id(str(os.environ.get("BUILDER_REQUEST_ID") or request.get("request_id") or request_file.stem))
    metadata = request.get("metadata", {})
    matrix_build = str(metadata.get("matrix_build", "")).strip() if isinstance(metadata, dict) else ""
    build_name = safe_request_id(
        str(os.environ.get("BUILDER_BUILD_NAME") or request.get("build_name") or matrix_build or request_id)
    )
    output_dir = Path(args.output_dir).resolve() if args.output_dir else default_output_dir(source_root, build_name)
    work_root = Path(args.work_root).resolve() if args.work_root else default_work_root(source_root)
    build_cfg = request.get("build", {})
    if not isinstance(build_cfg, dict):
        raise ValueError("build must be an object")

    output_dir.mkdir(parents=True, exist_ok=True)
    firmware_output_dir = output_dir / "firmware"
    logs_output_dir = output_dir / "logs"
    meta_output_dir = output_dir / "meta"
    meta_output_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(request_file, meta_output_dir / "request.json")

    request_work_root = work_root / request_id
    workspace_copy_root = request_work_root / "workspace"
    try:
        source_subpath = source_root.relative_to(workspace_root_input)
    except ValueError:
        source_subpath = Path(".")
    workspace_source = workspace_copy_root / source_subpath
    build_dir = request_work_root / "build"
    log_path = logs_output_dir / "build.log"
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
    required_build_outputs = parse_required_build_outputs(build_cfg.get("required_build_outputs", []))
    if any(item.endswith((".map", ".lst")) for item in required_build_outputs):
        emit_debug_artifacts = True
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
    contract: dict[str, Any] = {}
    critical_config: dict[str, Any] = {}
    required_output_report: list[dict[str, Any]] = []
    error_message = ""

    try:
        validate_builder_paths(
            workspace_root=workspace_root_input,
            source_root=source_root,
            output_dir=output_dir,
            work_root=work_root,
        )
        prepare_request_work_root(request_work_root)
        copy_source_tree(
            workspace_root_input,
            workspace_copy_root,
            ignore_roots=[output_dir, work_root],
            ignore_scope_root=source_root,
        )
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
        validate_toolchain_environment(generator, toolchain_file)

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
                "--verbose",
                "--target",
                target,
                "-j",
                str(max(1, jobs)),
            ]
            run_streaming(build_cmd, cwd=workspace_source, log_path=log_path, env=build_env)

        required_output_report = validate_required_build_outputs(build_dir, required_build_outputs)
        artifacts = collect_artifacts(
            build_dir=build_dir,
            build_root=output_dir,
            firmware_output_dir=firmware_output_dir,
            meta_output_dir=meta_output_dir,
            firmware_name=firmware_name,
            output_files_mode=output_files_mode,
        )
        contract = validate_board_artifact_contract(
            build_dir=build_dir,
            artifacts=artifacts,
        )
        critical_config = collect_board_runtime_inspection(
            build_dir=build_dir,
            workspace_source=workspace_source,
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
        "build_name": build_name,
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
            "required_build_outputs": required_build_outputs,
            "firmware_name": firmware_name,
            "cmake_args": cmake_args,
        },
        "output": {
            "build_root": str(output_dir),
            "firmware_dir": str(firmware_output_dir),
            "logs_dir": str(logs_output_dir),
            "meta_dir": str(meta_output_dir),
        },
        "overlays": overlays,
        "artifacts": artifacts,
        "contract": contract,
        "critical_config": critical_config,
        "required_build_outputs": required_output_report,
        "metadata": metadata if isinstance(metadata, dict) else {},
    }
    if error_message:
        result["error"] = {"message": error_message}

    write_json(meta_output_dir / "build_result.json", result)
    write_status_file(meta_output_dir, request_id, build_name, status, exit_code, status_file_name)
    emit_summary(
        log_path,
        build_summary_lines(
            request_id=request_id,
            request=request,
            status=status,
            exit_code=exit_code,
            build_dir=build_dir,
            build_type=build_type,
            generator=generator,
            jobs=jobs,
            targets=targets,
            build_examples=build_examples,
            build_mcu=build_mcu,
            enable_tests=enable_tests,
            emit_debug_artifacts=emit_debug_artifacts,
            artifacts=artifacts,
            contract=contract,
        ),
    )
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
