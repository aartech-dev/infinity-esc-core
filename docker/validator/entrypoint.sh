#!/usr/bin/env bash
# [placeholder-version: entrypoint.sh v1]
# All comments are in English.

set -euo pipefail

: "${SOURCE_MODE:=clone}"
: "${SOURCE_SUBDIR:=}"
: "${REPO_URL:=https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
: "${OUTPUT_DIR:=/output}"
: "${REQUEST_DIR:=/mnt/request}"
: "${REQUEST_FILE:=}"
: "${REQUEST_GLOB:=requests/*.json}"
: "${VALIDATOR_CONTRACT_FILE:=}"
: "${VALIDATION_MODE:=artifact_inspect}"
: "${VALIDATION_ARTIFACT_PATH:=}"
: "${VALIDATION_ARTIFACT_MANIFEST:=}"
: "${VALIDATION_EXPECT_ARTIFACTS:=}"
: "${VALIDATION_BUILD_REQUEST_FILE:=}"
: "${BUILD_TYPE:=Release}"
: "${CMAKE_GENERATOR:=Ninja}"
: "${CMAKE_TOOLCHAIN_FILE:=}"
: "${EXTRA_CMAKE_ARGS:=}"
: "${EXTRA_CMAKE_ARGS_FILE:=}"
: "${TARGETS:=all}"
: "${INFINITY_BUILD_MCU:=OFF}"
: "${INFINITY_BUILD_EXAMPLES:=OFF}"
: "${INFINITY_ENABLE_TESTS:=OFF}"
: "${EMIT_DEBUG_ARTIFACTS:=OFF}"
: "${FW_OUTPUT_NAME:=firmware.bin}"
: "${OUTPUT_FILES_MODE:=full}"

: "${GIT_FETCH_MODE:=archive}"
: "${GIT_REF_TYPE:=branch}"
: "${GIT_REF:=latest}"
: "${GIT_TAG_GLOB:=v*}"
: "${GIT_DEPTH:=1}"
: "${REPOS:=}"
: "${REPO_SPEC_FILE:=}"

LOG_FILE="/tmp/validation.log"

log(){
  printf '%s\n' "$*" | tee -a "$LOG_FILE" >&2
}

detect_jobs(){
  nproc 2>/dev/null || echo 1
}

