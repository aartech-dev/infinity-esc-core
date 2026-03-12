#!/usr/bin/env python3
"""Build adapter for the generic Docker builder."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import platform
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


def validate_remora_release_filename(filename: str, forbidden_tokens: list[str]) -> None:
    if not filename:
        raise ValueError("Release-blocking error: Remora official release filename is missing.")
    if not filename.endswith(".bin"):
        raise ValueError(
            f"Release-blocking error: Remora official release filename '{filename}' must end with .bin."
        )
    if "/" in filename or "\\" in filename:
        raise ValueError(
            f"Release-blocking error: Remora official release filename '{filename}' must be a plain filename."
        )
    if not re.fullmatch(r"remora-v[0-9]+-[A-Za-z0-9._-]+\.bin", filename):
        raise ValueError(
            "Release-blocking error: Remora official release filename must match "
            "'remora-[version]-[tag].bin'."
        )
    upper_name = filename.upper()
    for token in forbidden_tokens:
        token_upper = token.strip().upper()
        if token_upper and token_upper in upper_name:
            raise ValueError(
                f"Release-blocking error: Remora official release filename '{filename}' contains forbidden token '{token}'."
            )


def validate_remora_critical_config(
    *,
    build_dir: Path,
    workspace_source: Path,
) -> dict[str, Any]:
    cache = load_cmake_cache(build_dir / "CMakeCache.txt")
    if not is_remora_build(cache):
        return {}

    board_entry = Path(_summary_value(cache, "INF_ESC_CORE_BOARD_ENTRY"))
    board_entry_text = ""
    if board_entry.is_file():
        board_entry_text = board_entry.read_text(encoding="utf-8", errors="replace")

    input_backend = _summary_value(cache, "INF_ESC_CORE_INPUT_BACKEND")
    board_mode = "unknown"
    runtime_source = None
    if "public" in str(board_entry).lower():
        board_mode = "public_hal"
        runtime_source = workspace_source / "boards" / "public" / "infinity-esc-board-public-remora" / "src" / "hal" / "remora_platform_hal.cpp"
    elif "private" in str(board_entry).lower():
        board_mode = "private_reg"
        runtime_source = workspace_source / "boards" / "private" / "infinity-esc-board-private-remora" / "src" / "board" / "reg" / "board_reg_hal.cpp"

    runtime_text = ""
    if runtime_source and runtime_source.is_file():
        runtime_text = runtime_source.read_text(encoding="utf-8", errors="replace")

    comp_map = _summary_value(cache, "REMORA_COMP_MAP")
    analog_pin = _summary_value(cache, "REMORA_ANALOG_PIN")
    input_mode = _summary_value(cache, "REMORA_INPUT_MODE")
    io_aux = _summary_value(cache, "REMORA_IO_AUX")

    analog_runtime_status = "unknown"
    if "kAnalogAdcChannel" in runtime_text and "remora_adc_read_mv" in runtime_text:
        analog_runtime_status = "channel_runtime_path"
        if board_mode == "private_reg" and "remora_gpioa_set_analog(6u)" in runtime_text:
            analog_runtime_status = "gpio_pin_6_plus_channel_runtime_path"

    full_duty_status = "unknown"
    if "remora_pwm_counts_from_q15" in runtime_text and "kQ15Max" in runtime_text:
        full_duty_status = "internal_q15_pwm_scaling"

    input_mode_status = "unknown"
    if board_mode == "public_hal":
        input_mode_status = "board_metadata_plus_effective_backend_lock"
    elif board_mode == "private_reg":
        input_mode_status = "board_metadata_only_effective_backend_lock"

    return {
        "board_mode": board_mode,
        "board_entry": str(board_entry),
        "comp_map": {
            "expected": "123",
            "resolved": comp_map,
            "status": "active" if comp_map == "123" else "mismatch",
        },
        "analog_pin": {
            "expected": "6",
            "resolved": analog_pin,
            "status": "metadata_plus_runtime_validation" if analog_pin == "6" else "mismatch",
            "runtime_path": analog_runtime_status,
        },
        "input_mode": {
            "expected": "1",
            "resolved": input_mode,
            "status": "aligned_with_effective_backend" if input_mode == "1" else "mismatch",
            "effective_backend": input_backend,
            "runtime_selector": input_mode_status,
        },
        "io_aux": {
            "resolved": io_aux,
            "status": "active_board_data" if io_aux == "1" else "mismatch",
        },
        "full_duty": {
            "build_flag_present": "FULL_DUTY" in board_entry_text or "FULL_DUTY" in runtime_text,
            "status": full_duty_status,
        },
    }


def _summary_value(cache: dict[str, str], key: str, fallback: str = "") -> str:
    value = cache.get(key, "").strip()
    return value or fallback


def is_remora_build(cache: dict[str, str]) -> bool:
    board_entry = _summary_value(cache, "INF_ESC_CORE_BOARD_ENTRY").lower()
    return "remora" in board_entry


def validate_remora_artifact_contract(
    *,
    build_dir: Path,
    artifacts: list[dict[str, Any]],
) -> dict[str, Any]:
    cache = load_cmake_cache(build_dir / "CMakeCache.txt")
    if not is_remora_build(cache):
        return {}

    layout = load_layout_kv(build_dir / "examples" / "firmware" / "firmware_layout.txt")
    artifact_role = _summary_value(cache, "INF_ESC_FIRMWARE_ARTIFACT_ROLE", layout.get("artifact_role", "release"))
    image_layout = _summary_value(cache, "INF_ESC_FIRMWARE_IMAGE_LAYOUT", layout.get("image_layout", ""))
    flash_base = _summary_value(cache, "INF_ESC_FIRMWARE_FLASH_BASE_ADDR", layout.get("flash_base", ""))
    release_filename = official_release_filename(cache, layout)
    release_filename_tmpl = official_release_filename_template(cache, layout)
    forbidden_tokens_raw = _summary_value(cache, "REMORA_FORBIDDEN_RELEASE_NAME_TOKENS")
    forbidden_tokens = [token.strip() for token in forbidden_tokens_raw.split(";") if token.strip()]
    boot_addr = _summary_value(cache, "REMORA_BOOT_ADDR")
    firmware_addr = _summary_value(cache, "REMORA_FW_ADDR")
    bin_artifacts = [item for item in artifacts if str(item.get("name", "")).lower().endswith(".bin")]

    if artifact_role not in {"release", "recovery", "factory"}:
        raise ValueError(f"Unsupported Remora artifact role '{artifact_role}'.")

    if not bin_artifacts:
        raise ValueError("Remora build did not produce any .bin artifact.")

    accepted_artifact_name = ""
    accepted_artifact_path = ""

    if artifact_role == "release":
        if image_layout != "app":
            raise ValueError(
                f"Release-blocking error: Remora release artifact must use app layout, got '{image_layout or 'unknown'}'."
            )
        validate_remora_release_filename(release_filename, forbidden_tokens)
        if len(bin_artifacts) != 1:
            raise ValueError(
                "Release-blocking error: Remora official release must produce exactly one .bin artifact."
            )
        if str(bin_artifacts[0].get("name", "")) != release_filename:
            raise ValueError(
                "Release-blocking error: produced Remora release .bin name does not match board policy."
            )
        accepted_artifact_name = str(bin_artifacts[0].get("name", ""))
        accepted_artifact_path = str(bin_artifacts[0].get("path", ""))
        if boot_addr and flash_base and flash_base == boot_addr:
            raise ValueError(
                "Release-blocking error: Remora release artifact resolves to bootloader/full-flash base address."
            )
        if firmware_addr and flash_base and flash_base != firmware_addr:
            raise ValueError(
                f"Release-blocking error: Remora release artifact flash base '{flash_base}' does not match firmware address '{firmware_addr}'."
            )
    elif artifact_role in {"recovery", "factory"}:
        if image_layout != "flash":
            raise ValueError(
                f"Remora {artifact_role} artifact must use flash layout, got '{image_layout or 'unknown'}'."
            )
        if boot_addr and flash_base and flash_base != boot_addr:
            raise ValueError(
                f"Remora {artifact_role} artifact flash base '{flash_base}' does not match boot address '{boot_addr}'."
            )

    return {
        "board_family": "Remora",
        "artifact_role": artifact_role,
        "image_layout": image_layout,
        "flash_base": flash_base,
        "official_release_filename_template": release_filename_tmpl,
        "official_release_filename": release_filename,
        "accepted_release_artifact_name": accepted_artifact_name,
        "accepted_release_artifact_path": accepted_artifact_path,
        "boot_addr": boot_addr,
        "firmware_addr": firmware_addr,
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
    remora_board = _summary_value(cache, "REMORA_BOARD")
    update_route = _summary_value(cache, "REMORA_UPDATE_ROUTE")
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
    if remora_board:
        lines.append(f"  Board variant           : {remora_board}")
    if update_route:
        lines.append(f"  Update route            : {update_route}")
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
    artifact_role = _summary_value(cache, "INF_ESC_FIRMWARE_ARTIFACT_ROLE", "release")
    layout = load_layout_kv(build_dir / "examples" / "firmware" / "firmware_layout.txt")
    release_filename = official_release_filename(cache, layout)
    if firmware_dir.is_dir():
        if output_files_mode == "full":
            for path in sorted(firmware_dir.iterdir()):
                if path.is_file():
                    if path.name == "firmware.bin" and artifact_role == "release" and release_filename:
                        dest_name = release_filename
                    else:
                        dest_name = artifact_dest_name_for_role(path.name, firmware_name, artifact_role)
                    if dest_name in seen_artifact_names:
                        continue
                    copied = maybe_copy(path, firmware_output_dir / dest_name)
                    if copied:
                        artifacts.append(copied)
                        seen_artifact_names.add(dest_name)
        else:
            selected = [
                (
                    "firmware.bin",
                    release_filename if artifact_role == "release" and release_filename
                    else artifact_dest_name_for_role("firmware.bin", firmware_name, artifact_role),
                ),
                ("firmware.elf", artifact_dest_name_for_role("firmware.elf", firmware_name, artifact_role)),
                ("firmware.hex", artifact_dest_name_for_role("firmware.hex", firmware_name, artifact_role)),
                ("firmware_layout.txt", artifact_dest_name_for_role("firmware_layout.txt", firmware_name, artifact_role)),
            ]
            for src_name, dest_name in selected:
                copied = maybe_copy(firmware_dir / src_name, firmware_output_dir / dest_name)
                if copied:
                    artifacts.append(copied)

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

        artifacts = collect_artifacts(
            build_dir=build_dir,
            build_root=output_dir,
            firmware_output_dir=firmware_output_dir,
            meta_output_dir=meta_output_dir,
            firmware_name=firmware_name,
            output_files_mode=output_files_mode,
        )
        contract = validate_remora_artifact_contract(
            build_dir=build_dir,
            artifacts=artifacts,
        )
        critical_config = validate_remora_critical_config(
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
