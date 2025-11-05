
# Infinity‑ESC Core – Docker Builder Guide v1.1.0

## Overview
The Infinity ESC Builder container provides a unified, reproducible build environment for firmware and host builds.  
It ensures identical compiler behavior across developers and CI/CD pipelines.

---

## Image
- **Image name:** `slotracingclub/infinity:builder-esc-latest`
- **Base:** Debian 12 Slim + arm‑none‑eabi‑gcc 13 + CMake 3.29 + Ninja + Git
- **Use:** build, test, or release Infinity‑ESC firmware

---

## Environment Variables

| Variable | Description | Example |
|-----------|--------------|----------|
| `SOURCE_MODE` | `git` = clone repo, `local` = use mounted source | `local` |
| `SOURCE_REF` | Git tag or branch to fetch (if `SOURCE_MODE=git`) | `v1.1.0` |
| `BOARDS` | Board path inside `/mnt/local/boards` | `boards/remora/v10` |
| `BUILD_MODES` | `standard`, `performance`, `extreme` | `performance` |
| `REPRO_FLAGS` | Extra compile/link flags | `-flto -fno‑plt` |
| `OUTPUT_DIR` | Override output directory (default `/output`) | `/mnt/output` |

---

## Usage Examples

### Build from Git (release parity)
```bash
docker run --rm -it   -e SOURCE_MODE=git   -e SOURCE_REF=v1.1.0   -e BOARDS=boards/remora/v10   -e BUILD_MODES=standard   -v "$(pwd)/out:/output"   slotracingclub/infinity:builder-esc-latest
```

### Build from Local Source
```bash
docker run --rm -it   -e SOURCE_MODE=local   -e BOARDS=boards/remora/v12   -e BUILD_MODES=extreme   -v "$(pwd):/mnt/local:ro"   -v "$(pwd)/out:/output"   slotracingclub/infinity:builder-esc-latest
```

---

## Output

| File | Description |
|------|--------------|
| `firmware.elf` | ELF image (debuggable) |
| `firmware.bin` | Binary image (flashing) |
| `firmware.map` | Memory map |
| `manifest.json` | Build metadata (profile, MCU, board, toolchain) |

All outputs are written to `/output` (mounted host directory).

---

## CI/CD Integration

### GitLab Example
```yaml
image: docker:latest
services: [docker:dind]

variables:
  DOCKER_TLS_CERTDIR: ""

stages:
  - build
  - test

build:
  stage: build
  script:
    - docker run --rm -e SOURCE_MODE=git -e SOURCE_REF=$CI_COMMIT_REF_NAME         -e BOARDS=boards/remora/v10 -e BUILD_MODES=performance         -v "$(pwd)/out:/output" slotracingclub/infinity:builder-esc-latest

test:
  stage: test
  script:
    - ctest --output-on-failure
```

---

## Troubleshooting

| Symptom | Cause | Fix |
|----------|--------|-----|
| `permission denied` | Output dir not writable | `chmod 777 out/` or use `sudo` |
| `firmware.bin missing` | Wrong board path | Check `-e BOARDS` value |
| `fast-math warning` | Extreme profile rounding | Switch to `performance` |
| Slow build | Missing `Ninja` inside host | Ensure latest builder image |

---

## Notes

- **Profiles:** `standard` → safe default, `performance` → tuned, `extreme` → experimental (fast‑math enabled)
- **Board overlay:** must set `ESC_MCU` (e.g. `at32f421`) and link-time constraints
- **Versioning:** images are rebuilt and tagged for every Infinity ESC Core release

---

© 2025 Infinity R&D / SlotRacingClub — MIT / Infinity Dual License  
For licensing details, see `LICENSE` and `LICENSE.FI` in project root.
