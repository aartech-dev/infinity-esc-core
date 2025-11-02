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
| `build.sh` | Local convenience script for branch-parameterized builds |
| `docker-compose.yml` | Development-level local testing with full isolation |
| `stack.yml` | Secure Swarm deployment for automated continuous builds |

All containers are **non-root**, **read-only**, and **network-isolated** by
default. Each build runs in a disposable environment and exports artifacts only
through an explicitly mounted `/output` directory.

---

## Usage

### Local Build
```bash
# Build the Docker image
docker build -t infinity-esc-core-builder:debian .

# Run firmware build (replace branch / boards if needed)
docker run --rm   -e REPO_URL="https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git"   -e BRANCH="v1.1.0-dev"   -e BOARDS="boards/remora/v12"   -e BUILD_TYPE="Release"   -v "$(pwd)/artifacts:/output"   infinity-esc-core-builder:debian
```

### Docker Compose
```bash
cd docker
docker compose up --build
```

### Docker Swarm
```bash
docker build -t infinity-esc-core-builder:debian .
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
- Metadata derived from Git branch and commit SHA (planned)

Example:
```
artifacts/
└── boards/
    └── remora/v12/
        ├── firmware.elf
        ├── firmware.bin
        └── firmware.map
```

---

## Integration (Optional)

For continuous integration, a corresponding **Jenkinsfile** is available in
the repository root. It automates:

1. Building the Docker image (if missing)
2. Running parameterized builds
3. Archiving firmware artifacts
4. Optional SFTP deployment via secure credentials

---

## Notes

- Do **not** expose this container to external networks.
- Intended for **internal Infinity ESC Core builds** only.
- Always use branch-specific isolation: one build per branch.

---

© 2025 Infinity R&D / SlotRacingClub.com
