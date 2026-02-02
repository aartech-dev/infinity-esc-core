#!/usr/bin/env bash
# entrypoint.sh — Infinity ESC Core builder (clone | local | mount), offline-safe
# All comments are in English.

set -euo pipefail
umask 022
trap 'echo "[entrypoint] failed at line $LINENO"; exit 99' ERR

# ----- Defaults ----------------------------------------------------------------
: "${SOURCE_MODE:=clone}"        # clone | local | mount
: "${REPO_URL:=https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git}"
: "${OUTPUT_DIR:=/output}"
: "${BUILD_TYPE:=Release}"
: "${CMAKE_GENERATOR:=Ninja}"
: "${CMAKE_BUILD_PROFILE_VAR:=CORE_BUILD_PROFILE}"
: "${TARGETS:=all}"
: "${BOARDS:=auto}"
: "${BUILD_MODES:=standard,performance}"

# Only used in clone mode
: "${GIT_FETCH_MODE:=archive}"   # archive | git
: "${GIT_REF_TYPE:=branch}"      # branch | tag | sha
: "${GIT_REF:=latest}"
: "${GIT_TAG_GLOB:=v*}"
: "${GIT_DEPTH:=1}"

# Niceness (optional)
: "${NICE_LEVEL:=0}"
: "${IONICE_CLASS:=2}"
: "${IONICE_PRIORITY:=0}"

log(){ printf '%s\n' "$*" >&2; }
detect_jobs(){ nproc 2>/dev/null || echo 1; }

# Copy exactly the known outputs from the build tree to OUT leaf.
# Keep only firmware.bin and manifest.json.
copy_artifacts(){
  local from="$1" to="$2"
  mkdir -p "$to"
  local fw="${from}/examples/stm32_firmware/firmware.bin"
  local mf="${from}/examples/stm32_firmware/manifest.json"
  [[ -f "$fw" ]] && cp -f "$fw" "${to}/firmware.bin"
  [[ -f "$mf" ]] && cp -f "$mf" "${to}/manifest.json"
}

# ----- Work dirs ---------------------------------------------------------------
rm -rf /work/src /work/build 2>/dev/null || true
mkdir -p /work/src /work/build "$OUTPUT_DIR"

# ----- Sources -----------------------------------------------------------------
case "$SOURCE_MODE" in
  mount)
    [[ -d /work/src ]] || { log "[entrypoint] missing mounted /work/src"; exit 97; }
    log "[entrypoint] using mounted /work/src"
    ;;
  local)
    [[ -d /mnt/local ]] || { log "[entrypoint] SOURCE_MODE=local but /mnt/local missing"; exit 96; }
    ( cd /mnt/local && tar -cf - . ) | ( cd /work/src && tar -xf - )
    log "[entrypoint] copied /mnt/local → /work/src"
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
    resolve_ref(){
      case "$GIT_REF_TYPE" in
        branch) if [[ "$GIT_REF" == "latest" ]]; then ensure_git; git ls-remote --symref "$REPO_URL" HEAD 2>/dev/null | awk '/^ref:/ {print $2}' | awk -F/ '{print $NF}'; else echo "$GIT_REF"; fi;;
        tag)    if [[ "$GIT_REF" == "latest" ]]; then ensure_git; git ls-remote --tags --refs "$REPO_URL" "$GIT_TAG_GLOB" 2>/dev/null | awk '{print $2}' | awk -F/ '{print $NF}' | sort -V | tail -n1; else echo "$GIT_REF"; fi;;
        sha)    echo "$GIT_REF";;
        *)      echo "main";;
      esac
    }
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

# Normalize line endings (Windows CRLF → LF) to avoid Ninja lex errors
if command -v sed >/dev/null 2>&1; then
  find /work/src -type f \( -name "CMakeLists.txt" -o -name "*.cmake" -o -name "*.sh" \) -exec sed -i 's/\r$//' {} +
fi

# ----- Build env ----------------------------------------------------------------
export LC_ALL=C TZ=UTC
BUILD_JOBS="$(detect_jobs)"
export CMAKE_BUILD_PARALLEL_LEVEL="$BUILD_JOBS" MAKEFLAGS="-j$BUILD_JOBS"

