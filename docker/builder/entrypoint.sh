#!/usr/bin/env bash
# [placeholder-version: entrypoint.sh v9]
# All comments are in English.

set -euo pipefail
umask 022
trap 'on_error $LINENO' ERR

: "${SOURCE_MODE:=clone}"
: "${REPO_URL:=https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
: "${OUTPUT_DIR:=/output}"
: "${BUILD_TYPE:=Release}"
: "${CMAKE_GENERATOR:=Ninja}"
: "${TARGETS:=all}"
: "${BOARDS:=auto}"
: "${CMAKE_TOOLCHAIN_FILE:=/usr/local/share/cmake/toolchains/arm-none-eabi-gcc.cmake}"
: "${EXTRA_CMAKE_ARGS:=}"
: "${EXTRA_CMAKE_ARGS_FILE:=}"
: "${INFINITY_BUILD_EXAMPLES:=ON}"
: "${OUTPUT_TARGET:=local}"
: "${OUTPUT_ARCHIVE_MODE:=auto}"
: "${OUTPUT_ARCHIVE_FORMAT:=tgz}"
: "${OUTPUT_UPLOAD_COMMAND:=}"
: "${OUTPUT_FILES_MODE:=firmware_only}"
: "${FW_OUTPUT_NAME:=firmware.bin}"
: "${EMIT_BUILD_INFO:=auto}"
: "${MANIFEST_PROJECT:=inf_esc_core}"
: "${MANIFEST_VERSION:=}"
: "${MANIFEST_COMPILER:=}"
: "${MANIFEST_PACKAGES:=}"
: "${MANIFEST_COMMIT:=}"
: "${BUILD_STATUS_FILE:=build_status.json}"
: "${BUILD_STAGE:=init}"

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

LOG_FILE="/tmp/build.log"
log(){ printf '%s\n' "$*" | tee -a "$LOG_FILE" >&2; }
detect_jobs(){ nproc 2>/dev/null || echo 1; }

copy_artifacts(){
  local from="$1" to="$2"
  mkdir -p "$to"
  local src_dir="${from}/examples/firmware"
  local fw="${src_dir}/firmware.bin"

  if [[ -f "$fw" ]]; then
    cp -f "$fw" "${to}/${FW_OUTPUT_NAME}"
  fi

  if [[ "$OUTPUT_FILES_MODE" == "full" ]]; then
    if [[ -d "$src_dir" ]]; then
      find "$src_dir" -maxdepth 1 -type f -exec cp -f {} "$to/" \;
      if [[ "$FW_OUTPUT_NAME" != "firmware.bin" && -f "${to}/firmware.bin" ]]; then
        mv -f "${to}/firmware.bin" "${to}/${FW_OUTPUT_NAME}"
      fi
    fi
    if [[ -f "${from}/CMakeCache.txt" ]]; then
      cp -f "${from}/CMakeCache.txt" "${to}/CMakeCache.txt"
    fi
  fi
}

