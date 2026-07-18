# Tests for Infinity-ESC Core (host-side).
# All comments are in English (per project rules).
#
# Layout:
#   support/                         - shared test helpers (object library).
#   unit/<mirror>/test_*.cpp         - per-TU unit tests; default-build green.
#   smoke/<mirror>/test_*.cpp        - cheap end-to-end sanity; default-build green.
#   integration/<mirror>/test_*.cpp  - subsystem / E2E; built only when the
#                                      required configuration is active.
#                                      Tagged with CTest label "integration".
#   bench/<mirror>/bench_*.cpp       - deterministic perf benchmarks; tagged
#                                      with CTest label "bench". Output lines
#                                      "BENCH name=... iters=... total_us=...
#                                      per_iter_ns=..." for CI trend curves.
#
# [placeholder-version: tests/CMakeLists.txt v6]

cmake_minimum_required(VERSION 3.20)

enable_testing()

# -----------------------------------------------------------------------------
# Shared test support (mock HAL + helpers). Linked into every test binary so
# tests do not need to bring in board code, and so production rev-symbol
# link-pins resolve cleanly during host-side testing.
# -----------------------------------------------------------------------------
# Bare common base (no scheme mock, no control mock, no unified
# apply_actuation mock). Tests that exercise Core's own control_stub or
# apply_actuation_*.cpp link this so the corresponding Core symbols win.
# The HAL-level apply_actuation mock is included so apply_actuation_platform.cpp
# can resolve its forward-call to a recordable HAL implementation.
add_library(inf_esc_core_test_support_common_base OBJECT
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_adc.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_apply_actuation.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_faults.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_analog_throttle.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_observer.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_pwm.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_sensors.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_watchdog.cpp"
)
target_include_directories(inf_esc_core_test_support_common_base PUBLIC
        "${CMAKE_CURRENT_LIST_DIR}"
        "${PROJECT_SOURCE_DIR}/include"
)

# Common test support (no scheme mock). Tests that exercise Core's own
# commutation_6step TU link this so the real scheme symbols win.
# Includes the motor_control mock so integration tests can drive the
# pipeline state from outside.
add_library(inf_esc_core_test_support_common OBJECT
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_apply_actuation.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_adc.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_faults.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_analog_throttle.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_observer.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_pwm.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_sensors.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_watchdog.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_motor_control_update.cpp"
)
target_include_directories(inf_esc_core_test_support_common PUBLIC
        "${CMAKE_CURRENT_LIST_DIR}"
        "${PROJECT_SOURCE_DIR}/include"
)

# Default test support: common + scheme mock. This is what every test uses
# unless it explicitly opts out via inf_esc_core_test_support_no_scheme_mock.
add_library(inf_esc_core_test_support OBJECT
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_apply_actuation.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_adc.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_faults.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_analog_throttle.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_observer.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_pwm.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_sensors.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_hal_watchdog.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_motor_control_update.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/support/mock_motor_scheme_step.cpp"
)
target_include_directories(inf_esc_core_test_support PUBLIC
        "${CMAKE_CURRENT_LIST_DIR}"
        "${PROJECT_SOURCE_DIR}/include"
)

# Propagate backend-selection markers into every test TU so backend-specific
# unit tests can compile out cleanly when the wrong backend is selected.
foreach(_inf_esc_test_support_target IN ITEMS
        inf_esc_core_test_support
        inf_esc_core_test_support_common
        inf_esc_core_test_support_common_base)
    if (INF_ESC_CORE_SAFETY_BACKEND STREQUAL "enabled")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_SAFETY_BACKEND_ENABLED=1)
    elseif (INF_ESC_CORE_SAFETY_BACKEND STREQUAL "noop")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_SAFETY_BACKEND_NOOP=1)
    endif()

    if (INF_ESC_CORE_STARTUP_SENSORLESS)
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_STARTUP_BACKEND_SENSORLESS=1)
    else()
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_STARTUP_BACKEND_STUB=1)
    endif()

    if (INF_ESC_CORE_MODULATION_EXTERNAL_EXTENSION)
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_MODULATION_EXTERNAL_EXTENSION=1)
    endif()

    if (INF_ESC_CORE_SENSORS_BACKEND STREQUAL "observer")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_SENSORS_BACKEND_OBSERVER=1)
    elseif (INF_ESC_CORE_SENSORS_BACKEND STREQUAL "observer_stub")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_SENSORS_BACKEND_OBSERVER_STUB=1)
    elseif (INF_ESC_CORE_SENSORS_BACKEND STREQUAL "hall")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_SENSORS_BACKEND_HALL=1)
    endif()

    if (INF_ESC_CORE_INPUT_PROFILE STREQUAL "pwm")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_INPUT_PROFILE_PWM=1)
    elseif (INF_ESC_CORE_INPUT_PROFILE STREQUAL "dshot")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_INPUT_PROFILE_DSHOT=1)
    elseif (INF_ESC_CORE_INPUT_PROFILE STREQUAL "analog")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_INPUT_PROFILE_ANALOG=1)
    elseif (INF_ESC_CORE_INPUT_PROFILE STREQUAL "can")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_INPUT_PROFILE_CAN=1)
    elseif (INF_ESC_CORE_INPUT_PROFILE STREQUAL "host_stub")
        target_compile_definitions(${_inf_esc_test_support_target} PUBLIC
                INF_ESC_TEST_INPUT_PROFILE_HOST_STUB=1)
    endif()