log "[entrypoint] jobs=$BUILD_JOBS"
log "[entrypoint] generator=$CMAKE_GENERATOR type=$BUILD_TYPE modes=$BUILD_MODES boards=$BOARDS"

# Optional niceness/ionice
NICE_PREFIX=(nice "-n" "$NICE_LEVEL")
if command -v ionice >/dev/null 2>&1; then IONICE_PREFIX=(ionice "-c" "$IONICE_CLASS" "-n" "$IONICE_PRIORITY"); else IONICE_PREFIX=(); fi

# ----- Matrix -------------------------------------------------------------------
IFS=',' read -r -a MODES_ARR <<< "$BUILD_MODES"
if [[ "$BOARDS" == "auto" ]]; then
  if [[ -d /work/src/boards ]]; then
    # Generic: detect boards/<family>/v*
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

# ----- Build Matrix -------------------------------------------------------------
# If no boards are defined, use a generic fallback to allow free-flag builds
if [[ ${#BOARDS_ARR[@]} -eq 0 ]]; then
  log "[entrypoint] No board defined. Using generic profile."
  BOARDS_ARR=("generic/none")
fi

for BOARD in "${BOARDS_ARR[@]:-}"; do
  # Parse board info or use defaults if generic
  if [[ "$BOARD" == "generic/none" ]]; then
    BOARD_TOKEN="none"
    BOARD_FAMILY="generic"
    BOARD_LAST="none"
  else
    BOARD_TOKEN="$(basename "$BOARD")"               # v10 / v12 / v20 / ...
    BOARD_FAMILY="$(basename "$(dirname "$BOARD")")" # remora / <family> / ...
    BOARD_LAST="${BOARD_FAMILY}_${BOARD_TOKEN}"      # canonical id: remora_v10
  fi

  for MODE in "${MODES_ARR[@]}"; do
    log "[build] board=${BOARD_LAST} mode=${MODE}"
    BUILD_DIR="/work/build/${BOARD_LAST}/${MODE}"
    rm -rf "$BUILD_DIR"
    mkdir -p "$BUILD_DIR"

    # Configure CMake with hardcoded defaults + free-form EXTRA_CMAKE_ARGS
    "${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" \
    cmake -S /work/src -B "$BUILD_DIR" -G "$CMAKE_GENERATOR" \
      -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
      "-D${CMAKE_BUILD_PROFILE_VAR}=${MODE}" \
      "-DESC_BOARD=${BOARD_LAST}" \
      -DINFINITY_BUILD_MCU=ON \
      -DINFINITY_ENABLE_TESTS=OFF \
      -DINFINITY_BUILD_EXAMPLES=OFF \
      -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
      "${EXTRA_CMAKE_ARGS:-}" # <--- Inject free-form flags here

    # Execute build for specified targets
    for tgt in $TARGETS; do
      log "[build] compiling target: $tgt"
      "${NICE_PREFIX[@]}" "${IONICE_PREFIX[@]}" cmake --build "$BUILD_DIR" --target "$tgt" -j "$BUILD_JOBS"
    done

    # --- Post-build Binary Analysis ---
    log "[build] checking binary sizes for $BOARD_LAST..."

    # Locate ELF files to determine true logical size (Flash/RAM)
    mapfile -t ELFS < <(find "$BUILD_DIR" -type f -name "*.elf")
    if [[ ${#ELFS[@]} -gt 0 ]]; then
      for elf in "${ELFS[@]}"; do
        log "--- Size Report: $(basename "$elf") ---"
        arm-none-eabi-size "$elf"
        # Placeholder for future custom size validation logic:
        # e.g., if [[ $(get_size "$elf") -gt 55000 ]]; then log "ERROR: Over 55K"; fi
      done
    else
      log "[warning] no .elf files found, size check skipped"
    fi

    # Finalize artifacts
    OUT_DIR="${OUTPUT_DIR}/boards/${BOARD_FAMILY}/${BOARD_TOKEN}/${MODE}"
    rm -rf "${OUT_DIR}"
    mkdir -p "${OUT_DIR}"
    copy_artifacts "$BUILD_DIR" "$OUT_DIR"
  done
done

log "[entrypoint] done → artifacts at ${OUTPUT_DIR}"
/usr/local/bin/postbuild-clean.sh "${OUTPUT_DIR}"
