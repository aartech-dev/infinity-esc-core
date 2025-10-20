# Telemetry Quick Start (UART)

On the MCU build, TelemetryCore can write STATUS frames to a UART.

1) Wire the target UART pins (TX/RX) to a USB-UART adapter.
2) Open the PC tool:
   ```bash
   pip install pyserial
   python tools/telemetry_cli.py --port COM5 --baud 115200
   ```
3) Ensure your firmware periodically calls:
   ```cpp
   telemetry.sendStatus(state, vbat, ibus, temp_c);
   ```
4) You should see lines like:
   ```
   [STATUS] state=0 V=12.00 I=0.00 T=25.0
   ```

> Host example initializes TelemetryCore with `nullptr` (no UART). MCU build
> should pass a valid UART driver implementing tx/rx.
