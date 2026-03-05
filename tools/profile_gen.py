#!/usr/bin/env python3
# tools/gen_motor_profiles.py
# [placeholder-version: gen_motor_profiles.py v2]
#
# YAML -> C++ generator for Infinity-ESC motor profiles.
#
# - Uses PyYAML (safe_load_all) to support:
#     * multiple documents per file
#     * profiles: [...] list
#     * single mapping per file
# - No numeric domain constraints: KV, poles, voltages, etc. are free.
# - Only the *field names* are fixed where needed (kv, poles, brake_curve, etc.).
# - All extra numeric keys are emitted as "extras" and can be consumed by Engine.
#
# Usage:
#   python3 tools/gen_motor_profiles.py --in config/profiles --out generated_dir
#
# It will create:
#   generated_dir/motor_profiles_generated.hpp
#
# Expected YAML shapes (all supported):
#
#   # 1) multiple docs in one file
#   ---
#   name: "Slot 6500"
#   kv: 6500
#   poles: 12
#   voltage_start: 1.8
#   voltage_max: 14.0
#   current_limit: 20.0
#   start_boost: 0.15
#   ramp_rate: 0.6
#   brake_curve: "linear"
#   ---
#   name: "Slot 11000"
#   kv: 11000
#   ...
#
#   # 2) profiles-list
#   profiles:
#     - name: "RC mild"
#       kv: 3000
#       poles: 4
#       voltage_start: 3.0
#       ...
#
#   # 3) single profile per file (top-level mapping)
#   name: "Drone high-kV"
#   kv: 2400
#   poles: 14
#   ...
#
# The generated C++ expects a MotorProfile and Extra struct in
#   <inf_esc_core/config/motor_profile.hpp>
# with layout compatible with what we emit here.
#

import argparse
import os
import re
import sys
from pathlib import Path
from typing import Dict, Any, List, Tuple

import yaml

# ---------------------------------------------------------
# Utilities
# ---------------------------------------------------------

def slugify(name: str) -> str:
    s = re.sub(r'[^A-Za-z0-9]+', '_', name.strip())
    s = re.sub(r'_+', '_', s)
    return s.strip('_').lower() or "profile"

# Field names that have special meaning in C++ MotorProfile
CORE_FIELDS_INT = {"kv", "poles"}
CORE_FIELDS_FLOAT = {
    "voltage_start",   # new: start voltage where motor begins to turn
    "voltage_max",
    "current_limit",
    "start_boost",
    "ramp_rate",
}
SPECIAL_FIELDS = {"name", "brake_curve"} | CORE_FIELDS_INT | CORE_FIELDS_FLOAT

# C++ enum mapping for brake_curve; only names are fixed, values are free to choose in YAML.
BRAKE_ENUM_MAP = {
    "linear":  "BrakeCurve::Linear",
    "expo-2":  "BrakeCurve::Expo2",
    "expo-3":  "BrakeCurve::Expo3",
    "expo-4":  "BrakeCurve::Expo4",
}

def norm_brake(value: Any, fname: str) -> str:
    if value is None:
        # default if not specified
        return "BrakeCurve::Linear"
    if not isinstance(value, str):
        raise ValueError(f"brake_curve must be string in {fname}, got {type(value)}")
    key = value.strip().lower()
    if key not in BRAKE_ENUM_MAP:
        allowed = ", ".join(BRAKE_ENUM_MAP.keys())
        raise ValueError(f"Invalid brake_curve '{value}' in {fname}. Allowed: {allowed}")
    return BRAKE_ENUM_MAP[key]

def as_int(val: Any, field: str, fname: str) -> int:
    try:
        return int(val)
    except Exception:
        raise ValueError(f"Field '{field}' in {fname} must be integer-like, got '{val}'")

def as_float(val: Any, field: str, fname: str) -> float:
    try:
        return float(val)
    except Exception:
        raise ValueError(f"Field '{field}' in {fname} must be float-like, got '{val}'")

