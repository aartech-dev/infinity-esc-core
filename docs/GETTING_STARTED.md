# Getting Started – Infinity‑ESC Core v1.1.0

## Introduction
This guide shows how to build, flash, and safely test Infinity‑ESC firmware.
**Docker is the officially supported method**. Manual/host builds are possible but at the developer’s own risk.

---

## Prerequisites
- **Docker 24+** (required for official builds)
- Optional (for flashing/debug): `OpenOCD`, `STLink`/DAPLink, `arm-none-eabi-gcc`
- Optional (docs): Doxygen + Graphviz

---

## Build with Docker (Recommended)

There are two supported source modes:

- **A) Git-based build (Release parity)** – pulls a tagged version from Git and produces deterministic artifacts.
- **B) Local build (Developer mode)** – builds your working copy from disk (great for tweaking/testing).

> **Boards:** use one of: `boards/remora/v10`, `boards/remora/v12`, `boards/remora/v20`  
> **Build modes:** `standard`, `performance`, `extreme` (see below)

### A) Git-based build
```bash
docker run --rm -it \
  -e SOURCE_MODE=git \
  -e SOURCE_REF=v1.1.0 \
  -e BOARDS=boards/remora/v10 \
  -e BUILD_MODES=standard \
  -v "$(pwd)/out:/output" \
  slotracingclub/infinity:builder-esc-latest
```

### B) Local build (developer mode)
```bash
docker run --rm -it \
  -e SOURCE_MODE=local \
  -e BOARDS=boards/remora/v12 \
  -e BUILD_MODES=performance \
  -v "$(pwd):/mnt/local:ro" \
  -v "$(pwd)/out:/output" \
  slotracingclub/infinity:builder-esc-latest
```

Artifacts are written to `out/firmware/`:
- `firmware.bin` (always)
- `manifest.json` (build metadata)

> **Remora v2.0 notice (v1.1.0):** v20 **is not production‑ready** (incomplete HW details). Building and using it is **at your own risk**. Review the code and prefer **Local build** (B), so you can verify and adjust before flashing.

### Build modes (driver‑oriented summary)

| Mode | What you get | When to use |
|---|---|---|
| **standard** | Safe defaults, conservative math, stable | First flash, general use |
| **performance** | Tighter loop timing & latency | Racing‑grade day‑to‑day |
| **extreme** | Aggressive compiler opts (e.g. fast‑math, Ofast) | Experimental bench/race testing **only** |

> In **extreme**, you may see a slightly sharper throttle feel and reduced torque ripple at high eRPM, at the cost of small numeric error increases and potentially a bit more heat in edge cases. Validate on a bench/track first.

---

## Flashing Firmware

The Docker builder emits **`firmware.bin`**. Flash it at the MCU flash base address.

### Remora (AT32F421), no bootloader
Flash base address: **`0x08000000`**

```bash
# Generic STLink example (adjust interface/target for your probe)
openocd -f interface/stlink.cfg -f target/stm32g4x.cfg \
  -c "program out/firmware/firmware.bin 0x08000000 verify reset exit"
```

**Why an address with .bin?**  
A `.bin` file is raw bytes (no section headers). OpenOCD needs an explicit address.  
If your board uses a bootloader or a different mapping, the base address will differ — check your board docs.

### Flashing an `.elf` instead (optional)

If you build **host-side** with debug artifacts enabled, you can flash the ELF (contains symbols/sections):
- Configure CMake with `-DEMIT_DEBUG_ARTIFACTS=ON` (host toolchain build)
- Then:
```bash
openocd -f interface/stlink.cfg -f target/stm32g4x.cfg \
  -c "program <path>/firmware.elf verify reset exit"
```

> The official Docker builder is lean and emits only `.bin` by default. Use a host build if you need ELF/MAP/LST for debugging, or customize your builder image.

---

## Safety Checklist

1. Disconnect motor phases for the first flash/power‑ups, or use a safe clamp/rig.
2. Use a bench PSU with a current limit (start with 1–2 A).
3. Only **arm** when telemetry and safety flags look good (UART 115200 8N1).
4. First spin: `arm` → `set_iq 0.1` → watch vBus, temp, sound, `svpwm_scale`.
5. Expect open‑loop align + ramp, then handover to observer.
6. Increase demand gradually; monitor temperature and any fault latches.

---

## FAQ (quick)

**Q: I get an OpenOCD error flashing `.bin`.**  
A: Ensure you pass the base address (`0x08000000` for AT32F421 without bootloader).

**Q: Where are my artifacts?**  
A: `out/firmware/` (via Docker volume). You should see `firmware.bin` and `manifest.json`.

**Q: Can I keep `.elf`?**  
A: Yes, in host builds enable `-DEMIT_DEBUG_ARTIFACTS=ON`. Docker official build emits `.bin` only by default.

**Q: v20 safe to race?**  
A: Not in v1.1.0 — treat as experimental, verify everything and prefer Local build mode.

---

## Documentation

Generate locally:
```bash
doxygen Doxyfile
# open docs/html/index.html
```

CI/CD may publish docs to GitLab Pages (`public/latest/`) depending on your pipeline.

---

## License

Infinity‑ESC Core is **dual‑licensed**:
- **MIT** (global), see `LICENSE`
- **Finland‑only license**, see `LICENSE.FI` (restrictions apply)

Always refer to the **project root README** for the authoritative licensing overview.

---

© 2025 Infinity R&D / SlotRacingClub — Infinity‑ESC Core  
Dual‑licensed (MIT + Finland‑only LICENSE.FI). All trademarks and brands are the property of their respective owners.
