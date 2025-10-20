# Infinity-ESC Core – Full Development TODO (Extended)

_Revision: 2025-10-19 (Europe/Helsinki)_  
Scope: Consolidated roadmap covering all firmware, HAL, safety, telemetry, and board‑specific development tasks up to full track readiness.

---

### Phase 1: Foundation Setup
1. [x] Initialize CMake project structure.
2. [x] Define `README.md`, `LICENSE`, and documentation style.
3. [x] Create `src/` skeleton folders (`control`, `safety`, `telemetry`, `hw`, `utils`).
4. [x] Add header conventions and `namespace infinity::esc`.

### Phase 2: Hardware & Math Layer
5. [x] Implement basic math utilities (vector, dq transforms, clarke/park).
6. [x] Create MCU abstraction layer (`hw/hal_stm32.cpp`) [currently stub].
7. [x] Add low-level driver interface (ADC, PWM, UART).
8. [x] Implement injected ADC with DMA synchronization.
9. [x] Implement TIM1 center-aligned 3-phase PWM with deadtime.
10. [x] Add BKIN (break input) for fast overcurrent shutdown.
11. [x] Add gate-driver GPIO control (enable, sleep, fault, reset).
12. [x] Calibrate current sensor offset during startup.

### Phase 3: Control Core
13. [x] Port FOC algorithm logic from conceptual model.
14. [x] Implement observer/estimator classes.
15. [x] Define configuration structures and default motor parameters.
16. [x] Implement SVPWM modulation.
17. [x] Add DC-bus voltage saturation block.
18. [x] Implement PI anti-windup logic.
19. [x] Add torque slew-rate limiter and startup ramp.
20. [x] Add current limiting with thermal derating link.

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
32. [x] Extend CLI tool for live telemetry view.

### Phase 6: Build System & Testing
33. [x] Add unit tests for math and control components.
34. [x] Integrate GitLab CI/CD pipeline.
35. [x] Add example firmware entry (`main.cpp`).
36. [x] Add core import for firmware projects.
37. [ ] Add host vs MCU build separation (`ESC_TARGET_STM32G4`).
38. [ ] Add HIL testing environment (virtual ADC input, simulated faults).
39. [ ] Add test coverage for safety triggers.
40. [ ] Implement timing benchmark tests.

### Phase 7: Packaging & Versioning
41. [x] Add CPack distribution packaging.
42. [x] Setup semantic versioning and changelog automation.
43. [ ] Add binary firmware build artifacts.
44. [ ] Attach GitLab release bundles automatically.

### Phase 8: Board Abstraction
45. [x] Implement board selection (`-DBOARD=stm32g431x|stm32f405x|stm32h7_m4_dual`).
46. [ ] Finalize `boards/stm32g4/board_g431x.hpp` with all pin mappings.
47. [ ] Define board scaling constants (Vbus, NTC, shunt gain).
48. [ ] Add Hall sensor decoder (`control/hall_decoder.cpp`).
49. [ ] Add motor profiles (pole pairs, Rs, Ls, Ke).
50. [ ] Add EEPROM/Flash configuration persistence.

### Phase 9: Documentation & Deployment
51. [ ] Generate Doxygen documentation to `/docs/html/`.
52. [ ] Deploy GitLab Pages (`/latest` and `/vX.Y.Z/`).
53. [ ] Add API diagrams and architecture overviews.

### Phase 10: Firmware Runtime Loop
54. [ ] Finalize standalone runtime loop (ISR-driven FOC update).
55. [ ] Ensure deterministic update timing (no blocking delays).
56. [ ] Add precharge, safe-start, and alignment sequences.
57. [ ] Add run-time configurable control frequency.
58. [ ] Validate complete open-loop and closed-loop transitions.

### Phase 11: Telemetry Extensions
59. [ ] Implement FDCAN telemetry backend (1 Mbit/s).
60. [ ] Implement BLE telemetry (optional).
61. [ ] Add data compression for streaming mode.
62. [ ] Add advanced statistics (average, RMS, fault counters).

### Phase 12: Advanced Safety and Diagnostics
63. [ ] Implement redundant current sampling.
64. [ ] Add thermal derating function (linear/quadratic curve).
65. [ ] Integrate fault hysteresis and debounce filtering.
66. [ ] Add persistent fault logs to Flash.
67. [ ] Add configurable safety parameter thresholds via telemetry.

### Phase 13: Host Tools & Calibration
68. [ ] Extend `telemetry_cli.py` for parameter editing and live plots.
69. [ ] Add calibration utilities (ADC offset, NTC linearization).
70. [ ] Add board‑specific config templates for easy setup.
71. [ ] Add JSON-based export/import for configuration profiles.

### Phase 14: Community & Open Source Release
72. [ ] Finalize public firmware release (G431 target first).
73. [ ] Provide STM32 and Linux toolchain files.
74. [ ] Add contribution guide and developer handbook.
75. [ ] Verify community firmware operation with standard ESC setups.
76. [ ] Maintain regression test matrix for public CI.

### Phase 15: Pro Integration & Future Enhancements
77. [ ] Multi-channel control and synchronization support.
78. [ ] Sensor fusion interface for dual-core or external sensors.
79. [ ] CANopen / UAVCAN protocol mapping.
80. [ ] BLE‑based configuration app integration.
81. [ ] Dynamic parameter streaming and over-the-air updates.
82. [ ] Add diagnostic feedback (MOSFET temp, DC bus ripple).
83. [ ] Implement energy statistics (Wh, Ah, cumulative runtime).
84. [ ] Extend support for dual-core (M7+M4) synchronized builds.

### Phase 16: Validation and Track Readiness
85. [ ] Bench test with PSU current limit active.
86. [ ] Verify BKIN shutdown < 2 µs.
87. [ ] Validate ADC offset calibration.
88. [ ] Validate Hall sensor decoding and angle tracking.
89. [ ] Run open-loop tests at low speed (safely clamped).
90. [ ] Measure thermal response and derating behavior.
91. [ ] Full telemetry stability >5 min continuous stream.
92. [ ] Validate Flash save/load of parameters.
93. [ ] Perform final track tests under supervision.

### Phase 17: Maintenance and Continuous Improvement
94. [ ] Maintain documentation sync with firmware.
95. [ ] Continuous benchmarking across MCUs.
96. [ ] Refactor as HAL evolves (v2 interface alignment).
97. [ ] Integrate CI metrics dashboard.
98. [ ] Ensure backward compatibility for external adopters.
99. [ ] Maintain coding style and API stability.
100. [ ] Prepare long-term support branch for industrial variants.

---

**Status Summary (2025‑10‑19)**  
Core math, safety, and telemetry frameworks: **completed**.  
HAL, SVPWM, and fast protection layers: **under implementation**.  
Track‑ready validation is expected after completion of Phases 2–4 and 16.

