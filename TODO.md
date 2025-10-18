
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
15. [x] Add the GitLab CI / CD pipeline (build, test, docs, release).
16. [x] Integrate GitLab Pages for documentation hosting.
17. [x] Implement automated changelog and version tagging.
18. [x] Add example firmware (`main.cpp`) for STM32 target.
19. [ ] Prepare integration interface for `Infinity-ESC` (core library import).

---

**Developer notes**
- Avoid HAL-specific dependencies inside `control/` and `safety/`.
- Keep each module testable in isolation.
- Focus on readability, determinism, and hardware agnosticism.