ensure_pkg(){
  local bin="$1"
  local pkg="$2"
  command -v "$bin" >/dev/null 2>&1 && return 0
  log "[deps] installing $pkg (for $bin)"
  apt-get update -y >/dev/null
  DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "$pkg" ca-certificates >/dev/null
  rm -rf /var/lib/apt/lists/*
}

ensure_git(){ ensure_pkg git git; }
ensure_curl(){ ensure_pkg curl curl; }

load_repo_specs(){
  local -a lines=()

  if [[ -n "$REPO_SPEC_FILE" ]]; then
    [[ -f "$REPO_SPEC_FILE" ]] || {
      log "[entrypoint] REPO_SPEC_FILE not found: $REPO_SPEC_FILE"
      exit 94
    }
    while IFS= read -r line || [[ -n "$line" ]]; do
      line="${line%$'\r'}"
      [[ -z "$line" ]] && continue
      [[ "$line" =~ ^[[:space:]]*# ]] && continue
      lines+=("$line")
    done < "$REPO_SPEC_FILE"
  fi

  if [[ -n "$REPOS" ]]; then
    while IFS= read -r line || [[ -n "$line" ]]; do
      line="${line%$'\r'}"
      [[ -z "$line" ]] && continue
      [[ "$line" =~ ^[[:space:]]*# ]] && continue
      lines+=("$line")
    done <<< "$REPOS"
  fi

  echo "${lines[@]}"
}

request_uses_sources(){
  python3 - <<'PY'
import glob
import json
import os
import sys
from pathlib import Path

request_file = os.environ.get("REQUEST_FILE", "").strip()
paths: list[Path] = []
if request_file:
    paths = [Path(request_file)]
else:
    request_dir = Path(os.environ.get("REQUEST_DIR", "/mnt/request"))
    request_glob = os.environ.get("REQUEST_GLOB", "requests/*.json")
    if request_dir.is_dir():
        paths = [Path(raw) for raw in sorted(glob.glob(str(request_dir / request_glob), recursive=True))]

for path in paths:
    if not path.is_file():
        continue
    try:
        with path.open("r", encoding="utf-8") as handle:
            data = json.load(handle)
    except Exception:
        continue
    if isinstance(data, dict) and isinstance(data.get("sources"), list) and data["sources"]:
        sys.exit(0)
sys.exit(1)
PY
}

resolve_ref(){
  case "$GIT_REF_TYPE" in
    branch)
      if [[ "$GIT_REF" == "latest" ]]; then
        ensure_git
        git ls-remote --symref "$REPO_URL" HEAD 2>/dev/null | awk '/^ref:/ {print $2}' | awk -F/ '{print $NF}'
      else
        echo "$GIT_REF"
      fi
      ;;
    tag)
      if [[ "$GIT_REF" == "latest" ]]; then
        ensure_git
        git ls-remote --tags --refs "$REPO_URL" "$GIT_TAG_GLOB" 2>/dev/null | awk '{print $2}' | awk -F/ '{print $NF}' | sort -V | tail -n1
      else
        echo "$GIT_REF"
      fi
      ;;
    sha)
      echo "$GIT_REF"
      ;;
    *)
      echo "main"
      ;;
  esac
}

fetch_git_repo(){
  local src="$1"
  local dest="$2"
  local tmp_dir
  local ref
  local local_base
  local repo_name
  local url

  tmp_dir="$(mktemp -d)"
  ref="$(resolve_ref)"

  if [[ "$GIT_FETCH_MODE" == "archive" ]]; then
    ensure_curl
    local_base="${src%.git}"
    repo_name="$(basename "$local_base")"
    url="${local_base}/-/archive/${ref}/${repo_name}-${ref}.tar.gz"
    log "[entrypoint] fetching archive: $url"
    curl -fSL "$url" -o "${tmp_dir}/src.tgz"
    tar -xzf "${tmp_dir}/src.tgz" -C "$tmp_dir" --strip-components=1
  else
    ensure_git
    case "$GIT_REF_TYPE" in
      branch|tag)
        git clone --depth "$GIT_DEPTH" --branch "$ref" "$src" "$tmp_dir"
        ;;
      sha)
        git clone --depth 1 "$src" "$tmp_dir"
        git -C "$tmp_dir" fetch --depth 1 origin "$ref"
        git -C "$tmp_dir" checkout -f "$ref"
        ;;
    esac
  fi

  mkdir -p "$dest"
  rsync -a "$tmp_dir"/ "$dest"/
  rm -rf "$tmp_dir"
}

fetch_local_repo(){
  local src="$1"
  local dest="$2"

  if [[ ! -d "$src" ]]; then
    log "[entrypoint] local repo not found: $src"
    exit 93
  fi

  mkdir -p "$dest"
  rsync -a "$src"/ "$dest"/
}

fetch_multi_repos(){
  local -a specs
  IFS=' ' read -r -a specs <<< "$(load_repo_specs)"

  if [[ "${#specs[@]}" -eq 0 ]]; then
    return 1
  fi

  for spec in "${specs[@]}"; do
    IFS='|' read -r src dest <<< "$spec"
    if [[ -z "$src" || -z "$dest" ]]; then
      log "[entrypoint] invalid repo spec: $spec"
      exit 92
    fi

    if [[ "$src" =~ ^https?:// || "$src" =~ \.git$ || "$src" =~ ^git@ ]]; then
      fetch_git_repo "$src" "$dest"
    else
      fetch_local_repo "$src" "$dest"
    fi
  done

  return 0
}

rm -rf /work/src /work/build /work/run 2>/dev/null || true
mkdir -p /work/src /work/build /work/run "$OUTPUT_DIR"

if request_uses_sources; then
  SOURCE_MODE="request"
fi

if fetch_multi_repos; then
  SOURCE_MODE="multi"
else
  case "$SOURCE_MODE" in
    request)
      log "[entrypoint] request-provided sources detected; skipping base source fetch"
      ;;
    mount)
      [[ -d /work/src ]] || { log "[entrypoint] missing mounted /work/src"; exit 97; }
      log "[entrypoint] using mounted /work/src"
      ;;
    local)
      [[ -d /mnt/local ]] || { log "[entrypoint] SOURCE_MODE=local but /mnt/local missing"; exit 96; }
      ( cd /mnt/local && tar -cf - . ) | ( cd /work/src && tar -xf - )
      log "[entrypoint] copied /mnt/local -> /work/src"
      ;;
    clone|*)
      REF="$(resolve_ref)"
      [[ -n "$REF" ]] || { log "[entrypoint] failed to resolve ref"; exit 98; }
      if [[ "$GIT_FETCH_MODE" == "archive" ]]; then
        ensure_curl
        local_base="${REPO_URL%.git}"
        repo_name="$(basename "$local_base")"
        url="${local_base}/-/archive/${REF}/${repo_name}-${REF}.tar.gz"
        log "[entrypoint] fetching archive: $url"
        curl -fSL "$url" -o /tmp/src.tgz
        tar -xzf /tmp/src.tgz -C /work/src --strip-components=1
        rm -f /tmp/src.tgz
      else
        ensure_git
        case "$GIT_REF_TYPE" in
          branch|tag)
            git clone --depth "$GIT_DEPTH" --branch "$REF" "$REPO_URL" /work/src
            ;;
          sha)
            git clone --depth 1 "$REPO_URL" /work/src
            git -C /work/src fetch --depth 1 origin "$REF"
            git -C /work/src checkout -f "$REF"
            ;;
        esac
      fi
      ;;
  esac
fi

if command -v sed >/dev/null 2>&1; then
  find /work/src -type f \( -name "CMakeLists.txt" -o -name "*.cmake" -o -name "*.sh" -o -name "*.py" -o -name "*.json" -o -name "*.md" \) -exec sed -i 's/\r$//' {} +
fi

export LC_ALL=C TZ=UTC
BUILD_JOBS="$(detect_jobs)"
export CMAKE_BUILD_PARALLEL_LEVEL="$BUILD_JOBS"
export MAKEFLAGS="-j$BUILD_JOBS"

SOURCE_ROOT="/work/src"
if [[ -n "$SOURCE_SUBDIR" ]]; then
  SOURCE_ROOT="/work/src/${SOURCE_SUBDIR}"
fi

[[ -d "$SOURCE_ROOT" ]] || {
  log "[entrypoint] source root not found: $SOURCE_ROOT"
  exit 91
}

touch "$OUTPUT_DIR/.wtest" && rm -f "$OUTPUT_DIR/.wtest" || {
  log "[entrypoint] OUTPUT_DIR not writable: $OUTPUT_DIR"
  exit 90
}

log "[entrypoint] jobs=$BUILD_JOBS"
log "[entrypoint] source_mode=$SOURCE_MODE"
log "[entrypoint] source_root=$SOURCE_ROOT"
log "[entrypoint] request_dir=$REQUEST_DIR request_file=${REQUEST_FILE:-<auto>} request_glob=$REQUEST_GLOB"

export SOURCE_ROOT
export WORKSPACE_ROOT="/work/src"
export OUTPUT_DIR
export REQUEST_DIR
export REQUEST_FILE
export REQUEST_GLOB
export VALIDATOR_CONTRACT_FILE
export VALIDATION_MODE
export VALIDATION_ARTIFACT_PATH
export VALIDATION_ARTIFACT_MANIFEST
export VALIDATION_EXPECT_ARTIFACTS
export VALIDATION_BUILD_REQUEST_FILE
export BUILD_JOBS
export BUILD_TYPE
export CMAKE_GENERATOR
export CMAKE_TOOLCHAIN_FILE
export EXTRA_CMAKE_ARGS
export EXTRA_CMAKE_ARGS_FILE
export TARGETS
export INFINITY_BUILD_MCU
export INFINITY_BUILD_EXAMPLES
export INFINITY_ENABLE_TESTS
export EMIT_DEBUG_ARTIFACTS
export FW_OUTPUT_NAME
export OUTPUT_FILES_MODE

python3 /usr/local/bin/validator_driver.py

log "[entrypoint] done -> results at ${OUTPUT_DIR}"