# ---------------------------------------------------------
# YAML loading
# ---------------------------------------------------------

def load_profiles_from_file(path: Path) -> List[Dict[str, Any]]:
    profiles: List[Dict[str, Any]] = []
    with path.open("r", encoding="utf-8") as f:
        docs = list(yaml.safe_load_all(f))

    for doc in docs:
        if doc is None:
            continue
        # case 1: top-level has key "profiles": [...]
        if isinstance(doc, dict) and "profiles" in doc:
            items = doc["profiles"]
            if not isinstance(items, list):
                raise ValueError(f"'profiles' in {path} must be a list.")
            for p in items:
                if not isinstance(p, dict):
                    raise ValueError(f"Each profile in {path} must be a mapping.")
                profiles.append(p)
        # case 2: single mapping => one profile
        elif isinstance(doc, dict):
            profiles.append(doc)
        # case 3: list of mappings
        elif isinstance(doc, list):
            for p in doc:
                if not isinstance(p, dict):
                    raise ValueError(f"List entries in {path} must be mappings.")
                profiles.append(p)
        else:
            raise ValueError(f"Unsupported YAML structure in {path}: {type(doc)}")

    return profiles

def load_all_profiles(in_dir: Path) -> List[Dict[str, Any]]:
    all_profiles: List[Dict[str, Any]] = []
    yamls = sorted(in_dir.glob("*.yml")) + sorted(in_dir.glob("*.yaml"))
    if not yamls:
        print(f"[gen] No YAML profiles in {in_dir}", file=sys.stderr)
        sys.exit(1)

    for y in yamls:
        per_file = load_profiles_from_file(y)
        for p in per_file:
            p["_source_file"] = y.name
        all_profiles.extend(per_file)

    return all_profiles

# ---------------------------------------------------------
# C++ header generation
# ---------------------------------------------------------

HEADER_TEMPLATE = """#pragma once
/*
 * Auto-generated motor profiles.
 * Source: {src_dir_rel}
 * NOTE: do not edit by hand.
 */

#include <cstddef>
#include <inf_esc_core/config/motor_profile.hpp>

namespace inf_esc_engine::config::generated {{

using MotorProfile = inf_esc_core::config::MotorProfile;
using MotorProfileExtra = inf_esc_core::config::MotorProfileExtra;
using BrakeCurve = inf_esc_core::config::BrakeCurve;

inline constexpr std::size_t kMotorProfileCount = {count};

{extras_arrays}

inline constexpr MotorProfile kMotorProfiles[kMotorProfileCount] = {{
{profiles}
}};

}} // namespace inf_esc_engine::config::generated
"""