write_build_info(){
  local out_dir="$1"
  local board_id="$2"
  local board_family="$3"
  local board_token="$4"
  local extra_args_joined="$5"
  local compiler_str="$6"
  local git_sha=""
  local git_desc=""
  local utc_now
  utc_now="$(date -u +"%Y-%m-%dT%H:%M:%SZ")"

  if command -v git >/dev/null 2>&1 && [[ -d /work/src/.git ]]; then
    git_sha="$(git -C /work/src rev-parse HEAD 2>/dev/null || true)"
    git_desc="$(git -C /work/src describe --tags --always 2>/dev/null || true)"
  fi

  EXTRA_ARGS_JOINED="$extra_args_joined" \
  BOARD_ID="$board_id" \
  BOARD_FAMILY="$board_family" \
  BOARD_TOKEN="$board_token" \
  BUILD_TYPE="$BUILD_TYPE" \
  CMAKE_GENERATOR="$CMAKE_GENERATOR" \
  CMAKE_TOOLCHAIN_FILE="$CMAKE_TOOLCHAIN_FILE" \
  FW_OUTPUT_NAME="$FW_OUTPUT_NAME" \
  OUTPUT_FILES_MODE="$OUTPUT_FILES_MODE" \
  SOURCE_MODE="$SOURCE_MODE" \
  REPO_URL="$REPO_URL" \
  GIT_REF_TYPE="$GIT_REF_TYPE" \
  GIT_REF="$GIT_REF" \
  GIT_SHA="$git_sha" \
  GIT_DESC="$git_desc" \
  UTC_NOW="$utc_now" \
  COMPILER_STR="$compiler_str" \
  python3 - <<'PY' > "${out_dir}/build_info.json"
import json
import os

def lines(name):
    raw = os.environ.get(name, "")
    return [line for line in raw.splitlines() if line]

data = {
    "format": "inf_esc_core_build_info_v1",
    "timestamp_utc": os.environ.get("UTC_NOW", ""),
    "board": {
        "id": os.environ.get("BOARD_ID", ""),
        "family": os.environ.get("BOARD_FAMILY", ""),
        "token": os.environ.get("BOARD_TOKEN", ""),
    },
    "build": {
        "type": os.environ.get("BUILD_TYPE", ""),
        "cmake_generator": os.environ.get("CMAKE_GENERATOR", ""),
        "toolchain_file": os.environ.get("CMAKE_TOOLCHAIN_FILE", ""),
        "compiler": os.environ.get("COMPILER_STR", ""),
        "extra_args": lines("EXTRA_ARGS_JOINED"),
        "output_files_mode": os.environ.get("OUTPUT_FILES_MODE", ""),
        "firmware_name": os.environ.get("FW_OUTPUT_NAME", ""),
    },
    "source": {
        "mode": os.environ.get("SOURCE_MODE", ""),
        "repo_url": os.environ.get("REPO_URL", ""),
        "git_ref_type": os.environ.get("GIT_REF_TYPE", ""),
        "git_ref": os.environ.get("GIT_REF", ""),
        "git_sha": os.environ.get("GIT_SHA", ""),
        "git_desc": os.environ.get("GIT_DESC", ""),
    },
    "artifacts": {
        "firmware": os.environ.get("FW_OUTPUT_NAME", ""),
        "manifest": "manifest.json",
        "build_info": "build_info.json",
    },
}

json.dump(data, fp=os.sys.stdout, indent=2, sort_keys=False)
PY
}

write_manifest(){
  local out_dir="$1"
  local board_id="$2"
  local utc_now
  utc_now="$(date -u +"%Y-%m-%dT%H:%M:%SZ")"

  local commit_val=""
  local compiler_val=""
  local compiler_str_local=""
  local git_sha=""

  if command -v git >/dev/null 2>&1 && [[ -d /work/src/.git ]]; then
    git_sha="$(git -C /work/src rev-parse HEAD 2>/dev/null || true)"
  fi

  if [[ -n "$MANIFEST_COMMIT" ]]; then
    commit_val="$MANIFEST_COMMIT"
  elif [[ -n "$git_sha" ]]; then
    commit_val="$git_sha"
  fi

  if [[ -n "$MANIFEST_COMPILER" ]]; then
    compiler_val="$MANIFEST_COMPILER"
  else
    compiler_str_local="$(arm-none-eabi-gcc --version 2>/dev/null | head -n 1 || true)"
    compiler_val="$compiler_str_local"
  fi

  MANIFEST_PROJECT="$MANIFEST_PROJECT" \
  MANIFEST_VERSION="$MANIFEST_VERSION" \
  MANIFEST_COMPILER="$compiler_val" \
  MANIFEST_PACKAGES="$MANIFEST_PACKAGES" \
  MANIFEST_COMMIT="$commit_val" \
  BOARD_ID="$board_id" UTC_NOW="$utc_now" BUILD_TYPE="$BUILD_TYPE" \
  FW_OUTPUT_NAME="$FW_OUTPUT_NAME" \
  python3 - <<'PY' > "${out_dir}/manifest.json"
import json
import os

def packages_list(raw):
    if not raw:
        return []
    out = []
    for item in raw.split(","):
        s = item.strip()
        if s:
            out.append(s)
    return out

data = {
    "project": os.environ.get("MANIFEST_PROJECT", ""),
    "version": os.environ.get("MANIFEST_VERSION", ""),
    "compiler": os.environ.get("MANIFEST_COMPILER", ""),
    "build_type": os.environ.get("BUILD_TYPE", ""),
    "commit": os.environ.get("MANIFEST_COMMIT", ""),
    "packages": packages_list(os.environ.get("MANIFEST_PACKAGES", "")),
}

json.dump(data, fp=os.sys.stdout, indent=2, sort_keys=False)
PY
}

