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
15. [x] Add GitLab Actions for CI build.
16. [x] Add example firmware (`main.cpp`) for STM32 target.
17. [x] Prepare integration interface for `Infinity-ESC` (core library import).

### Phase 6: Packaging & Release Artifacts
18. [x] Add CPack-based distribution packaging.
19. [x] Implement GitLab semantic versioning + automated changelog + releases.

### Phase 7: Documentation Deployment (next)
20. [x] Generate Doxygen documentation reliably into `/docs/html/`.
21. [x] Ensure GitLab Pages deploy copies `docs/html` → `public/` correctly.
22. [x] Auto-generate versioned `/latest` and `/vX.Y.Z` documentation directories.
23. [x] Add fallback handling if docs/html/ is missing during CI (skip deployment gracefully).

### Phase 8: Slot Car Integration
24. [ ] Add DShot or PWM input interface.
25. [ ] Validate telemetry communication with eCom controller.
26. [ ] Configure realistic slot-racing voltage/current/temperature safety limits.
27. [ ] Integrate FOC control loop timing and tuning for 12V slot-racing use case.
28. [ ] Document motor profiles and ESC parameters in `docs/slotcar.md`.
29. [ ] Validate firmware operation on real track and log performance metrics.
30. [ ] Publish a precompiled binary (v1.0.0-slotcar) for public testing.

---

**Developer Notes**
- Keep ESC logic hardware-agnostic and testable in isolation.
- Maintain deterministic timing in all FOC and telemetry loops.
- Target: STM32G4 / STM32H7 family first, optional AT32 later.
- Focus on clarity and maintainability – no feature bloat.
