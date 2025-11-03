#!/usr/bin/env bash
# entrypoint.sh — Infinity ESC Core builder (clone | local copy | mount), hardened, reproducible
# All comments are in English.

set -euo pipefail
umask 022
trap 'echo "[entrypoint] failed at line $LINENO"; exit 99' ERR

# ----- Strict defaults ----------------------------------------------------------
: "${SOURCE_MODE:=clone}"  # clone | local | mount  (local = copy /mnt/local -> /work/src)
: "${REPO_URL:=https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
: "${OUTPUT_DIR:=/output}"
: "${BUILD_TYPE:=Release}"
: "${CMAKE_GENERATOR:=Ninja}"
: "${CMAKE_BUILD_PROFILE_VAR:=CORE_BUILD_PROFILE}"
: "${TARGETS:=all}"
: "${BOARDS:=auto}"
: "${BUILD_MODES:=standard,performance}"

# Git ref resolution defaults
: "${GIT_FETCH_MODE:=archive}"   # archive | git
: "${GIT_REF_TYPE:=branch}"      # branch | tag | sha
: "${GIT_REF:=latest}"
: "${GIT_TAG_GLOB:=v*}"
: "${GIT_DEPTH:=1}"

# Scheduling / niceness
: "${NICE_LEVEL:=0}"
: "${IONICE_CLASS:=2}"
: "${IONICE_PRIORITY:=0}"

# Optional: override to use local FS instead of fetching sources (alias for SOURCE_MODE=mount)
: "${USE_LOCAL_FILESYSTEM:=0}"

# ----- Optional preflight -------------------------------------------------------
if command -v preflight.sh >/dev/null 2>&1; then
  preflight.sh
fi

# ----- Helpers -----------------------------------------------------------------
log() { printf '%s\n' "$*" >&2; }

