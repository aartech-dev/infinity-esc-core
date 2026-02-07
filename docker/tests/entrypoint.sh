#!/usr/bin/env bash
# [placeholder-version: entrypoint.sh v2]
# All comments are in English.

set -euo pipefail
umask 022
trap 'on_error $LINENO' ERR

: "${SOURCE_MODE:=clone}"
: "${REPO_URL:=https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
: "${OUTPUT_DIR:=/output}"
: "${BUILD_TYPE:=Release}"
: "${CMAKE_GENERATOR:=Ninja}"
: "${EXTRA_CMAKE_ARGS:=}"
: "${EXTRA_CMAKE_ARGS_FILE:=}"
: "${CTEST_ARGS:=--output-on-failure}"
: "${TESTSTATUSFILE:=teststatus.json}"

: "${GIT_FETCH_MODE:=archive}"
: "${GIT_REF_TYPE:=branch}"
: "${GIT_REF:=latest}"
: "${GIT_TAG_GLOB:=v*}"
: "${GIT_DEPTH:=1}"
: "${REPOS:=}"
: "${REPO_SPEC_FILE:=}"

: "${NICE_LEVEL:=0}"
: "${IONICE_CLASS:=2}"
: "${IONICE_PRIORITY:=0}"

LOG_FILE="/tmp/test.log"
log(){ printf '%s\n' "$*" | tee -a "$LOG_FILE" >&2; }
detect_jobs(){ nproc 2>/dev/null || echo 1; }

write_status(){
  local status="$1"
  local exit_code="$2"
  local line_no="$3"
  local stage="$4"
  local utc_now
  utc_now="$(date -u +"%Y-%m-%dT%H:%M:%SZ")"

  TEST_STATUS="$status" \
  TEST_EXIT_CODE="$exit_code" \
  TEST_ERROR_LINE="$line_no" \
  TEST_STAGE="$stage" \
  TESTSTATUSFILE="$TESTSTATUSFILE" \
  UTC_NOW="$utc_now" \
  python3 - <<'PY' > "${OUTPUT_DIR}/${TESTSTATUSFILE}"
import json
import os

data = {
    "format": "inf_esc_core_test_status_v1",
    "timestamp_utc": os.environ.get("UTC_NOW", ""),
    "status": os.environ.get("TEST_STATUS", ""),
    "exit_code": int(os.environ.get("TEST_EXIT_CODE", "0") or "0"),
    "error_line": int(os.environ.get("TEST_ERROR_LINE", "0") or "0"),
    "stage": os.environ.get("TEST_STAGE", ""),
    "log_file": "test.log",
}

json.dump(data, fp=os.sys.stdout, indent=2, sort_keys=False)
PY
}

write_log_file(){
  if [[ -f "$LOG_FILE" ]]; then
    cp -f "$LOG_FILE" "${OUTPUT_DIR}/test.log"
  fi
}

on_error(){
  local line_no="$1"
  write_log_file
  write_status "error" "99" "$line_no" "$TEST_STAGE"
  echo "[entrypoint] failed at line $line_no" | tee -a "$LOG_FILE" >&2
  exit 99
}

load_extra_args(){
  local -a args=()

  if [[ -n "$EXTRA_CMAKE_ARGS_FILE" ]]; then
    [[ -f "$EXTRA_CMAKE_ARGS_FILE" ]] || {
      log "[entrypoint] EXTRA_CMAKE_ARGS_FILE not found: $EXTRA_CMAKE_ARGS_FILE"
      exit 95
    }
    while IFS= read -r line || [[ -n "$line" ]]; do
      line="${line%$'\r'}"
      [[ -z "$line" ]] && continue
      [[ "$line" =~ ^[[:space:]]*# ]] && continue
      args+=("$line")
    done < "$EXTRA_CMAKE_ARGS_FILE"
  fi

  if [[ -n "$EXTRA_CMAKE_ARGS" ]]; then
    read -r -a extra_inline <<< "$EXTRA_CMAKE_ARGS"
    args+=("${extra_inline[@]}")
  fi

  echo "${args[@]}"
}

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

resolve_ref(){
  case "$GIT_REF_TYPE" in
    branch) if [[ "$GIT_REF" == "latest" ]]; then ensure_git; git ls-remote --symref "$REPO_URL" HEAD 2>/dev/null | awk '/^ref:/ {print $2}' | awk -F/ '{print $NF}'; else echo "$GIT_REF"; fi;;
    tag)    if [[ "$GIT_REF" == "latest" ]]; then ensure_git; git ls-remote --tags --refs "$REPO_URL" "$GIT_TAG_GLOB" 2>/dev/null | awk '{print $2}' | awk -F/ '{print $NF}' | sort -V | tail -n1; else echo "$GIT_REF"; fi;;
    sha)    echo "$GIT_REF";;
    *)      echo "main";;
  esac
}

