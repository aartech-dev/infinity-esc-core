# Infinity-ESC Core – Development TODO

### Phase 1: Foundation Setup
1. [x] Initialize CMake project structure.
2. [x] Define `README.md`, `LICENSE`, and documentation style.
3. [x] Create `src/` skeleton folders (`control`, `safety`, `telemetry`, `hw`, `utils`).
4. [x] Add header conventions and `namespace infinity::esc`.

### Phase 2: Hardware & Math Layer
5. [x] Implement basic math utilities (vector, dq transforms, clarke/park).
6. [x] Create MCU abstraction layer (`hw/hal_stm32.cpp`).
7. [x] Add a low-level driver interface (ADC, PWM, UART).

### Phase 3: Control Core
8. [x] Port FOC algorithm logic from a conceptual model (not code) of ESCape32.
9. [x] Implement observer/estimator classes.
10. [x] Define configuration structures and default motor parameters.

### Phase 4: Safety and Telemetry
11. [x] Safety limits and error recovery state machine.
12. [x] Telemetry interface abstraction (UART/CAN).
13. [x] Command/response framing and CRC checking.

### Phase 5: Build & Integration
14. [x] Add unit tests for math and control components.
15. [x] Add GitLab CI/CD for build and tests.
16. [x] Add example firmware (`main.cpp`) for STM32 target.
17. [x] Prepare integration interface for `Infinity-ESC` (core library import).

### Phase 6: Packaging & Release Artifacts
18. [x] Add CPack-based distribution packaging.
19. [x] Implement GitLab semantic versioning + automated changelog + releases.

### Phase 7: Board & Sensor Abstraction
20. [x] Introduce board selection (`-DBOARD=stm32g431x|stm32f405x|stm32h7_m4_dual`).
21. [x] Add a sensor abstraction layer (IMU/Temp/RPM stubs).

### Phase 8: Documentation Deployment
22. [ ] Ensure reliable Doxygen generation to `/docs/html/`.
23. [ ] GitLab Pages deploy with `/latest` and versioned `/vX.Y.Z/` outputs.

### Phase 9: Open Firmware & Community Integration
24. [ ] Finalize standalone firmware runtime loop.
25. [ ] Provide toolchain files for STM32 and Linux targets.
26. [ ] Validate telemetry with slot-car eCom setups.
27. [ ] Publish the first open community firmware build.

### Phase 10: Infinity-ESC Pro Integration
28. [ ] Extend core for multi-channel/sensor fusion.
29. [ ] Integrate CAN/BLE telemetry extension.
30. [ ] Closed-source firmware packaging & distribution.

---

**Developer Notes**
- Keep the core platform-agnostic and modular.
- Maintain strong test coverage for math, safety and telemetry.
- Ensure backward compatibility for open-source adopters.