def build_profile_cpp(p: Dict[str, Any], idx: int, fname: str) -> Tuple[str, str]:
    """Return (extras_array_cpp, motor_profile_cpp_line)."""

    # Identity
    name = str(p.get("name", "") or "")
    kv = as_int(p.get("kv"), "kv", fname)
    poles = as_int(p.get("poles"), "poles", fname)
    brake_cpp = norm_brake(p.get("brake_curve"), fname)

    # Core floats with sane defaults (no semantic constraints)
    voltage_start = p.get("voltage_start", 0.0)
    voltage_max   = p.get("voltage_max",   0.0)
    current_limit = p.get("current_limit", 0.0)
    start_boost   = p.get("start_boost",   0.0)
    ramp_rate     = p.get("ramp_rate",     0.0)

    vs = {
        "voltage_start": as_float(voltage_start, "voltage_start", fname),
        "voltage_max":   as_float(voltage_max,   "voltage_max",   fname),
        "current_limit": as_float(current_limit, "current_limit", fname),
        "start_boost":   as_float(start_boost,   "start_boost",   fname),
        "ramp_rate":     as_float(ramp_rate,     "ramp_rate",     fname),
    }

    # Collect extras: all numeric fields not in SPECIAL_FIELDS
    extras: List[Tuple[str, float]] = []
    for k, v in p.items():
        if k in SPECIAL_FIELDS or k.startswith("_"):
            continue
        # Only numeric extras for now; strings can be added later via a different table if needed.
        if isinstance(v, (int, float)):
            extras.append((str(k), float(v)))

    extras_var = f"kMotorProfileExtras_{idx}"
    extras_lines = []
    if extras:
        extras_lines.append(f"inline constexpr MotorProfileExtra {extras_var}[] = {{")
        for (ek, ev) in extras:
            extras_lines.append(f'    MotorProfileExtra{{"{ek}", {ev}f}},')
        extras_lines.append("};")
    else:
        extras_lines.append(f"inline constexpr MotorProfileExtra {extras_var}[] = {{}};")

    extras_cpp = "\n".join(extras_lines)

    # MotorProfile initializer line
    # We assume MotorProfile layout:
    #   const char* id;
    #   const char* name;
    #   int kv;
    #   int poles;
    #   float voltage_start;
    #   float voltage_max;
    #   float current_limit;
    #   float start_boost;
    #   float ramp_rate;
    #   BrakeCurve brake;
    #   const MotorProfileExtra* extras;
    #   std::size_t extras_count;
    slug = slugify(name if name else f"profile_{idx}")

    mp_line = (
        f'    MotorProfile{{"{slug}", "{name}", '
        f"{kv}, {poles}, "
        f"{vs['voltage_start']}f, {vs['voltage_max']}f, "
        f"{vs['current_limit']}f, {vs['start_boost']}f, {vs['ramp_rate']}f, "
        f"{brake_cpp}, "
        f"{extras_var}, sizeof({extras_var})/sizeof({extras_var}[0])"
        f"}},"
    )

    return extras_cpp, mp_line

def generate_header(profiles: List[Dict[str, Any]], in_dir: Path, out_path: Path) -> None:
    extras_blocks: List[str] = []
    profile_lines: List[str] = []

    for idx, p in enumerate(profiles):
        fname = p.get("_source_file", "<unknown>")
        extras_cpp, mp_line = build_profile_cpp(p, idx, fname)
        extras_blocks.append(extras_cpp)
        profile_lines.append(mp_line)

    txt = HEADER_TEMPLATE.replace("{src_dir_rel}", str(in_dir)) \
        .replace("{count}", str(len(profiles))) \
        .replace("{extras_arrays}", "\n\n".join(extras_blocks)) \
        .replace("{profiles}", "\n".join(profile_lines))

    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(txt, encoding="utf-8")
    print(f"[gen] Generated {out_path} with {len(profiles)} profiles.")


# ---------------------------------------------------------
# Main
# ---------------------------------------------------------

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--in", dest="in_dir", required=True,
                    help="Input directory containing *.yaml / *.yml profiles")
    ap.add_argument("--out", dest="out_dir", required=True,
                    help="Output directory for generated headers")
    args = ap.parse_args()

    in_dir = Path(args.in_dir).resolve()
    out_dir = Path(args.out_dir).resolve()

    if not in_dir.is_dir():
        print(f"[gen] Input dir {in_dir} does not exist", file=sys.stderr)
        sys.exit(1)

    all_p = load_all_profiles(in_dir)
    if not all_p:
        print(f"[gen] No profiles found in {in_dir}", file=sys.stderr)
        sys.exit(1)

    # Apply optional build-time cap on compiled-in profiles
    max_profiles_env = os.environ.get("INF_ESC_ENGINE_MOTOR_PROFILE_MAX", "").strip()
    if max_profiles_env:
        try:
            limit = int(max_profiles_env)
            if limit > 0:
                all_p = all_p[:limit]
        except Exception:
            print(f"[gen] Ignoring invalid INF_ESC_ENGINE_MOTOR_PROFILE_MAX='{max_profiles_env}'", file=sys.stderr)

    out_hpp = out_dir / "motor_profiles_generated.hpp"
    generate_header(all_p, in_dir, out_hpp)


if __name__ == "__main__":
    main()
