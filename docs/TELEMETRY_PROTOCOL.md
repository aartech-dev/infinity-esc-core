# Infinity‑ESC Core — Telemetry Protocol (UART) v1.1

## Scope
This document specifies the **UART telemetry and command framing** for Infinity‑ESC Core v1.1.  
It is transport‑minimal (binary, CRC‑XOR) and designed to be robust on noisy links. The same
framing is used by both **telemetry** (device → host) and **command** (host → device) streams.

- Default UART: **115200 8N1**
- Byte order for numeric fields: **little‑endian**
- All floats are **IEEE‑754 float32**
- Unless stated otherwise, all units are **SI** (V, A, °C, Hz, rad)

> The protocol is intentionally small. New frames/commands can be added without breaking
> existing tools by keeping type/ID values unique and versioning payloads where needed.

---

## Framing

Each frame has a compact header and a trailing 1‑byte CRC (XOR) over everything before it.

```
+--------+--------+-------------------+------+
| type   | length | payload (length)  | crc  |
| 1 byte | 1 byte | variable          | 1 byte (xor of all previous bytes) |
+--------+--------+-------------------+------+
```

- `type` identifies the frame/command kind (values below).
- `length` is the number of bytes in `payload` (0…255).
- `crc` is the XOR of `type`, `length`, and each payload byte.

### CRC example (pseudocode)
```c
uint8_t crc = type ^ length;
for (size_t i = 0; i < length; ++i) crc ^= payload[i];
```

---

## Telemetry frames (device → host)

### 0x01 — STATUS (v1)
**Payload layout**
```
offset | size | field                     | unit
-------|------|---------------------------|------
0      | 1    | state (enum SafetyState)  | -
1      | 4    | vbus                      | V
5      | 4    | i_phase_rms               | A
9      | 4    | temp_ntc                  | °C
```
- Total `length` = 13
- `SafetyState` (suggested mapping):
  - 0=DISARMED, 1=ARMED, 2=FAULT, 3=CALIBRATING

### 0x02 — MOTOR (v1)
Core real‑time observer/control values.
```
offset | size | field
-------|------|----------------
0      | 4    | fe_hz (electrical frequency, Hz)
4      | 4    | theta_e_rad (electrical angle, rad)
8      | 4    | svpwm_scale (0…1, saturation indicator)
12     | 4    | iq_ref (commanded torque current, A)    [optional: may be 0 if unused]
16     | 4    | iq_meas (estimated torque current, A)   [optional: may be 0 if unused]
```
- Typical `length` = 20 (or 12 if only the first three are emitted).

### 0x03 — FAULT (v1)
Latched fault snapshot. Emitted once on transition to FAULT and then periodically.
```
offset | size | field
-------|------|------------------------------
0      | 2    | fault_bits (bitfield, LSB first)
2      | 4    | vbus_at_fault (V)
6      | 4    | temp_at_fault (°C)
10     | 1    | bkin_active (0/1)
```
- `fault_bits` suggested: bit0=ADC_WATCHDOG, bit1=OVERCURRENT, bit2=OVERTEMP, bit3=BKIN, bit4=UVLO.

### 0x7E — TEXT (v1)
Optional small human‑readable line (ASCII; length ≤ 60). Useful for logs/banners.

---

## Command frames (host → device)

Commands reuse the same header/CRC. The `type` byte is the **command ID**.

### 0x10 — PING
- **Req payload**: empty
- **Rsp (0x10)**: `u32 ticks_us` (monotonic microseconds since boot)

### 0x11 — RESET_SAFETY
- **Req**: empty
- **Rsp (0x11)**: `u8 ok` (1=cleared, 0=not‑cleared)

### 0x12 — READ_CONFIG
Return a compact configuration snapshot useful for tooling.
- **Req**: empty
- **Rsp (0x12)** payload:
```
offset | size | field
-------|------|-------------------------------------
0      | 1    | protocol_version (0x11 for v1.1)
1      | 1    | profile (0=standard,1=performance,2=extreme)
2      | 1    | board_id_len (N, 0..32)
3..    | N    | board_id UTF‑8 (e.g. "remora_v10")
3+N    | 1    | mcu_id_len (M, 0..16)
...    | M    | mcu_id UTF‑8 (e.g. "at32f421")
...    | 1    | features_bits0 (bit flags: see below)
```
- `features_bits0`: bit0=TelemetryV1, bit1=ObserverV1, bit2=CmdBus, bit3=FastMath, bit4=DSHOT

### 0x13 — SET_TARGET
Set a torque current reference (or duty in 6‑step mode).
- **Req** payload:
```
offset | size | field
-------|------|--------------------------
0      | 1    | mode (0=iq, 1=duty_svpwm)
1      | 4    | value (A if iq; 0..1 if duty)
```
- **Rsp (0x13)**: `u8 ok`

### 0x14 — GET_INFO (optional; alternative to READ_CONFIG)
- **Req**: empty
- **Rsp (0x14)** fields (string table form, implementation‑defined).

---

## Timing & rates
- **STATUS (0x01)**: 20–50 Hz
- **MOTOR (0x02)**: 50–200 Hz (developer builds may raise this)
- **FAULT (0x03)**: on change + 2 Hz while latched
- **TEXT (0x7E)**: on boot + as needed (log‑throttled)

> Hosts should be tolerant to bursty delivery (UART FIFOs). Implement a read loop that
> resynchronizes on valid header and CRC without assuming fixed inter‑frame delays.

---

## Backward‑compatibility notes
- v1.1 keeps **STATUS (0x01)** exactly as in v1.0 for existing tools.
- New frames **MOTOR (0x02)** and **FAULT (0x03)** are optional; tools should handle their absence.
- Devices should respond to **PING (0x10)** and **RESET_SAFETY (0x11)** at minimum.

---

## Example (encode STATUS)
```
type=0x01, length=13
payload: [state=1][vbus=24.0f][i_phase_rms=0.8f][temp=34.5f]
crc = 0x01 ^ 0x0D ^ XOR(payload_bytes)
```

---

## Reference implementation hints
- Keep one RX ring‑buffer and a tiny state machine:
  - WAIT_HEADER → READ_PAYLOAD(len) → READ_CRC → VALIDATE → DISPATCH
- Never trust `length` blindly; cap to a reasonable maximum (≤ 64).
- On CRC error, resync by sliding one byte and retrying.
- Consider emitting **TEXT (0x7E)** lines on boot with build info:
  - board, profile (standard/performance/extreme), git describe, build time UTC

---

## Docker toolchain integration
The official Docker builder (`slotracingclub/infinity:builder-esc-latest`) includes a simple
UART CLI that prints decoded frames for quick bring‑up. See `docs/docker/README.md`.

---

## Change log (protocol)
- **v1.1**
  - Added `MOTOR (0x02)` and `FAULT (0x03)` frames
  - Added `READ_CONFIG (0x12)` fields for board/mcu/profile/feature bits
  - Clarified CRC, endianness, and timing guidance
- **v1.0**
  - Initial `STATUS (0x01)` + `PING/RESET_SAFETY/SET_TARGET` commands

---

© 2025 Infinity R&D / SlotRacingClub — Dual licensed (MIT + Finland‑specific).  
For license terms, see **LICENSE** and **LICENSE.FI** in the project root.