maybe_archive(){
  local out_dir="$1"
  local board_id="$2"
  local archive_format="$OUTPUT_ARCHIVE_FORMAT"
  local archive_mode="$OUTPUT_ARCHIVE_MODE"
  local archive_path=""

  if [[ "$OUTPUT_TARGET" == "local" ]]; then
    return 0
  fi

  mapfile -t files < <(find "$out_dir" -maxdepth 1 -type f)
  local file_count="${#files[@]}"

  if [[ "$archive_mode" == "never" ]]; then
    return 0
  fi

  if [[ "$archive_mode" == "auto" && "$file_count" -le 1 ]]; then
    return 0
  fi

  if [[ "$archive_format" == "zip" ]]; then
    archive_path="/tmp/${board_id}.zip"
    (cd "$out_dir" && zip -q -r "$archive_path" .)
  elif [[ "$archive_format" == "tgz" ]]; then
    archive_path="/tmp/${board_id}.tgz"
    (cd "$out_dir" && tar -czf "$archive_path" .)
  else
    archive_path="/tmp/${board_id}.tar.gz"
    (cd "$out_dir" && tar -czf "$archive_path" .)
  fi

  mv -f "$archive_path" "${out_dir}/"
  export OUTPUT_ARCHIVE_PATH="${out_dir}/$(basename "$archive_path")"
}

run_upload_command(){
  if [[ -z "$OUTPUT_UPLOAD_COMMAND" ]]; then
    return 0
  fi
  log "[upload] running custom upload command"
  bash -c "$OUTPUT_UPLOAD_COMMAND"
}

write_status(){
  local out_dir="$1"
  local board_id="$2"
  local status="$3"
  local exit_code="$4"
  local line_no="$5"
  local stage="$6"
  local utc_now
  utc_now="$(date -u +"%Y-%m-%dT%H:%M:%SZ")"

  BOARD_ID="$board_id" \
  BUILD_STATUS="$status" \
  BUILD_EXIT_CODE="$exit_code" \
  BUILD_ERROR_LINE="$line_no" \
  BUILD_STAGE="$stage" \
  BUILD_STATUS_FILE="$BUILD_STATUS_FILE" \
  UTC_NOW="$utc_now" \
  python3 - <<'PY' > "${out_dir}/${BUILD_STATUS_FILE}"
import json
import os

data = {
    "format": "inf_esc_core_build_status_v1",
    "timestamp_utc": os.environ.get("UTC_NOW", ""),
    "board_id": os.environ.get("BOARD_ID", ""),
    "status": os.environ.get("BUILD_STATUS", ""),
    "exit_code": int(os.environ.get("BUILD_EXIT_CODE", "0") or "0"),
    "error_line": int(os.environ.get("BUILD_ERROR_LINE", "0") or "0"),
    "stage": os.environ.get("BUILD_STAGE", ""),
    "log_file": "build.log",
}

json.dump(data, fp=os.sys.stdout, indent=2, sort_keys=False)
PY
}

write_log_file(){
  local out_dir="$1"
  if [[ -f "$LOG_FILE" ]]; then
    cp -f "$LOG_FILE" "${out_dir}/build.log"
  fi
}

