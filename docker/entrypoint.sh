#!/usr/bin/env bash
# entrypoint.sh — Infinity ESC Core builder (clone or mount), hardened, reproducible
# All comments are in English.

set -euo pipefail

# ----- Strict defaults & traps --------------------------------------------------
umask 022
trap 'echo "[entrypoint] failed at line $LINENO"; exit 99' ERR

# ----- Basic env (may be overridden by docker env) ------------------------------
: "${SOURCE_MODE:=clone}"               # clone | mount
: "${REPO_URL:=https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
: "${OUTPUT_DIR:=/output}"
: "${BUILD_TYPE:=Release}"
: "${CMAKE_GENERATOR:=Ninja}"
: "${CMAKE_BUILD_PROFILE_VAR:=CORE_BUILD_PROFILE}"
: "${TARGETS:=all}"                     # CMake target list (space/comma separated), default 'all'
: "${BOARDS:=auto}"                     # "auto" or CSV like "boards/remora/v10,boards/remora/v12"
: "${BUILD_MODES:=standard,performance}"

# Git ref resolution env
: "${GIT_FETCH_MODE:=archive}"          # archive | git
: "${GIT_REF_TYPE:=branch}"             # branch | tag | sha
: "${GIT_REF:=latest}"                  # 'latest' or a concrete name (e.g. v1.1.0-dev, v1.2.0, <sha>)
: "${GIT_TAG_GLOB:=v*}"                 # used when GIT_REF_TYPE=tag
: "${GIT_DEPTH:=1}"                     # shallow clone depth

# Speed & reproducibility knobs
: "${NICE_LEVEL:=0}"                    # 0..19 (lower is higher priority)
: "${IONICE_CLASS:=2}"                  # 2 = best-effort, 3 = idle
: "${IONICE_PRIORITY:=0}"               # 0..7 (only for class 2)

# ----- Optional preflight (if present in image) --------------------------------
if command -v preflight.sh >/dev/null 2>&1; then
  preflight.sh
fi

# ----- Helpers -----------------------------------------------------------------
log() { printf '%s\n' "$*" >&2; }

ensure_pkg() {
  # Install a Debian package only if the associated CLI is missing
  # Usage: ensure_pkg <binary> <pkg-name>
  local bin="$1" pkg="$2"
  if ! command -v "$bin" >/dev/null 2>&1; then
    log "[deps] installing $pkg (for $bin)"
    apt-get update -y >/dev/null
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "$pkg" ca-certificates >/dev/null
    rm -rf /var/lib/apt/lists/*
  fi
}

# --- On-demand curl/git install/purge (keeps container runtime layer clean) ----
ensure_curl() { ensure_pkg curl curl; }
purge_curl() {
  if dpkg -s curl >/dev/null 2>&1; then
    log "[deps] purging temporary curl"
    apt-get purge -y curl >/dev/null || true
    apt-get autoremove -y >/dev/null || true
    rm -rf /var/lib/apt/lists/* /var/cache/apt/* 2>/dev/null || true
  fi
}

ensure_git() { ensure_pkg git git; }
purge_git() {
  if dpkg -s git >/dev/null 2>&1; then
    log "[deps] purging temporary git"
    apt-get purge -y git git-man liberror-perl >/dev/null || true
    apt-get autoremove -y >/dev/null || true
    rm -rf /var/lib/apt/lists/* /var/cache/apt/* 2>/dev/null || true
  fi
}

sanitize_name() {
  # Replace unsafe characters for filenames
  # Place '-' at the end so tr does not treat it as a range operator.
  echo "$1" | tr -c 'A-Za-z0-9._+:-' '_'
}

detect_jobs() {
  # Determine parallel job count based on CPU quota (cgroups) or nproc
  local nproc_jobs
  nproc_jobs="$(nproc 2>/dev/null || echo 1)"

  # Try cgroup v2 cpu.max first
  if [[ -f /sys/fs/cgroup/cpu.max ]]; then
    local quota period
    quota="$(cut -d' ' -f1 /sys/fs/cgroup/cpu.max)"
    period="$(cut -d' ' -f2 /sys/fs/cgroup/cpu.max)"
    if [[ "$quota" != "max" && -n "$quota" && -n "$period" && "$period" -gt 0 ]]; then
      local qjobs=$(( (quota + period - 1) / period ))
      (( qjobs > 0 )) || qjobs=1
      echo $(( qjobs < nproc_jobs ? qjobs : nproc_jobs ))
      return
    fi
  fi

  # Fallback to cgroup v1 cpu.cfs_* if present
  if [[ -f /sys/fs/cgroup/cpu/cpu.cfs_quota_us ]] && [[ -f /sys/fs/cgroup/cpu/cpu.cfs_period_us ]]; then
    local quota period
    quota="$(cat /sys/fs/cgroup/cpu/cpu.cfs_quota_us)"
    period="$(cat /sys/fs/cgroup/cpu/cpu.cfs_period_us)"
    if [[ "$quota" -gt 0 && "$period" -gt 0 ]]; then
      local qjobs=$(( (quota + period - 1) / period ))
      (( qjobs > 0 )) || qjobs=1
      echo $(( qjobs < nproc_jobs ? qjobs : nproc_jobs ))
      return
    fi
  fi

  echo "${nproc_jobs}"
}

resolve_git_ref() {
  # Resolve which remote ref to use based on GIT_REF_TYPE/GIT_REF/GIT_TAG_GLOB
  local url="$1"
  case "${GIT_REF_TYPE}" in
    branch)
      if [[ "${GIT_REF}" == "latest" ]]; then
        ensure_git
        git ls-remote --symref "${url}" HEAD 2>/dev/null \
          | awk '/^ref:/ {print $2}' | awk -F/ '{print $NF}'
      else
        echo "${GIT_REF}"
      fi
      ;;
    tag)
      if [[ "${GIT_REF}" == "latest" ]]; then
        ensure_git
        git ls-remote --tags --refs "${url}" "${GIT_TAG_GLOB}" 2>/dev/null \
          | awk '{print $2}' | awk -F/ '{print $NF}' \
          | sort -V | tail -n1
      else
        echo "${GIT_REF}"
      fi
      ;;
    sha)
      echo "${GIT_REF}"
      ;;
    *)
      echo "branch"
      ;;
  esac
}

copy_artifacts() {
  # Copy artifacts from build dir to OUTPUT_DIR with canonical naming.
  # Args: from_dir to_dir board_last mode
  local from_dir="$1" to_dir="$2" board_last="$3" mode="$4"
  local ref_type="${GIT_REF_TYPE:-branch}"
  local ref_name="${GIT_REF:-latest}"
  local ref_desc="${REF_DESC:-unknown}"

  mkdir -p "${to_dir}"
  shopt -s nullglob globstar
  local files=( "${from_dir}"/**/*.elf "${from_dir}"/**/*.bin "${from_dir}"/**/*.hex "${from_dir}"/**/*.map )
  for f in "${files[@]}"; do
    local ext="${f##*.}"
    local new="firmware_${board_last}_${mode}_${ref_type}-${ref_name}_${ref_desc}_${SHORT_SHA}.${ext}"
    new="$(sanitize_name "$new")"
    cp -f "$f" "${to_dir}/${new}"
  done
  shopt -u nullglob globstar
}

