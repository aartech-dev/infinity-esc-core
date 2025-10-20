# Infinity-ESC Core — Telemetry Protocol (UART)

## Frames
Each frame:
```
+--------+--------+-------------------+------+
| type   | length | payload (length)  | crc  |
| 1 byte | 1 byte | variable          | 1 byte (xor of all previous bytes) |
+--------+--------+-------------------+------+
```
- `crc` is the XOR of `type`, `length`, and every byte in `payload`.

## Frame Types
- `0x01` — STATUS

### STATUS Payload
```
offset | size | description
-------|------|------------
0      | 1    | state (enum SafetyState)
1      | 4    | voltage (float, little-endian)
5      | 4    | current (float, little-endian)
9      | 4    | temperature (float, little-endian)
```
Total `length` = `1 + 3*4 = 13`.

## Commands
Commands are framed similarly:
```
+--------+--------+-------------------+------+
| id     | length | payload (length)  | crc  |
+--------+--------+-------------------+------+
```
- `id` values:
  - `0x10` — PING
  - `0x11` — RESET_SAFETY
  - `0x12` — READ_CONFIG
  - `0x13` — SET_TARGET

Responses echo the `id` with a payload defined per command.

## Notes
- This is a small, binary, CRC-XOR-protected framing intended for low-overhead UART.
- Extend with new frame/command types as needed.
