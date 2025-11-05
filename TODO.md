# Infinity-ESC Core – Development TODO (Live items in JIRA)

_Revision: 2025-10-23 (Europe/Helsinki)_  
Scope: This Markdown keeps historical context and completed items. **All new/remaining work is tracked in JIRA** and should not be duplicated here.

**NOTICE**: This document is no longer updated. Please refer to JIRA for all current tasks and TODO items.

**JIRA projects**: CORE `https://slotracing.atlassian.net/browse/ESCCORE`

---

### Phase 1: Foundation Setup
1. [x] Initialize CMake project structure.
2. [x] Define `README.md`, `LICENSE`, and documentation style.
3. [x] Create `src/` skeleton folders (`control`, `safety`, `telemetry`, `hw`, `utils`).
4. [x] Add header conventions and `namespace inf_esc`.

### Phase 2: Hardware & Math Layer
5. [x] Implement basic math utilities (vector, dq transforms, clarke/park).
6. [x] Create MCU abstraction layer (`hw/hal_stm32.cpp`) [currently stub].
7. [x] Add a low-level driver interface (ADC, PWM, UART).
8. [x] Implement injected ADC with DMA synchronization.
9. [x] Implement TIM1 center-aligned 3-phase PWM with deadtime.
10. [x] Add BKIN (break input) for fast overcurrent shutdown.
11. [x] Add gate-driver GPIO control (enable, sleep, fault, reset).
12. [x] Calibrate the current sensor offset during startup.

### Phase 3: Control Core
13. [x] Port FOC algorithm logic from conceptual model.
14. [x] Implement observer/estimator classes.
15. [x] Define configuration structures and default motor parameters.
16. [x] Implement SVPWM modulation.
17. [x] Add DC-bus voltage saturation block.
18. [x] Implement PI anti-windup logic.
19. [x] Add torque slew-rate limiter and startup ramp.
20. [x] Add current limiting with a thermal derating link.

### Phase 4: Safety Management
21. [x] Implement safety limits (over/under voltage, temperature, current).
22. [x] Implement fault detection and recovery FSM.
23. [x] Add hardware-based comparator (COMP) input handling.
24. [x] Integrate ADC watchdog thresholds.
25. [x] Add over-temperature derating and soft cutoff.
26. [x] Implement persistent fault logging.

### Phase 5: Telemetry Core
27. [x] Define telemetry abstraction layer (UART/CAN ready).
28. [x] Implement command/response protocol with CRC.
29. [x] Add streaming telemetry (Id, Iq, Vbus, Temp, RPM).
30. [x] Add telemetry commands: `GET_FAULTS`, `CLEAR_FAULTS`, `GET_PARAM`, `SET_PARAM`.
31. [x] Add parameter CRC validation.
32. [x] Extend the CLI tool for a live telemetry view.

### Phase 6: Build System & Testing
33. [x] Add unit tests for math and control components.
34. [x] Integrate GitLab CI/CD pipeline.
35. [x] Add example firmware entry (`main.cpp`).
36. [x] Add core import for firmware projects.

---

## Remaining Work — tracked in JIRA (do not duplicate here)

All open items from the previous extended TODO (Phases 6–17) are now **JIRA issues**. Please use JIRA to add, modify, or track status.

- CORE board abstraction & scaling
- Host vs MCU build separation
- HIL/safety coverage and timing benchmarks
- Telemetry extensions (FDCAN/BLE, compression, stats)
- Advanced safety/diagnostics and persistence
- Host tools & calibration
- Community release items and long-term maintenance
- Pro integration interfaces

> See CORE JIRA board: `https://slotracing.atlassian.net/browse/ESCCORE`

---

**Status Summary**
Core math, safety, and telemetry frameworks: **completed**.  
HAL, SVPWM, and protection layers: **under implementation in JIRA**.