# ----- Ensure essential CLIs for chosen fetch mode ------------------------------
case "${GIT_FETCH_MODE}" in
  archive) ensure_curl ;;
  git)     ensure_git  ;;
  *)       ensure_curl ;;
esac
# 'git' is also needed by resolve_git_ref()
ensure_git

# ----- Source prepare (clone or mount) -----------------------------------------
if [[ "${SOURCE_MODE}" == "mount" ]]; then
  [[ -d /work/src ]] || { log "[entrypoint] missing mounted /work/src"; exit 97; }
  log "[entrypoint] using mounted /work/src"
else
  rm -rf /work/src && mkdir -p /work/src
  REF="$(resolve_git_ref "${REPO_URL}")"
  [[ -z "${REF}" ]] && { log "[entrypoint] failed to resolve ref"; exit 98; }

  FETCHED_WITH="archive"
  if [[ "${GIT_FETCH_MODE}" == "archive" ]]; then
    # Try provider archive first (no git required)
    base="${REPO_URL%.git}"
    repo_name="$(basename "$base")"
    archive_url="${base}/-/archive/${REF}/${repo_name}-${REF}.tar.gz"
    log "[entrypoint] fetching archive: $archive_url"
    tmp="/tmp/src.tar.gz"
    if curl -fSL "$archive_url" -o "$tmp"; then
      tar -xzf "$tmp" -C /work/src --strip-components=1
      rm -f "$tmp"
      purge_curl
    else
      log "[entrypoint] archive fetch failed; will fallback to git"
      FETCHED_WITH="git"
      purge_curl
    fi
  else
    FETCHED_WITH="git"
  fi

  if [[ "$FETCHED_WITH" == "git" ]]; then
    ensure_git
    case "${GIT_REF_TYPE}" in
      branch|tag)
        git clone --depth "${GIT_DEPTH:-1}" --branch "${REF}" "${REPO_URL}" /work/src ;;
      sha)
        git clone --depth "${GIT_DEPTH:-1}" "${REPO_URL}" /work/src
        git -C /work/src fetch --depth 1 origin "${REF}"
        git -C /work/src checkout -f "${REF}" ;;
    esac
    # Do not purge yet — we still need git to compute metadata.
  fi
fi

# ----- Derive git metadata BEFORE any purge ------------------------------------
# These are used in filenames and reproducible builds.
if command -v git >/dev/null 2>&1; then
  SHORT_SHA="$(git -C /work/src rev-parse --short HEAD 2>/dev/null || echo unknown)"
  REF_DESC="$(git -C /work/src describe --tags --always --dirty=+ 2>/dev/null || echo unknown)"
  GIT_EPOCH="$(git -C /work/src log -1 --format=%ct 2>/dev/null || echo 0)"
