
# Remora (AT32F421) / MidAmerica Support — Infinity ESC Core v1.1.0

The **Remora** series (AT32F421) represents a compact, low-cost ESC platform with full telemetry and observer-based control.  
MidAmerica boards share identical firmware support, offering seamless compatibility within Infinity ESC Core 1.1.0.

---

## 🧱 Hardware Overview

| Version | MCU | Default FETs | Reverse Polarity FET | Notes |
|----------|-----|---------------|----------------------|-------|
| Remora v1.0 | AT32F421 | AP90N03Q | AON7418 | Original production hardware |
| Remora v1.1 | AT32F421 | TPN1R603PL | TPN1R603PL | Improved efficiency, reduced heat |
| Remora v1.2 | AT32F421 | JMSL0302AU | JMSL0302AU | Optimized Rds(on)/cost ratio |
| Remora v2.0 | AT32F421 | TBD | TBD | *Experimental – not production-ready* |
| MidAmerica | AT32F421 | Matches Remora v1.x | Matches Remora v1.x | Hardware equivalent |

> ⚠️ **Notice for v2.0 boards:** Hardware details are still under validation.  
> Building and using firmware for `boards/remora/v20` is *entirely at user’s own risk*.  
> It is recommended to use **Build Mode B (local source)** to verify code manually before flashing.

---

## ⚙️ Build Options (via Docker)

The Infinity ESC build system supports **two main approaches**, both yielding identical firmware artifacts.

### **A) Git-based build (official release mode)**

Recommended for users who wish to compile directly from the Git repository or specific tagged version (e.g. `v1.1.0`).

```bash
docker run --rm -it   -e SOURCE_MODE=git   -e SOURCE_REF=v1.1.0   -e BOARDS=boards/remora/v10   -e BUILD_MODES=standard   -v "$(pwd)/out:/output"   slotracingclub/infinity:builder-esc-latest
```

This will automatically fetch the repository contents for tag `v1.1.0`, build the selected board (`v10`, `v12`, or `v20`),  
and place the artifacts under `./out/firmware` inside your host directory.

---

### **B) Local build (developer / experimental mode)**

Recommended for developers and testers who have the repository already cloned locally and want to modify overlays or configs before building.

```bash
docker run --rm -it   -e SOURCE_MODE=local   -e BOARDS=boards/remora/v10   -e BUILD_MODES=standard   -v "$(pwd):/mnt/local:ro"   -v "$(pwd)/out:/output"   slotracingclub/infinity:builder-esc-latest
```

You can substitute:
- `boards/remora/v10`, `boards/remora/v12`, or `boards/remora/v20`
- `BUILD_MODES=standard`, `BUILD_MODES=performance`, or `BUILD_MODES=extreme`

Each combination defines compiler flags and hardware overlays:

| Build Mode | Description | Optimization Level | Notes |
|-------------|--------------|--------------------|-------|
| `standard` | Stable default firmware | `-Os` | Safe for all boards |
| `performance` | Higher loop rate, tighter timing | `-O3` | Recommended for racing use |
| `extreme` | Max performance (experimental) | `-Ofast`, fast-math | Use with caution; test thoroughly |

Artifacts will appear in the `out/` directory as:
- `.elf` — debug build
- `.bin` — flash image
- `.map` — memory layout
- `.log` — build log

---

## 🔋 FET Profiles and Electrical Models

| FET Model | Rds(on)@10 V (mΩ) | Qg (nC) | Notes |
|------------|-------------------|----------|--------|
| AP90N03Q | 4.2 | 42 | Original v1.0 output MOSFET |
| AON7418 | 1.7 | 65 | Reverse polarity protection (v1.0) |
| TPN1R603PL | 1.6 | 41 | Used in Remora v1.1 |
| JMSL0302AU | 1.5 | 39 | Used in Remora v1.2 |

These parameters are used internally for current estimation and thermal safety margins.  
Profiles are automatically selected by overlay (`boards/remora/vXX/overlay.cmake`).

> If a wrong FET profile is selected, the ESC may still function but with reduced performance or thermal accuracy.

---

## 🧠 Runtime and Telemetry Behavior

- Default UART: `USART2`, 115200 8N1
- Telemetry packets (v1/v2) include voltage, current, temperature, angle, speed, and PWM modulation scale
- Command bus (optional): `arm`, `disarm`, `set_iq`, `set_id`, `status`
- Safety latch via BKIN or ADC watchdog
- `OpenLoopAngle` startup → handover to `VoltageModelPLL` for stable observer control

---

## 🧩 MidAmerica Board Equivalence

The **MidAmerica board** is confirmed electrically identical to Remora v1.x boards.  
All firmware, overlays, and telemetry are binary-compatible.

| Feature | Remora v1 | MidAmerica | Status |
|----------|------------|-------------|--------|
| MCU | AT32F421 | AT32F421 | ✅ Same |
| FETs | AP90N03Q / AON7418 | AP90N03Q / AON7418 | ✅ Same |
| Telemetry | Full UART | Full UART | ✅ Same |
| Firmware | `BOARD=remora_v10` | `BOARD=remora_v10` | ✅ Same binary |

---

## 🧰 Troubleshooting

| Symptom | Likely Cause | Remedy |
|----------|---------------|--------|
| No UART telemetry | Wrong pins or baud mismatch | Check UART map in `boards/remora` |
| Immediate fault latch | BKIN asserted / ADC range error | Inspect hardware inputs |
| Wobbling after start | Observer tuning mismatch | Adjust ramp or observer gains |
| ESC overheats | FET mismatch / wrong build mode | Rebuild with correct profile |

---

## 📦 Related JIRA References

| Epic / Story | Key | Description |
|---------------|-----|-------------|
| Release 1.1.0 & Versioning | ESCCORE-94 | Version bump and artifact tagging |
| Update CHANGELOG for 1.1.0 | ESCCORE-105 | Documentation of FET and board updates |
| Remora v1 Hardware Integration | ESCCORE-106 | Integration for Remora and MidAmerica |
| Document MidAmerica board equivalence | ESCCORE-108 | Clarify Remora vs MidAmerica mapping |
| FET Parameter Profiles | ESCCORE-112 | Define FET profiles and selection logic |
| Implement runtime and telemetry differentiation | ESCCORE-156 | Dynamic parameter handling |
| Document feature and behavior differences | ESCCORE-157 | Firmware mode documentation |
| Establish benchmark and validation process | ESCCORE-159 | Telemetry accuracy and validation |

---

© 2025 SlotRacingClub / Infinity ESC Project — MIT License  
Developed under **Infinity ESC Core v1.1.0**