on_error(){
  local line_no="$1"
  local out_dir="${OUTPUT_BOARD_DIR:-$OUTPUT_DIR}"
  local board_id="${OUTPUT_BOARD_ID:-unknown}"
  write_log_file "$out_dir"
  write_status "$out_dir" "$board_id" "error" "99" "$line_no" "$BUILD_STAGE"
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
log "[entrypoint] generator=$CMAKE_GENERATOR type=$BUILD_TYPE boards=$BOARDS"

NICE_PREFIX=(nice "-n" "$NICE_LEVEL")
if command -v ionice >/dev/null 2>&1; then IONICE_PREFIX=(ionice "-c" "$IONICE_CLASS" "-n" "$IONICE_PRIORITY"); else IONICE_PREFIX=(); fi

if [[ "$BOARDS" == "auto" ]]; then
  if [[ -d /work/src/boards ]]; then
    mapfile -t BOARDS_ARR < <(
      cd /work/src/boards && \
      find . -mindepth 2 -maxdepth 2 -type d -name "v*" \
      | sed -E 's#^\./##' \
      | awk -F/ '{print "boards/"$1"/"$2}' \
      | sort -u
    )
  else
    log "[entrypoint] boards tree not found; empty matrix"; BOARDS_ARR=()
  fi
else
  IFS=',' read -r -a BOARDS_ARR <<< "$BOARDS"
fi

mkdir -p "$OUTPUT_DIR"
touch "$OUTPUT_DIR/.wtest" && rm -f "$OUTPUT_DIR/.wtest" || { log "[entrypoint] OUTPUT_DIR not writable: $OUTPUT_DIR"; exit 96; }

TARGETS="$(echo "$TARGETS" | tr ',' ' ')"

if [[ ${#BOARDS_ARR[@]} -eq 0 ]]; then
  log "[entrypoint] No board defined. Using generic profile."
  BOARDS_ARR=("generic/none")
fi

EXTRA_ARGS_STR="$(load_extra_args)"
read -r -a EXTRA_ARGS_ARR <<< "$EXTRA_ARGS_STR"

for BOARD in "${BOARDS_ARR[@]:-}"; do
  if [[ "$BOARD" == "generic/none" ]]; then
    BOARD_TOKEN="none"
    BOARD_FAMILY="generic"
    BOARD_LAST="none"
  else
    BOARD_TOKEN="$(basename "$BOARD")"
    BOARD_FAMILY="$(basename "$(dirname "$BOARD")")"
    BOARD_LAST="${BOARD_FAMILY}_${BOARD_TOKEN}"
  fi

  log "[build] board=${BOARD_LAST}"
  BUILD_DIR="/work/build/${BOARD_LAST}"
  rm -rf "$BUILD_DIR"
  mkdir -p "$BUILD_DIR"

  BUILD_STAGE="configure"
  "${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" \
  cmake -S /work/src -B "$BUILD_DIR" -G "$CMAKE_GENERATOR" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    "-DESC_BOARD=${BOARD_LAST}" \
    -DINFINITY_BUILD_MCU=ON \
    -DINFINITY_ENABLE_TESTS=OFF \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCMAKE_TOOLCHAIN_FILE="$CMAKE_TOOLCHAIN_FILE" \
    -DINFINITY_BUILD_EXAMPLES="$INFINITY_BUILD_EXAMPLES" \
    "${EXTRA_ARGS_ARR[@]}"

  BUILD_STAGE="build"
  for tgt in $TARGETS; do
    log "[build] compiling target: $tgt"
    "${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" cmake --build "$BUILD_DIR" --target "$tgt" -j "$BUILD_JOBS"
  done

  BUILD_STAGE="postbuild"
  compiler_str="$(arm-none-eabi-gcc --version 2>/dev/null | head -n 1 || true)"

  log "[build] checking binary sizes for $BOARD_LAST..."
  mapfile -t ELFS < <(find "$BUILD_DIR" -type f -name "*.elf")
  if [[ ${#ELFS[@]} -gt 0 ]]; then
    for elf in "${ELFS[@]}"; do
      log "--- Size Report: $(basename "$elf") ---"
      arm-none-eabi-size "$elf"
    done
  else
    log "[warning] no .elf files found, size check skipped"
  fi

  BUILD_STAGE="copy"
  OUT_DIR="${OUTPUT_DIR}/boards/${BOARD_FAMILY}/${BOARD_TOKEN}"
  rm -rf "${OUT_DIR}"
  mkdir -p "${OUT_DIR}"
  OUTPUT_BOARD_DIR="$OUT_DIR"
  OUTPUT_BOARD_ID="$BOARD_LAST"
  copy_artifacts "$BUILD_DIR" "$OUT_DIR"
  write_manifest "$OUT_DIR" "$BOARD_LAST"
  EXTRA_ARGS_JOINED="$(printf "%s\n" "${EXTRA_ARGS_ARR[@]}")"
  if [[ "$EMIT_BUILD_INFO" == "on" || ("$EMIT_BUILD_INFO" == "auto" && "$OUTPUT_TARGET" == "local") ]]; then
    write_build_info "$OUT_DIR" "$BOARD_LAST" "$BOARD_FAMILY" "$BOARD_TOKEN" "$EXTRA_ARGS_JOINED" "$compiler_str"
  fi
  maybe_archive "$OUT_DIR" "$BOARD_LAST"
  BUILD_STAGE="finalize"
  write_log_file "$OUT_DIR"
  write_status "$OUT_DIR" "$BOARD_LAST" "ok" "0" "0" "$BUILD_STAGE"
  export OUTPUT_BOARD_DIR="$OUT_DIR"
  export OUTPUT_BOARD_ID="$BOARD_LAST"
  run_upload_command
  BUILD_STAGE="done"
done

log "[entrypoint] done -> artifacts at ${OUTPUT_DIR}"
/usr/local/bin/postbuild-clean.sh "${OUTPUT_DIR}"