endforeach()
unset(_inf_esc_test_support_target)

# -----------------------------------------------------------------------------
# Source globbing per category (recursive so mirror layouts are discovered).
# -----------------------------------------------------------------------------
file(GLOB_RECURSE INF_ESC_TEST_UNIT_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_LIST_DIR}/unit/test_*.cpp"
)
file(GLOB_RECURSE INF_ESC_TEST_SMOKE_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_LIST_DIR}/smoke/test_*.cpp"
)
file(GLOB_RECURSE INF_ESC_TEST_BENCH_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_LIST_DIR}/bench/bench_*.cpp"
)

set(INF_ESC_TEST_INTEGRATION_SOURCES "")
if (INF_ESC_CORE_WATCHDOG_SINK STREQUAL "capture")
    file(GLOB_RECURSE INF_ESC_TEST_INTEGRATION_SOURCES CONFIGURE_DEPENDS
            "${CMAKE_CURRENT_LIST_DIR}/integration/test_*.cpp"
    )
    message(STATUS "INF_ESC_CORE_WATCHDOG_SINK=capture: integration tests enabled (${CMAKE_CURRENT_LIST_DIR}/integration).")
else()
    message(STATUS "INF_ESC_CORE_WATCHDOG_SINK=${INF_ESC_CORE_WATCHDOG_SINK}: integration tests skipped (require capture sink).")
endif()

# Optional external test sources (per-board / per-extension hook).
set(INF_ESC_TEST_EXTRA_SOURCES "")
if (COMMAND inf_esc_extend_test_sources)
    inf_esc_extend_test_sources(INF_ESC_TEST_EXTRA_SOURCES)
endif()

set(INF_ESC_TEST_INCLUDE_DIRS "")
set(INF_ESC_TEST_EXTERNAL_INCLUDE_DIRS "")
if (COMMAND inf_esc_extend_test_include_dirs)
    inf_esc_extend_test_include_dirs(INF_ESC_TEST_EXTERNAL_INCLUDE_DIRS)
endif()
if (INF_ESC_TEST_EXTERNAL_INCLUDE_DIRS)
    list(APPEND INF_ESC_TEST_INCLUDE_DIRS ${INF_ESC_TEST_EXTERNAL_INCLUDE_DIRS})
endif()

