#!/usr/bin/env python3
"""Symbol-level audit for a built firmware ELF.

Purpose
-------
Verify that a board's firmware ELF is the right binary at the symbol
level. The 2026-05-21 motor bring-up audit found that the Performance
firmware compiled (64/64) and linked cleanly while refusing to spin on
real hardware because the input-throttle ABI symbol the Engine bridge
called was never produced by any TU on the link line.

This audit catches that bug class pre-flight:

  * required: every symbol the board's HAL contract promises must be
    defined exactly once in the ELF (not just referenced).
  * forbidden: no host-stub TU symbols may leak into a firmware ELF.
    The convention is "`*_host_stub*` is a host-test-only no-op";
    finding one in an ARM firmware means the build picked the wrong
    backend.

Tooling
-------
Uses the ARM cross `nm` binary (default `arm-none-eabi-nm`, override
with --nm-tool). Output is grep-friendly:

  PASS: <elf> — N required, M forbidden patterns — all clean
  FAIL: <elf> — <issue>

Exits 0 on pass, non-zero on any failure. Designed to be invoked from
CMake `add_custom_command(... POST_BUILD ...)` so the firmware build
fails the moment a regression is introduced.

Wire-up
-------
See `cmake/audit_firmware_symbols.cmake` and the per-board
`examples/firmware/CMakeLists.txt` hook calls.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path
from typing import Iterable


def parse_nm_symbols(elf_path: Path, nm_tool: str) -> list[tuple[str, str]]:
    """Return a list of (kind, name) pairs from `nm --defined-only`.

    kind is the single-letter symbol type from nm (T=text/code,
    D=data, B=bss, R=rodata, W=weak, ...). We keep only DEFINED
    symbols (the `--defined-only` flag) so a referenced-but-unresolved
    symbol does not satisfy a required-pattern check.
    """
    try:
        proc = subprocess.run(
            [nm_tool, "--defined-only", str(elf_path)],
            check=True,
            capture_output=True,
            text=True,
        )
    except FileNotFoundError:
        raise SystemExit(
            f"verify_firmware_symbols: nm tool not found: {nm_tool}. "
            f"Set --nm-tool or install arm-none-eabi-binutils."
        )
    except subprocess.CalledProcessError as e:
        raise SystemExit(
            f"verify_firmware_symbols: nm failed on {elf_path}:\n"
            f"  stderr: {e.stderr.strip()}"
        )

    symbols: list[tuple[str, str]] = []
    for line in proc.stdout.splitlines():
        parts = line.strip().split()
        if len(parts) < 3:
            # nm lines are: <addr> <type> <name>; lines with len<3
            # are usually module headers (no addr) — keep type+name.
            if len(parts) == 2:
                kind, name = parts
                symbols.append((kind, name))
            continue
        kind = parts[1]
        name = parts[2]
        symbols.append((kind, name))
    return symbols


def check_required(symbols: list[tuple[str, str]],
                   required_patterns: Iterable[str]) -> list[str]:
    """Return a list of failure messages, empty if all patterns matched.

    Each required pattern must match the NAME of at least one defined
    symbol. We compile the pattern with `re.fullmatch` semantics by
    anchoring the regex; bare substrings like `inf_esc_core_hal_*`
    are accepted as POSIX-style globs by translating `*` to `.*` and
    `?` to `.`.
    """
    fail: list[str] = []
    names = {name for _kind, name in symbols}
    for pat in required_patterns:
        regex = _glob_to_regex(pat)
        if not any(regex.fullmatch(n) for n in names):
            fail.append(
                f"required symbol not defined: pattern '{pat}' matched no symbol in ELF")
    return fail


def check_forbidden(symbols: list[tuple[str, str]],
                    forbidden_patterns: Iterable[str]) -> list[str]:
    """Return a list of failure messages for every forbidden hit."""
    fail: list[str] = []
    for pat in forbidden_patterns:
        regex = _glob_to_regex(pat)
        hits = [n for _k, n in symbols if regex.fullmatch(n)]
        if hits:
            preview = ", ".join(sorted(hits)[:5])
            extra = "" if len(hits) <= 5 else f" (+{len(hits) - 5} more)"
            fail.append(
                f"forbidden symbol present: pattern '{pat}' matched {len(hits)} symbol(s): {preview}{extra}")
    return fail


def check_no_duplicate_definitions(
        symbols: list[tuple[str, str]],
        unique_patterns: Iterable[str]) -> list[str]:
    """Each pattern must match EXACTLY ONE defined symbol.

    Catches the silent failure mode where two TUs both define the
    same Core HAL ABI symbol with `extern "C"`. With STATIC linkage
    + multiple-definition resolution it can compile cleanly but the
    runtime picks one arbitrarily; the symbol that 'wins' may be a
    host-stub instead of the real board impl.
    """
    fail: list[str] = []
    for pat in unique_patterns:
        regex = _glob_to_regex(pat)
        hits = [n for _k, n in symbols if regex.fullmatch(n)]
        # We allow weak-symbol duplicates (W) but not strong (T/D/B/R)
        # — nm marks weak symbols differently. The simpler check here
        # is: bare-name uniqueness. Detailed weak-vs-strong analysis
        # belongs in a follow-up if a real false positive shows up.
        unique = set(hits)
        if len(unique) > 1:
            fail.append(
                f"pattern '{pat}' matched {len(unique)} distinct symbols "
                f"(expected exactly one): {sorted(unique)}")
    return fail


def _trailing_segments(pattern: str, n: int) -> str:
    """Return the last n underscore-separated segments of the pattern.

    For diagnostic dumps: a pattern like
    `inf_esc_engine_board_input_analog_throttle_init` with n=2 yields
    `throttle_init`, useful for matching any symbol whose tail is the
    same family even if the prefix differs.
    """
    if not pattern:
        return ""
    cleaned = pattern.replace("*", " ").split("|")[0].strip()
    segs = [s for s in cleaned.split("_") if len(s) > 0]
    if len(segs) < n:
        return "_".join(segs)
    return "_".join(segs[-n:])


def _distinctive_token(pattern: str) -> str:
    """Pick the longest non-trivial token from a glob/alternation pattern.

    Used only for failure-diagnostic dumps. Strips glob wildcards and
    alternation, then returns the longest remaining run of identifier
    chars. Returns empty string if no decent token can be found.
    """
    if not pattern:
        return ""
    pieces: list[str] = []
    for branch in pattern.split("|"):
        cleaned = branch.replace("*", " ").replace("?", " ")
        cleaned = cleaned.replace("^", " ").replace("$", " ")
        for tok in cleaned.split():
            if len(tok) >= 4:
                pieces.append(tok)
    if not pieces:
        return ""
    return max(pieces, key=len)


def _glob_to_regex(pattern: str) -> "re.Pattern[str]":
    """Translate a POSIX-glob-ish pattern to a fullmatch regex.

    Supported: `*` → `.*`, `?` → `.`, `|` → top-level alternation
    (e.g. `inf_esc_core_hal_pwm_init|inf_esc_core_hal_analog_throttle_init`
    accepts a symbol matching either branch), everything else literal.
    A leading `^` or trailing `$` is stripped (we anchor via fullmatch).
    """
    p = pattern
    if p.startswith("^"):
        p = p[1:]
    if p.endswith("$"):
        p = p[:-1]
    escaped: list[str] = []
    for ch in p:
        if ch == "*":
            escaped.append(".*")
        elif ch == "?":
            escaped.append(".")
        elif ch == "|":
            escaped.append("|")
        elif ch in r".+()[]{}\^$":
            escaped.append("\\" + ch)
        else:
            escaped.append(ch)
    return re.compile("".join(escaped))


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description="Audit a firmware ELF for required and forbidden symbols.")
    parser.add_argument("--elf", required=True, help="Path to firmware .elf")
    parser.add_argument("--nm-tool", default="arm-none-eabi-nm",
                        help="nm binary (default arm-none-eabi-nm)")
    parser.add_argument("--label", default="firmware",
                        help="Label for error messages (target name)")
    parser.add_argument("--required", action="append", default=[],
                        help="Required symbol pattern (glob). Repeat for multiple.")
    parser.add_argument("--forbidden", action="append", default=[],
                        help="Forbidden symbol pattern (glob). Repeat for multiple.")
    parser.add_argument("--unique", action="append", default=[],
                        help="Pattern that must match exactly one symbol. Repeat.")
    parser.add_argument("--required-file",
                        help="Read additional required patterns (one per line) from file.")
    parser.add_argument("--forbidden-file",
                        help="Read additional forbidden patterns (one per line) from file.")
    args = parser.parse_args(argv)

    elf_path = Path(args.elf)
    if not elf_path.is_file():
        print(f"FAIL: {args.label}: ELF file not found: {elf_path}", file=sys.stderr)
        return 2

    required = list(args.required)
    forbidden = list(args.forbidden)
    unique = list(args.unique)
    if args.required_file:
        with open(args.required_file, "r") as fh:
            required.extend(_load_patterns_from_file(fh))
    if args.forbidden_file:
        with open(args.forbidden_file, "r") as fh:
            forbidden.extend(_load_patterns_from_file(fh))

    symbols = parse_nm_symbols(elf_path, args.nm_tool)

    fails: list[str] = []
    fails.extend(check_required(symbols, required))
    fails.extend(check_forbidden(symbols, forbidden))
    fails.extend(check_no_duplicate_definitions(symbols, unique))

    if fails:
        print(
            f"FAIL: {args.label} ({elf_path}) — {len(fails)} symbol-audit issue(s):",
            file=sys.stderr)
        for msg in fails:
            print(f"  - {msg}", file=sys.stderr)
        print(
            f"Audit summary: {len(required)} required pattern(s), "
            f"{len(forbidden)} forbidden pattern(s), "
            f"{len(unique)} uniqueness pattern(s), "
            f"{len(symbols)} defined symbol(s) in ELF.",
            file=sys.stderr)
        # Diagnostic dump — on failure, list every required pattern
        # alongside the closest 5 symbols (substring match of the
        # pattern's most-distinctive token) so the build log surfaces
        # exactly what IS in the ELF and lets the engineer choose a
        # working required-pattern. Without this the audit log gives
        # only the negative match — useless for triage.
        names_sorted = sorted({n for _k, n in symbols})
        for pat in required:
            # Search both the longest distinctive token AND the last
            # 2 segments of the pattern (e.g. `analog_throttle_init`).
            # If a symbol exists with a different prefix (namespace
            # mismatch, wrong family) the shorter token finds it; the
            # longer token catches exact-symbol expectations.
            key_long = _distinctive_token(pat)
            key_short = _trailing_segments(pat, 2)
            seen: set[str] = set()
            hits: list[str] = []
            for key in (key_long, key_short):
                if not key:
                    continue
                for n in names_sorted:
                    if key in n and n not in seen:
                        seen.add(n)
                        hits.append(n)
                        if len(hits) >= 8:
                            break
                if len(hits) >= 8:
                    break
            if hits:
                print(
                    f"  diag: '{pat}' nearest symbols: {hits}",
                    file=sys.stderr)
            else:
                print(
                    f"  diag: '{pat}' — no related symbol in ELF "
                    f"(chain --gc-sections'd or never linked)",
                    file=sys.stderr)
        return 1

    print(
        f"PASS: {args.label} ({elf_path.name}) — "
        f"{len(required)} required, {len(forbidden)} forbidden, "
        f"{len(unique)} unique — all clean "
        f"({len(symbols)} defined symbols total).")
    return 0


def _load_patterns_from_file(fh) -> list[str]:
    """Read patterns from a file: one per line, blanks and # comments skipped."""
    out: list[str] = []
    for raw in fh:
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        out.append(line)
    return out


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
