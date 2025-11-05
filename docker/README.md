# Infinity ESC Core -- Docker Builder

This directory contains an **internal, self-contained Docker build
environment** for *Infinity ESC Core* firmware. It enables fully
isolated firmware compilation and packaging outside GitLab CI, designed
for **local testing**, **Jenkins automation**, and **Docker Swarm-based
continuous builds**.

------------------------------------------------------------------------

## Overview

  -----------------------------------------------------------------------
Component                              Purpose
  -------------------------------------- --------------------------------
`Dockerfile`                           Minimal Debian 13 (trixie-slim)
image with gcc-arm-none-eabi,
cmake, ninja

`entrypoint.sh`                        Hardened, reproducible builder
with deterministic flags

`Jenkinsfile`                          Full CI pipeline: build → test →
publish → optional SFTP deploy

`docker-compose.yml`                   Local development stack for
testing the build container

`stack.yml`                            Docker Swarm deployment
descriptor for automated
firmware builds
  -----------------------------------------------------------------------

All containers are **non-root**, **read-only**, and **network-isolated**
by default. Each build runs in a disposable environment and exports
artifacts only through an explicitly mounted `/output` directory.

------------------------------------------------------------------------

## Usage

### Local Build (Developer branch)

To build firmware from a development branch, e.g. `v1.1.0-dev`:

``` bash
# Build the Docker image
docker build -t slotracingclub/infinity:builder-esc-dev -f docker/Dockerfile .

# Run firmware build from dev branch
docker run --rm -it   -e GIT_FETCH_MODE=archive   -e GIT_REF_TYPE=branch   -e GIT_REF=v1.1.0-dev   -v "$(pwd)/out:/output"   slotracingclub/infinity:builder-esc-dev
```

### Local Build (Latest release tag)

To build from the most recent official tag (`latest` auto-resolves to
newest version tag):

``` bash
docker run --rm -it   -e GIT_FETCH_MODE=archive   -e GIT_REF_TYPE=tag   -e GIT_REF=latest   -v "$(pwd)/out:/output"   slotracingclub/infinity:builder-esc-latest
```

### Docker Compose

``` bash
cd docker
docker compose up --build
```

### Docker Swarm

``` bash
docker build -t slotracingclub/infinity:builder-esc-latest -f docker/Dockerfile .
docker stack deploy -c docker/stack.yml escbuilder
docker service logs -f escbuilder_esc-builder
```

------------------------------------------------------------------------

## Security and Isolation

-   No host network access (`network_mode: none`)
-   Runs as UID/GID 1000 (non-root)
-   `read_only: true` root filesystem
-   `tmpfs` used for `/work` and `/tmp` (noexec, nosuid)
-   Drops all Linux capabilities
-   Limited CPU and memory per container
-   No persistent secrets inside the image

All parameters (repository, branch, boards) are injected at runtime
through environment variables. Builds are deterministic, isolated, and
ephemeral.

------------------------------------------------------------------------

## Artifact Layout

Artifacts are placed in `/output/<board_path>/` and include: - `.elf`,
`.bin`, `.hex`, `.map` files - Canonical filenames include build mode,
git ref, and SHA

Example:

    out/
    └── boards/
        └── remora/v12/
            ├── firmware_remora_v12_standard_tag-latest_v1.0.4_ab12cd3.elf
            ├── firmware_remora_v12_standard_tag-latest_v1.0.4_ab12cd3.bin
            └── firmware_remora_v12_standard_tag-latest_v1.0.4_ab12cd3.map

------------------------------------------------------------------------

## Integration (Optional)

### Jenkins

1.  Builds image and runs firmware matrix
2.  Archives artifacts automatically
3.  Publishes Docker image with both date and `latest` tags
4.  Optionally deploys artifacts via secure SFTP (`DEPLOY_SFTP=true`)

### Example environment variables

Variable         Description
  ---------------- -------------------------------------
`GIT_REF_TYPE`   branch / tag / sha
`GIT_REF`        target ref name (e.g. `v1.1.0-dev`)
`BOARDS`         board path list or `auto`
`BUILD_MODES`    comma-separated build profiles
`OUTPUT_DIR`     host-mounted artifact path

------------------------------------------------------------------------

## Notes

-   Do **not** expose this container to external networks.
-   Intended for **internal Infinity ESC Core builds** only.
-   Use branch-specific images for reproducibility.

------------------------------------------------------------------------

© 2025 Infinity R&D / SlotRacingClub.com