# -----------------------------------------------------------------------------
# Internal helper: wires one test source into an executable + ctest entry.
# label arg is one of: unit | smoke | integration | bench | extra
# -----------------------------------------------------------------------------
function(_inf_esc_register_test test_src label)
    get_filename_component(test_dir "${test_src}" DIRECTORY)
    get_filename_component(test_dir "${test_dir}" NAME)
    get_filename_component(test_file "${test_src}" NAME_WE)
    set(test_name "${test_dir}_${test_file}")

    add_executable(${test_name} ${test_src})
    # tests/ on include path so test sources can use angle-bracket includes
    # like <support/inf_test_runner.hpp> matching the production code style.
    target_include_directories(${test_name} PRIVATE "${CMAKE_CURRENT_LIST_DIR}")
    if (INF_ESC_TEST_INCLUDE_DIRS)
        target_include_directories(${test_name} PRIVATE ${INF_ESC_TEST_INCLUDE_DIRS})
    endif()

    # Tests under .../motor/commutation/, .../motor/sensors/, .../motor/input/
    # or .../loop/inner/ exercise Core's own TUs end-to-end and must NOT
    # bring in the scheme mock that would shadow the production scheme
    # symbols. The shared mocks (hal_faults, hal_observer, hal_sensors,
    # hal_pwm, apply_actuation, motor_control_update) live in the common
    # support library which integration tests also link.
    # Match only the immediate /loop/inner/ folder for the inner orchestrator
    # tests (not the deep /loop/inner/pipeline/... per-module tests, which
    # need the scheme mock).
    if (test_src MATCHES "/bootloader/test_bootloader_native_handler")
        # The Core-native OTA handler is capability-gated (compiled only when
        # a board selects OTA), so it is not part of inf_esc_core. Pull the TU
        # in directly and provide the include path; the test defines the board
        # ABI stubs (get_state / get_flash_layout / export_header_family) +
        # flash backend itself, so inf_esc_core must NOT be linked (its
        # bootloader_stub would collide on those symbols).
        target_sources(${test_name} PRIVATE
                "${PROJECT_SOURCE_DIR}/src/bootloader/native/bootloader_core_native.cpp")
        target_include_directories(${test_name} PRIVATE "${PROJECT_SOURCE_DIR}/include")
    elseif (test_src MATCHES "/motor/trace/")
        # Trace tests are intentionally self-contained: they link the
        # loop-facing wrapper TU (motor_trace.cpp) directly together with
        # the recordable mock sink, so neither the local, null nor
        # unified_state production sinks contaminate the binary. Linking
        # inf_esc_core would pull the full motor_trace_obj in and conflict
        # with the mock sink at link time.
        target_sources(${test_name} PRIVATE
                "${PROJECT_SOURCE_DIR}/src/loop/inner/pipeline/motor/trace/motor_trace.cpp"
                "${CMAKE_CURRENT_LIST_DIR}/support/mock_motor_trace_sink.cpp"
        )
        # Without inf_esc_core in the link line, the public include path
        # for <inf_esc_core/...> headers does not propagate. Add it here.
        target_include_directories(${test_name} PRIVATE
                "${PROJECT_SOURCE_DIR}/include"
        )
    elseif (test_src MATCHES "/motor/control/" OR test_src MATCHES "/motor/apply_actuation/")
        # control-stub and apply_actuation tests need Core's own unified
        # ABI symbols (inf_esc_core_motor_control_update,
        # inf_esc_core_apply_actuation). The base support intentionally
        # omits the unified-side mocks for both so those Core TUs win the
        # link; only the per-HAL mocks (apply_actuation HAL etc.) live in
        # the base lib.
        target_link_libraries(${test_name} PRIVATE inf_esc_core inf_esc_core_test_support_common_base)
    elseif (test_src MATCHES "/motor/commutation/"
            OR test_src MATCHES "/motor/sensors/"
            OR test_src MATCHES "/motor/input/"
            OR test_src MATCHES "/integration/loop/inner/[^/]+\\.cpp$"
            OR test_src MATCHES "/bench/loop/inner/[^/]+\\.cpp$")
        target_link_libraries(${test_name} PRIVATE inf_esc_core inf_esc_core_test_support_common)
    else()
        target_link_libraries(${test_name} PRIVATE inf_esc_core inf_esc_core_test_support)
    endif()

    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES LABELS "${label}")
endfunction()

list(REMOVE_DUPLICATES INF_ESC_TEST_UNIT_SOURCES)
list(REMOVE_DUPLICATES INF_ESC_TEST_SMOKE_SOURCES)
list(REMOVE_DUPLICATES INF_ESC_TEST_INTEGRATION_SOURCES)
list(REMOVE_DUPLICATES INF_ESC_TEST_BENCH_SOURCES)

foreach(test_src IN LISTS INF_ESC_TEST_UNIT_SOURCES)
    _inf_esc_register_test("${test_src}" "unit")
endforeach()

foreach(test_src IN LISTS INF_ESC_TEST_SMOKE_SOURCES)
    _inf_esc_register_test("${test_src}" "smoke")
endforeach()

foreach(test_src IN LISTS INF_ESC_TEST_INTEGRATION_SOURCES)
    _inf_esc_register_test("${test_src}" "integration")
endforeach()

foreach(test_src IN LISTS INF_ESC_TEST_BENCH_SOURCES)
    _inf_esc_register_test("${test_src}" "bench")
endforeach()

foreach(test_src IN LISTS INF_ESC_TEST_EXTRA_SOURCES)
    _inf_esc_register_test("${test_src}" "extra")
endforeach()
