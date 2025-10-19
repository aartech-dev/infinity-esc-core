#!/usr/bin/env python3
# Simple telemetry CLI for Infinity-ESC Core
# Requires: pip install pyserial

import argparse
import serial
import struct
import sys
import time

# Frame layout (from TelemetryCore):
# type (1B), length (1B), payload (len B), crc (1B)
# For STATUS: payload = [state(1B), voltage(float), current(float), temperature(float)]

TYPE_STATUS = 0x01

def compute_crc_bytes(b: bytes) -> int:
  crc = 0
  for x in b:
    crc ^= x
  return crc & 0xFF

def read_frame(ser: serial.Serial):
  # read type + length
  hdr = ser.read(2)
  if len(hdr) < 2:
    return None
  ftype, flen = hdr[0], hdr[1]

  payload = ser.read(flen)
  if len(payload) < flen:
    return None

  crc_b = ser.read(1)
  if len(crc_b) < 1:
    return None

  crc = crc_b[0]
  comp = compute_crc_bytes(bytes([ftype, flen]) + payload)
  if comp != crc:
    return None

  return (ftype, payload)

def parse_status(payload: bytes):
  if len(payload) != 1 + 3*4:
    return None
  state = payload[0]
  voltage, current, temperature = struct.unpack('<fff', payload[1:1+12])
  return state, voltage, current, temperature

def main():
  ap = argparse.ArgumentParser(description="Infinity-ESC telemetry CLI")
  ap.add_argument("--port", required=True, help="Serial port (e.g. COM5, /dev/ttyUSB0)")
  ap.add_argument("--baud", type=int, default=115200)
  ap.add_argument("--timeout", type=float, default=1.0)
  args = ap.parse_args()

  try:
    ser = serial.Serial(args.port, args.baud, timeout=args.timeout)
  except Exception as e:
    print(f"ERROR: cannot open serial port: {e}")
    sys.exit(1)

  print(f"Listening on {args.port} @ {args.baud} baud...")
  try:
    while True:
      frm = read_frame(ser)
      if not frm:
        continue
      ftype, payload = frm
      if ftype == TYPE_STATUS:
        parsed = parse_status(payload)
        if parsed:
          state, v, i, t = parsed
          print(f"[STATUS] state={state} V={v:.2f} I={i:.2f} T={t:.1f}")
      # You can add other frame types here
  except KeyboardInterrupt:
    pass
  finally:
    ser.close()

if __name__ == "__main__":
  main()