ensure_pkg() {
  # Install a Debian package only if the associated CLI is missing.
  # NOTE: This requires writable root FS; in hardened read-only runs this should not be needed
  # because the image already contains required tools.
  local bin="$1" pkg="$2"
  if ! command -v "$bin" >/dev/null 2>&1; then
    log "[deps] installing $pkg (for $bin)"
    apt-get update -y >/dev/null
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "$pkg" ca-certificates >/dev/null
    rm -rf /var/lib/apt/lists/*
  fi
}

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

ensure_rsync() { ensure_pkg rsync rsync; }

sanitize_name() {
  # Replace unsafe characters for filenames (keep common safe set).
  echo "$1" | tr -c 'A-Za-z0-9._+:-' '_'
}

detect_jobs() {
  # Determine parallel job count based on CPU quota (cgroups) or nproc.
  local nproc_jobs
  nproc_jobs="$(nproc 2>/dev/null || echo 1)"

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
  # Resolve remote ref based on GIT_REF_TYPE/GIT_REF/GIT_TAG_GLOB.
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

# ----- Local filesystem override ------------------------------------------------
if [[ "${USE_LOCAL_FILESYSTEM}" == "1" ]]; then
  log "[entrypoint] Using local filesystem override (USE_LOCAL_FILESYSTEM=1)"
  SOURCE_MODE="mount"
else
  # Only fetch dependencies if we are actually fetching from network
  case "${GIT_FETCH_MODE}" in
    archive) ensure_curl ;;
    git)     ensure_git  ;;
    *)       ensure_curl ;;
  esac
  # 'git' is also needed by resolve_git_ref()
  ensure_git
fi


# ----- Prepare work directories -------------------------------------------------
mkdir -p /work/src /work/build "${OUTPUT_DIR}"

# ----- Source preparation (clone | local copy | mount) --------------------------
if [[ "${SOURCE_MODE}" == "mount" ]]; then
  # Expect caller to bind-mount the project directly at /work/src (writable tmpfs/volume)
  [[ -d /work/src ]] || { log "[entrypoint] missing mounted /work/src"; exit 97; }
  log "[entrypoint] using mounted /work/src"

elif [[ "${SOURCE_MODE}" == "local" ]]; then
  # Copy host sources from read-only /mnt/local into writable /work/src
  [[ -d /mnt/local ]] || { log "[entrypoint] SOURCE_MODE=local but /mnt/local is missing"; exit 96; }
  ensure_rsync
  rm -rf /work/src/* >/dev/null 2>&1 || true
  log "[entrypoint] copying /mnt/local -> /work/src (rsync)"
  rsync -a --delete --exclude='.git/' --exclude='out/' --exclude='build/' /mnt/local/ /work/src/

else
  # clone (archive or git)
  rm -rf /work/src && mkdir -p /work/src
  REF="$(resolve_git_ref "${REPO_URL}")"
  [[ -z "${REF}" ]] && { log "[entrypoint] failed to resolve ref"; exit 98; }

  FETCHED_WITH="archive"
  if [[ "${GIT_FETCH_MODE}" == "archive" ]]; then
    local_base="${REPO_URL%.git}"
    repo_name="$(basename "$local_base")"
    archive_url="${local_base}/-/archive/${REF}/${repo_name}-${REF}.tar.gz"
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
    case "${GIT_REF_TYPE}" in
      branch|tag)
        git clone --depth "${GIT_DEPTH:-1}" --branch "${REF}" "${REPO_URL}" /work/src
        ;;
      sha)
        git clone --depth "${GIT_DEPTH:-1}" "${REPO_URL}" /work/src
        git -C /work/src fetch --depth 1 origin "${REF}"
        git -C /work/src checkout -f "${REF}"
        ;;
    esac
  fi
fi

# ----- Derive git metadata BEFORE any purge ------------------------------------
if command -v git >/dev/null 2>&1; then
  SHORT_SHA="$(git -C /work/src rev-parse --short HEAD 2>/dev/null || echo unknown)"
  REF_DESC="$(git -C /work/src describe --tags --always --dirty=+ 2>/dev/null || echo unknown)"
  GIT_EPOCH="$(git -C /work/src log -1 --format=%ct 2>/dev/null || echo 0)"
else
  SHORT_SHA="unknown"
  REF_DESC="unknown"
  GIT_EPOCH="0"
fi

# If git was only needed for fetching, drop it now to keep runtime clean.
if [[ "${SOURCE_MODE}" == "clone" && "${FETCHED_WITH:-}" == "git" ]]; then
  purge_git
fi

BRANCH_SANITIZED="$( (git -C /work/src rev-parse --abbrev-ref HEAD 2>/dev/null) || echo "${GIT_REF_TYPE}_${GIT_REF}")"

# ----- Reproducible build environment ------------------------------------------
export LC_ALL=C TZ=UTC
export SOURCE_DATE_EPOCH="${GIT_EPOCH}"
REPRO_FLAGS="-ffile-prefix-map=/work/src=. -fmacro-prefix-map=/work/src=. -frandom-seed=${SHORT_SHA} -Wl,--build-id=none"

# ----- Parallelism & niceness ---------------------------------------------------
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
    # Default: Remora tree; extend here for other families when needed.
    mapfile -t BOARDS_ARR < <(cd /work/src/boards && find remora -maxdepth 2 -type d -name "v*" -printf "boards/%p\n" | sort)
  else
    log "[entrypoint] boards tree not found; empty matrix"
    BOARDS_ARR=()
  fi
else
  IFS=',' read -r -a BOARDS_ARR <<< "${BOARDS}"
fi

# ----- Ensure output is writable ------------------------------------------------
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
  BOARD_TOKEN="$(basename "${BOARD}")"                          # e.g. v10
  BOARD_FAMILY="$(basename "$(dirname "${BOARD}")")"            # e.g. remora
  BOARD_LAST="${BOARD_FAMILY}_${BOARD_TOKEN}"                   # e.g. remora_v10

  for MODE in "${MODES_ARR[@]}"; do
    log "[build] board=${BOARD_LAST} mode=${MODE} ref=${GIT_REF_TYPE}:${GIT_REF} sha=${SHORT_SHA}"

    BUILD_DIR="/work/build/${BOARD_LAST}/${MODE}"
    mkdir -p "${BUILD_DIR}"

    # Configure (disable host tests/examples for cross toolchain to avoid newlib/syscall link errors)
    "${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" \
    cmake -S /work/src -B "${BUILD_DIR}" -G "${CMAKE_GENERATOR}" \
      -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
      "-D${CMAKE_BUILD_PROFILE_VAR}=${MODE}" \
      "-DESC_BOARD=${BOARD_TOKEN}" \
      "-DINFINITY_BUILD_MCU=ON" \
      "-DINFINITY_ENABLE_TESTS=OFF" \
      "-DINFINITY_BUILD_EXAMPLES=OFF" \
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
