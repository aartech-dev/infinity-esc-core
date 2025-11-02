# Infinity ESC Core – Docker Builder

This directory contains an **internal, self-contained Docker build environment**
for *Infinity ESC Core* firmware. It enables fully isolated firmware compilation
and packaging outside GitLab CI, designed for **local testing**, **Jenkins
automation**, and **Docker Swarm-based continuous builds**.

---

## Overview

| Component | Purpose |
|------------|----------|
| `Dockerfile` | Minimal Debian-based image (gcc-arm-none-eabi + cmake + ninja) |
| `entrypoint.sh` | Non-root, network-disabled builder for reproducible firmware |
| `preflight.sh` | Lightweight pre-checks for environment and filesystem health |
| `docker-compose.yml` | Development-level local testing with full isolation |
| `stack.yml` | Secure Swarm deployment for automated continuous builds |
| `Jenkinsfile` | Optional Jenkins integration for CI/CD pipelines |

All containers are **non-root**, **read-only**, and **network-isolated** by
default. Each build runs in a disposable environment and exports artifacts only
through an explicitly mounted `/output` directory.

---

## Usage

### 1. Build Docker Image
```bash
# Build with latest Debian 13.1 base
docker build -t slotracingclub/infinity:builder-esc-latest -f docker/Dockerfile .

# Optionally tag versioned build
docker tag slotracingclub/infinity:builder-esc-latest slotracingclub/infinity:builder-esc-2025-11-02
```

### 2. Run Firmware Build

#### a) Build from the development branch (e.g. v1.1.0-dev)
```bash
docker run --rm -it   -e SOURCE_MODE=clone   -e GIT_FETCH_MODE=archive   -e GIT_REF_TYPE=branch   -e GIT_REF=v1.1.0-dev   -e BUILD_MODES=standard,performance   -v "$(pwd)/artifacts:/output"   slotracingclub/infinity:builder-esc-latest
```

#### b) Build from the latest tagged release (e.g. v1.0.4)
```bash
docker run --rm -it   -e SOURCE_MODE=clone   -e GIT_FETCH_MODE=archive   -e GIT_REF_TYPE=tag   -e GIT_REF=latest   -e BUILD_MODES=standard,performance   -v "$(pwd)/artifacts:/output"   slotracingclub/infinity:builder-esc-latest
```

#### c) Build from the main branch
```bash
docker run --rm -it   -e SOURCE_MODE=clone   -e GIT_FETCH_MODE=archive   -e GIT_REF_TYPE=branch   -e GIT_REF=main   -v "$(pwd)/artifacts:/output"   slotracingclub/infinity:builder-esc-latest
```

---

## Docker Compose

Use Compose for multiple concurrent builds with shared caching.

```bash
cd docker
docker compose up --build
```

---

## Docker Swarm

Deploy in a Swarm cluster for continuous automated builds:

```bash
docker build -t slotracingclub/infinity:builder-esc-latest -f docker/Dockerfile .
docker stack deploy -c docker/stack.yml escbuilder
docker service logs -f escbuilder_esc-builder
```

---

## Security and Isolation

- No host network access (`network_mode: none`)
- Runs as UID/GID 1000 (non-root)
- `read_only: true` root filesystem
- `tmpfs` used for `/work` and `/tmp` (noexec, nosuid)
- Drops all Linux capabilities
- Limited CPU and memory per container
- No persistent secrets inside the image

All parameters (repository, branch, boards) are injected at runtime through
environment variables. Builds are deterministic, isolated, and ephemeral.

---

## Artifact Layout

Artifacts are placed in `/output/<board_path>/` and include:
- `.elf`, `.bin`, `.hex`, `.map` files
- Metadata derived from the Git branch, commit SHA, and build mode

Example:
```
artifacts/
└── boards/
    └── remora/v12/
        ├── firmware_remora_v12_standard_tag-latest_<sha>.bin
        ├── firmware_remora_v12_standard_tag-latest_<sha>.map
        └── firmware_remora_v12_performance_tag-latest_<sha>.elf
```

---

## Integration (Optional)

For continuous integration, a corresponding **Jenkinsfile** is available in
the repository root. It automates:

1. Building the Docker image (if missing)
2. Running parameterized builds (`branch` / `tag` / `sha`)
3. Archiving firmware artifacts
4. Optional SFTP deployment via secure credentials

---

## Notes

- Do **not** expose this container to external networks.
- Intended for **internal Infinity ESC Core builds** only.
- Always use branch-specific isolation: one build per branch.
- All builds reproducible with deterministic compiler flags.

---

© 2025 Infinity R&D / SlotRacingClub.com