fetch_git_repo(){
  local src="$1"
  local dest="$2"
  local tmp_dir
  tmp_dir="$(mktemp -d)"
  local ref
  ref="$(resolve_ref)"

  if [[ "$GIT_FETCH_MODE" == "archive" ]]; then
    ensure_curl
    local_base="${src%.git}"; repo_name="$(basename "$local_base")"
    url="${local_base}/-/archive/${ref}/${repo_name}-${ref}.tar.gz"
    log "[entrypoint] fetching archive: $url"
    curl -fSL "$url" -o "${tmp_dir}/src.tgz"
    tar -xzf "${tmp_dir}/src.tgz" -C "$tmp_dir" --strip-components=1
  else
    ensure_git
    case "$GIT_REF_TYPE" in
      branch|tag) git clone --depth "$GIT_DEPTH" --branch "$ref" "$src" "$tmp_dir" ;;
      sha)        git clone --depth 1 "$src" "$tmp_dir" && git -C "$tmp_dir" fetch --depth 1 origin "$ref" && git -C "$tmp_dir" checkout -f "$ref" ;;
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

rm -rf /work/src /work/build 2>/dev/null || true
mkdir -p /work/src /work/build "$OUTPUT_DIR"

if fetch_multi_repos; then
  SOURCE_MODE="multi"
else
case "$SOURCE_MODE" in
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
    ensure_pkg(){
      local bin="$1" pkg="$2"
      command -v "$bin" >/dev/null 2>&1 || {
        log "[deps] installing $pkg (for $bin)"
        apt-get update -y >/dev/null
        DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "$pkg" ca-certificates >/dev/null
        rm -rf /var/lib/apt/lists/*
      }
    }
    ensure_git(){ ensure_pkg git git; }
    ensure_curl(){ ensure_pkg curl curl; }
    REF="$(resolve_ref)"; [[ -n "$REF" ]] || { log "[entrypoint] failed to resolve ref"; exit 98; }
    if [[ "$GIT_FETCH_MODE" == "archive" ]]; then
      ensure_curl
      local_base="${REPO_URL%.git}"; repo_name="$(basename "$local_base")"
      url="${local_base}/-/archive/${REF}/${repo_name}-${REF}.tar.gz"
      log "[entrypoint] fetching archive: $url"
      curl -fSL "$url" -o /tmp/src.tgz
      tar -xzf /tmp/src.tgz -C /work/src --strip-components=1
      rm -f /tmp/src.tgz
    else
      ensure_git
      case "$GIT_REF_TYPE" in
        branch|tag) git clone --depth "$GIT_DEPTH" --branch "$REF" "$REPO_URL" /work/src ;;
        sha)        git clone --depth 1 "$REPO_URL" /work/src && git -C /work/src fetch --depth 1 origin "$REF" && git -C /work/src checkout -f "$REF" ;;
      esac
    fi
    ;;
esac
fi

if command -v sed >/dev/null 2>&1; then
  find /work/src -type f \( -name "CMakeLists.txt" -o -name "*.cmake" -o -name "*.sh" \) -exec sed -i 's/\r$//' {} +
fi

export LC_ALL=C TZ=UTC
BUILD_JOBS="$(detect_jobs)"
export CMAKE_BUILD_PARALLEL_LEVEL="$BUILD_JOBS" MAKEFLAGS="-j$BUILD_JOBS"

log "[entrypoint] jobs=$BUILD_JOBS"
log "[entrypoint] generator=$CMAKE_GENERATOR type=$BUILD_TYPE"

NICE_PREFIX=(nice "-n" "$NICE_LEVEL")
if command -v ionice >/dev/null 2>&1; then IONICE_PREFIX=(ionice "-c" "$IONICE_CLASS" "-n" "$IONICE_PRIORITY"); else IONICE_PREFIX=(); fi

EXTRA_ARGS_STR="$(load_extra_args)"
read -r -a EXTRA_ARGS_ARR <<< "$EXTRA_ARGS_STR"

TEST_STAGE="configure"
"${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" \
cmake -S /work/src -B /work/build -G "$CMAKE_GENERATOR" \
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  -DINFINITY_BUILD_MCU=OFF \
  -DINFINITY_BUILD_HOST_TESTS=ON \
  "${EXTRA_ARGS_ARR[@]}"

TEST_STAGE="build"
"${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" \
cmake --build /work/build -j "$BUILD_JOBS"

TEST_STAGE="test"
ctest --test-dir /work/build ${CTEST_ARGS}

TEST_STAGE="finalize"
write_log_file
write_status "ok" "0" "0" "$TEST_STAGE"
TEST_STAGE="done"