else
  SHORT_SHA="unknown"
  REF_DESC="unknown"
  GIT_EPOCH="0"
fi

# Now we can safely purge git if it was only installed for fetching.
if [[ "${SOURCE_MODE}" != "mount" && "${FETCHED_WITH:-}" == "git" ]]; then
  purge_git
fi

BRANCH_SANITIZED="$( (git -C /work/src rev-parse --abbrev-ref HEAD 2>/dev/null) || echo "${GIT_REF_TYPE}_${GIT_REF}")"

# ----- Reproducible build environment ------------------------------------------
export LC_ALL=C TZ=UTC
export SOURCE_DATE_EPOCH="${GIT_EPOCH}"

# Global compiler/linker reproducibility flags (applied via CMake cache lines)
REPRO_FLAGS="-ffile-prefix-map=/work/src=. -fmacro-prefix-map=/work/src=. -frandom-seed=${SHORT_SHA} -Wl,--build-id=none"

# ----- Compute parallelism & apply niceness/ionice -----------------------------
BUILD_JOBS="$(detect_jobs)"
export CMAKE_BUILD_PARALLEL_LEVEL="${BUILD_JOBS}"
export MAKEFLAGS="-j${BUILD_JOBS}"

NICE_PREFIX=(nice "-n" "${NICE_LEVEL}")
if command -v ionice >/dev/null 2>&1; then
  IONICE_PREFIX=(ionice "-c" "${IONICE_CLASS}" "-n" "${IONICE_PRIORITY}")
else
  IONICE_PREFIX=()
fi

log "[entrypoint] jobs=${BUILD_JOBS} (NICE=${NICE_LEVEL} IONICE=${IONICE_CLASS}:${IONICE_PRIORITY})"
log "[entrypoint] generator=${CMAKE_GENERATOR} type=${BUILD_TYPE} modes=${BUILD_MODES} boards=${BOARDS}"

# ----- Discover build matrix ----------------------------------------------------
IFS=',' read -r -a MODES_ARR  <<< "${BUILD_MODES}"
if [[ "${BOARDS}" == "auto" ]]; then
  if [[ -d /work/src/boards ]]; then
    mapfile -t BOARDS_ARR < <(cd /work/src/boards && find remora -maxdepth 2 -type d -name "v*" -printf "boards/%p\n" | sort)
  else
    log "[entrypoint] boards tree not found; empty matrix"
    BOARDS_ARR=()
  fi
else
  IFS=',' read -r -a BOARDS_ARR <<< "${BOARDS}"
fi

# Prepare output root and ensure it is writable
mkdir -p "${OUTPUT_DIR}"
if ! touch "${OUTPUT_DIR}/.wtest" 2>/dev/null; then
  log "[entrypoint] OUTPUT_DIR not writable: ${OUTPUT_DIR}"
  exit 96
fi
rm -f "${OUTPUT_DIR}/.wtest"

# Normalize TARGETS list (allow comma or space)
TARGETS="$(echo "${TARGETS}" | tr ',' ' ')"

# ----- Build loop ---------------------------------------------------------------
for BOARD in "${BOARDS_ARR[@]:-}"; do
  BOARD_TOKEN="$(basename "${BOARD}")"                          # e.g. v12
  BOARD_FAMILY="$(basename "$(dirname "${BOARD}")")"            # e.g. remora
  BOARD_LAST="${BOARD_FAMILY}_${BOARD_TOKEN}"                   # e.g. remora_v12

  for MODE in "${MODES_ARR[@]}"; do
    log "[build] board=${BOARD_LAST} mode=${MODE} ref=${GIT_REF_TYPE}:${GIT_REF} sha=${SHORT_SHA}"

    BUILD_DIR="/work/build/${BOARD_LAST}/${MODE}"
    mkdir -p "${BUILD_DIR}"

    # Configure
    "${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" \
    cmake -S /work/src -B "${BUILD_DIR}" -G "${CMAKE_GENERATOR}" \
      -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
      "-D${CMAKE_BUILD_PROFILE_VAR}=${MODE}" \
      "-DESC_BOARD=${BOARD_TOKEN}" \
      "-DCMAKE_C_FLAGS_RELEASE=${REPRO_FLAGS}" \
      "-DCMAKE_CXX_FLAGS_RELEASE=${REPRO_FLAGS}" \
      -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY

    # Build (allow multiple targets)
    for tgt in ${TARGETS}; do
      "${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" \
      cmake --build "${BUILD_DIR}" --target "${tgt}" -j "${BUILD_JOBS}"
    done

    # Export artifacts
    OUT_DIR="${OUTPUT_DIR}/boards/${BOARD_FAMILY}/${BOARD_TOKEN}/${MODE}"
    copy_artifacts "${BUILD_DIR}" "${OUT_DIR}" "${BOARD_LAST}" "${MODE}"
  done
done

log "[entrypoint] done → artifacts at ${OUTPUT_DIR}"
