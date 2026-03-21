# Tests for Infinity-ESC Core (host-side).
# All comments are in English (per project rules).
#
# [placeholder-version: tests/CMakeLists.txt v3]

cmake_minimum_required(VERSION 3.20)

enable_testing()

file(GLOB_RECURSE INF_ESC_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_LIST_DIR}/smoke/test_*.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/unit/test_*.cpp"
)

set(INF_ESC_TEST_EXTRA_SOURCES "")
if (COMMAND inf_esc_extend_test_sources)
    inf_esc_extend_test_sources(INF_ESC_TEST_EXTRA_SOURCES)
endif()

if (INF_ESC_TEST_EXTRA_SOURCES)
    list(APPEND INF_ESC_TEST_SOURCES ${INF_ESC_TEST_EXTRA_SOURCES})
endif()

if (INF_ESC_CORE_WATCHDOG_SINK STREQUAL "capture")
    list(APPEND INF_ESC_TEST_SOURCES
            "${CMAKE_CURRENT_LIST_DIR}/unit/test_watchdog_capture.cpp"
            "${CMAKE_CURRENT_LIST_DIR}/unit/validation_snapshot_capture.cpp"
    )
endif()

list(REMOVE_DUPLICATES INF_ESC_TEST_SOURCES)

set(INF_ESC_TEST_INCLUDE_DIRS "")
set(INF_ESC_TEST_EXTERNAL_INCLUDE_DIRS "")
if (COMMAND inf_esc_extend_test_include_dirs)
    inf_esc_extend_test_include_dirs(INF_ESC_TEST_EXTERNAL_INCLUDE_DIRS)
endif()
if (INF_ESC_TEST_EXTERNAL_INCLUDE_DIRS)
    list(APPEND INF_ESC_TEST_INCLUDE_DIRS ${INF_ESC_TEST_EXTERNAL_INCLUDE_DIRS})
endif()

foreach(test_src IN LISTS INF_ESC_TEST_SOURCES)
    get_filename_component(test_dir "${test_src}" DIRECTORY)
    get_filename_component(test_dir "${test_dir}" NAME)
    get_filename_component(test_file "${test_src}" NAME_WE)
    set(test_name "${test_dir}_${test_file}")

    add_executable(${test_name} ${test_src})
    if (INF_ESC_TEST_INCLUDE_DIRS)
        target_include_directories(${test_name} PRIVATE ${INF_ESC_TEST_INCLUDE_DIRS})
    endif()
    target_link_libraries(${test_name} PRIVATE inf_esc_core)
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
