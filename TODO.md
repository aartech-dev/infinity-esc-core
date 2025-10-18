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
8. [x] Port FOC algorithm logic from conceptual model (not code) of ESCape32.
9. [x] Implement observer/estimator classes.
10. [x] Define configuration structures and default motor parameters.

### Phase 4: Safety and Telemetry
11. [x] Safety limits and error recovery state machine.
12. [x] Telemetry interface abstraction (UART/CAN).
13. [x] Command/response framing and CRC checking.

### Phase 5: Build & Integration
14. [x] Add unit tests for math and control components.
15. [x] Add GitLab Actions for CI build.
16. [x] Add example firmware (`main.cpp`) for STM32 target.
17. [x] Prepare integration interface for `Infinity-ESC` (core library import).

### Phase 6: Packaging & Release Artifacts
18. [x] Add CPack-based distribution packaging.
19. [x] Implement GitLab semantic versioning + automated changelog + releases.

### Phase 7: Documentation Deployment
20. [x] Versioned Doxygen documentation for GitLab Pages.
21. [x] Auto-generate `/latest` and `/vX.Y.Z` documentation pages.

### Phase 8: Open Firmware & Community Integration
22. [ ] Finalize standalone firmware (`main.cpp` full runtime loop).
23. [ ] Create toolchain files for STM32 and Linux targets.
24. [ ] Test telemetry with eCom/slot car ESC setups.
25. [ ] Publish first open community firmware build.

### Phase 9: Infinity-ESC Pro Integration
26. [ ] Extend core library for multi-channel control.
27. [ ] Integrate advanced FOC and hybrid sensor models.
28. [ ] Implement CAN/BLE telemetry extension.
29. [ ] Introduce closed-source firmware packaging.

---

**Developer Notes**
- Keep the core platform-agnostic and modular.
- Maintain 100% test coverage for math and safety modules.
- Ensure backward compatibility for open-source adopters.
